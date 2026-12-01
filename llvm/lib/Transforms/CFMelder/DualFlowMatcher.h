//===- DualFlowMatcher.h - Dual-Flow (Alignment + Directed s-t Min-Cut) ---===//
//
// Clean, graph-theoretic B2B instruction matcher decoupling the two opposite
// mathematical structures of Acyclic-QAP + Select-Caching:
//
//   Layer 1 (Alignment, non-submodular 1-to-1 + acyclicity):
//     Entry/Exit anchor-guided bucketed Hungarian matching + exact 3-color DFS
//     acyclic projection + 2-opt same-bucket uncrossing -> acyclic skeleton Pi.
//
//   Layer 2 (Selection & Select-Caching, 100% submodular directed s-t Min-Cut):
//     Given acyclic skeleton Pi, construct a standard directed s-t flow graph
//     with 4 physically meaningful edge classes (zero QPBO doubled nodes!):
//       1. Src -> p_i            : DivBenefit + Coalesce + Exit(MergeBB PHI)
//       2. p_i -> p_j            : Intra-block SSA edge (cap = Sel(p_j))
//       3. p_i -> C_{a,b} (INF)  : Consumer requires select(cond, a, b)
//       4. C_{a,b} -> Sink (Sel) : Pay ONCE for shared select(cond, a, b)
//          (if (a,b) is unconditionally required by MergeBB PHI, Src -INF-> C)
//     A single Dinic Max-Flow / Min-Cut computes the exact globally optimal
//     merged subset M* <= Pi and exact select-cache placement in polynomial time.
//
// Alternating Layer 1 <-> Layer 2 (<= 4 rounds) + 1-round commutative flip
// verification converges cleanly with zero QPBO undecided (0.5) nodes.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_DUALFLOWMATCHER_H
#define LLVM_TRANSFORMS_CFMELDER_DUALFLOWMATCHER_H

#include "AcyclicQAPMatcher.h"
#include <queue>

namespace llvm {
namespace darm_qap {

/// Compact integer-capacity Dinic Max-Flow / s-t Min-Cut solver.
struct DinicFlow {
  struct Edge {
    int To;
    int Rev;
    int64_t Cap;
  };
  std::vector<std::vector<Edge>> Adj;
  std::vector<int> Level, Iter;

  explicit DinicFlow(int N = 0) : Adj(N), Level(N), Iter(N) {}

  void addEdge(int From, int To, int64_t Cap) {
    if (Cap <= 0)
      return;
    Edge Fwd{To, static_cast<int>(Adj[To].size()), Cap};
    Edge Bwd{From, static_cast<int>(Adj[From].size()), 0};
    Adj[From].push_back(Fwd);
    Adj[To].push_back(Bwd);
  }

  bool bfs(int Src, int Sink) {
    std::fill(Level.begin(), Level.end(), -1);
    std::queue<int> Q;
    Level[Src] = 0;
    Q.push(Src);
    while (!Q.empty()) {
      int U = Q.front();
      Q.pop();
      for (const auto &E : Adj[U]) {
        if (E.Cap > 0 && Level[E.To] < 0) {
          Level[E.To] = Level[U] + 1;
          Q.push(E.To);
        }
      }
    }
    return Level[Sink] >= 0;
  }

  int64_t dfs(int U, int Sink, int64_t F) {
    if (U == Sink || F == 0)
      return F;
    for (int &I = Iter[U]; I < static_cast<int>(Adj[U].size()); ++I) {
      Edge &E = Adj[U][I];
      if (E.Cap > 0 && Level[U] < Level[E.To]) {
        int64_t D = dfs(E.To, Sink, std::min(F, E.Cap));
        if (D > 0) {
          E.Cap -= D;
          Adj[E.To][E.Rev].Cap += D;
          return D;
        }
      }
    }
    return 0;
  }

  int64_t maxFlow(int Src, int Sink) {
    int64_t Flow = 0;
    const int64_t INF = 100000000000000LL;
    while (bfs(Src, Sink)) {
      std::fill(Iter.begin(), Iter.end(), 0);
      while (int64_t F = dfs(Src, Sink, INF))
        Flow += F;
    }
    return Flow;
  }

  std::vector<uint8_t> minCutSourceSide(int Src) const {
    std::vector<uint8_t> InS(Adj.size(), 0);
    std::queue<int> Q;
    InS[Src] = 1;
    Q.push(Src);
    while (!Q.empty()) {
      int U = Q.front();
      Q.pop();
      for (const auto &E : Adj[U]) {
        if (E.Cap > 0 && !InS[E.To]) {
          InS[E.To] = 1;
          Q.push(E.To);
        }
      }
    }
    return InS;
  }
};

struct DualFlowConfig {
  double CostSelectUnit = 1.0;
  unsigned MaxAltIters = 4;
  bool DumpFlowGraph = false;
  bool RunExactBnB = false;
  unsigned ExactMaxInsts = 64;
  unsigned ExactNodeBudget = 100000;
  bool AuditExact = false;
};

template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename VGPRSlotsFn>
AcyclicQAPResult
solveDualFlowMinCut(const BasicBlock *LeftBB, const BasicBlock *RightBB,
                    const BlockDDGT &DDGL, const BlockDDGT &DDGR,
                    const DenseSet<PairKey> &MergePhiSeedSet,
                    const DenseSet<ValPair> &FreeExtSelects,
                    const DualFlowConfig &Cfg, CanMatchFn &&canMatch,
                    IsCommFn &&isComm2Op, InstBenFn &&getInstBen,
                    CoalesceFn &&getCoalesce, VGPRSlotsFn &&getVGPRSlots) {
  AcyclicQAPResult Out;
  const unsigned NL = DDGL.Insts.size();
  const unsigned NR = DDGR.Insts.size();
  if (NL == 0 || NR == 0)
    return Out;

  auto isInBlock = [](const Value *V, const BasicBlock *BB) -> bool {
    auto *I = dyn_cast<Instruction>(V);
    return I && I->getParent() == BB;
  };
  auto opSelectCost = [&](const Value *V) -> double {
    if (V->getType()->isIntegerTy(1))
      return 0.5 * Cfg.CostSelectUnit;
    return Cfg.CostSelectUnit * std::max(1, getVGPRSlots(V->getType()));
  };
  auto isMismatchedExtSelect = [&](Instruction *U, Instruction *V) -> bool {
    if (!isa<SelectInst>(U) || !isa<SelectInst>(V))
      return false;
    if (U->getOperand(0) == V->getOperand(0))
      return false;
    auto *CL = dyn_cast<Instruction>(U->getOperand(0));
    auto *CR = dyn_cast<Instruction>(V->getOperand(0));
    return !(CL && CR && CL->getParent() == LeftBB &&
             CR->getParent() == RightBB && canMatch(CL, CR));
  };
  auto canPair = [&](Instruction *U, Instruction *V) -> bool {
    return canMatch(U, V) && !isMismatchedExtSelect(U, V);
  };
  auto pairBen = [&](const Instruction *U, const Instruction *V) -> double {
    return std::min(getInstBen(U), getInstBen(V)) + getCoalesce(U, V);
  };

  // 1. Partition instructions into (Opcode, Type*) compatibility buckets
  using BucketKey = std::pair<unsigned, const Type *>;
  std::map<BucketKey, unsigned> BucketMap;
  struct Bucket {
    SmallVector<unsigned, 32> NodesL, NodesR;
    unsigned Rows = 0, Cols = 0;
    bool UseHungarian = false;
    std::vector<uint8_t> Compat;
    std::vector<double> BaseGain, LinearC, InitScore, Score;
  };
  SmallVector<Bucket, 16> Buckets;
  SmallVector<std::pair<int, unsigned>, 64> LocL(NL, {-1, 0}), LocR(NR, {-1, 0});

  for (unsigned IL = 0; IL < NL; ++IL) {
    BucketKey BK{DDGL.Insts[IL]->getOpcode(), DDGL.Insts[IL]->getType()};
    auto It = BucketMap.find(BK);
    unsigned BIdx = (It == BucketMap.end())
                        ? (BucketMap[BK] = Buckets.size(),
                           Buckets.emplace_back(), BucketMap[BK])
                        : It->second;
    LocL[IL] = {static_cast<int>(BIdx),
                static_cast<unsigned>(Buckets[BIdx].NodesL.size())};
    Buckets[BIdx].NodesL.push_back(IL);
  }
  for (unsigned IR = 0; IR < NR; ++IR) {
    BucketKey BK{DDGR.Insts[IR]->getOpcode(), DDGR.Insts[IR]->getType()};
    auto It = BucketMap.find(BK);
    if (It == BucketMap.end())
      continue;
    unsigned BIdx = It->second;
    LocR[IR] = {static_cast<int>(BIdx),
                static_cast<unsigned>(Buckets[BIdx].NodesR.size())};
    Buckets[BIdx].NodesR.push_back(IR);
  }

  // Precompute in-block SSA users & external operand users
  struct UserEdge {
    unsigned UserIdx, Slot;
    double SelCost;
  };
  SmallVector<SmallVector<UserEdge, 4>, 64> InUsersL(NL), InUsersR(NR);
  DenseMap<const Value *, SmallVector<std::pair<unsigned, unsigned>, 4>>
      ExtUsersL, ExtUsersR;
  DenseMap<const Value *, unsigned> ExtCountL, ExtCountR;

  auto indexOps = [&](const BlockDDGT &DDG, const BasicBlock *BB, auto &InU,
                      auto &ExtU, auto &ExtC) {
    for (unsigned I = 0; I < DDG.Insts.size(); ++I) {
      Instruction *Inst = DDG.Insts[I];
      DenseSet<unsigned> SeenDef;
      DenseSet<const Value *> SeenExt;
      for (unsigned K = 0; K < Inst->getNumOperands(); ++K) {
        Value *Op = Inst->getOperand(K);
        if (isa<UndefValue>(Op))
          continue;
        if (isInBlock(Op, BB)) {
          unsigned DIdx = DDG.InstToIdx.lookup(cast<Instruction>(Op));
          if (SeenDef.insert(DIdx).second)
            InU[DIdx].push_back({I, K, opSelectCost(Op)});
        } else {
          ExtU[Op].push_back({I, K});
          if (SeenExt.insert(Op).second)
            ExtC[Op]++;
        }
      }
    }
  };
  indexOps(DDGL, LeftBB, InUsersL, ExtUsersL, ExtCountL);
  indexOps(DDGR, RightBB, InUsersR, ExtUsersR, ExtCountR);

  // 2. Initialize Entry/Exit-informed alignment matrices
  for (auto &B : Buckets) {
    B.Rows = B.NodesL.size();
    B.Cols = B.NodesR.size();
    if (B.Rows == 0 || B.Cols == 0 ||
        static_cast<uint64_t>(B.Rows) * B.Cols > 2000000ULL) {
      B.Rows = B.Cols = 0;
      continue;
    }
    unsigned MinD = std::min(B.Rows, B.Cols);
    unsigned MaxD = std::max(B.Rows, B.Cols);
    B.UseHungarian = (static_cast<uint64_t>(MinD) * MinD * MaxD <= 16000000ULL);
    size_t Sz = static_cast<size_t>(B.Rows) * B.Cols;
    B.Compat.assign(Sz, 0);
    B.BaseGain.assign(Sz, -1e6);
    B.LinearC.assign(Sz, -1e6);
    B.InitScore.assign(Sz, -1e6);
    B.Score.assign(Sz, -1e6);

    for (unsigned I = 0; I < B.Rows; ++I) {
      unsigned IL = B.NodesL[I];
      Instruction *U = DDGL.Insts[IL];
      unsigned NumOps = U->getNumOperands();
      bool Comm2 = (isComm2Op(U) && NumOps == 2);
      for (unsigned J = 0; J < B.Cols; ++J) {
        unsigned IR = B.NodesR[J];
        Instruction *V = DDGR.Insts[IR];
        if (!canPair(U, V))
          continue;
        size_t Cell = static_cast<size_t>(I) * B.Cols + J;
        B.Compat[Cell] = 1;

        double Base = pairBen(U, V);
        if (MergePhiSeedSet.count({IL, IR}))
          Base += opSelectCost(U);
        double PosDiff = std::abs(static_cast<double>(IL) / std::max(1u, NL) -
                                  static_cast<double>(IR) / std::max(1u, NR));
        Base -= 0.02 * PosDiff;

        // Optimistic backward pull from compatible in-block users
        double OptUserPull = 0.0;
        if (!InUsersL[IL].empty() && !InUsersR[IR].empty()) {
          for (const auto &UL : InUsersL[IL]) {
            Instruction *UsrL = DDGL.Insts[UL.UserIdx];
            bool UC2 = (isComm2Op(UsrL) && UsrL->getNumOperands() == 2);
            for (const auto &UR : InUsersR[IR]) {
              if (!UC2 && UL.Slot != UR.Slot)
                continue;
              if (canPair(UsrL, DDGR.Insts[UR.UserIdx])) {
                OptUserPull = UL.SelCost;
                break;
              }
            }
            if (OptUserPull > 0.0)
              break;
          }
        }

        auto calcPen = [&](bool Swap) -> std::pair<double, double> {
          double FullSel = 0.0, OptSel = 0.0;
          DenseSet<ValPair> SeenOp;
          for (unsigned K = 0; K < NumOps; ++K) {
            Value *OpL = U->getOperand(K);
            Value *OpR = V->getOperand((Swap && Comm2) ? (1 - K) : K);
            if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR) ||
                FreeExtSelects.count({OpL, OpR}))
              continue;
            if (!SeenOp.insert({OpL, OpR}).second)
              continue;
            double SC = opSelectCost(OpL);
            FullSel += SC;
            bool InL = isInBlock(OpL, LeftBB), InR = isInBlock(OpR, RightBB);
            if (InL && InR &&
                canPair(cast<Instruction>(OpL), cast<Instruction>(OpR)))
              continue;
            unsigned Mult = (!InL && !InR)
                                ? std::max(1u, std::min(ExtCountL.lookup(OpL),
                                                        ExtCountR.lookup(OpR)))
                                : 1u;
            OptSel += SC / static_cast<double>(Mult);
          }
          return {FullSel, OptSel};
        };

        auto P0 = calcPen(false);
        double BestFull = P0.first, BestOpt = P0.second;
        if (Comm2) {
          auto P1 = calcPen(true);
          BestFull = std::min(BestFull, P1.first);
          BestOpt = std::min(BestOpt, P1.second);
        }
        B.BaseGain[Cell] = Base;
        B.LinearC[Cell] = Base - BestFull;
        B.InitScore[Cell] = Base - BestOpt + OptUserPull;
      }
    }
  }

  // Exact 3-color DFS contracted-DAG acyclicity checker
  SmallVector<int, 32> AcycPartnerL(NL, -1), AcycPartnerR(NR, -1);
  SmallVector<uint32_t, 64> DfsGrayGen(NL + NR, 0), DfsBlackGen(NL + NR, 0);
  uint32_t DfsGen = 0;
  auto chainCreatesCycle = [&](const SmallVectorImpl<PairKey> &Cand) -> bool {
    for (const auto &P : Cand) {
      AcycPartnerL[P.first] = static_cast<int>(P.second);
      AcycPartnerR[P.second] = static_cast<int>(P.first);
    }
    if (++DfsGen == 0) {
      std::fill(DfsGrayGen.begin(), DfsGrayGen.end(), 0);
      std::fill(DfsBlackGen.begin(), DfsBlackGen.end(), 0);
      DfsGen = 1;
    }
    auto canonR = [&](unsigned V) -> unsigned {
      return (AcycPartnerR[V] >= 0) ? static_cast<unsigned>(AcycPartnerR[V])
                                    : (NL + V);
    };
    bool HasCycle = false;
    SmallVector<std::pair<unsigned, bool>, 64> Stack;
    for (const auto &P : Cand) {
      unsigned Start = P.first;
      if (DfsBlackGen[Start] == DfsGen)
        continue;
      Stack.clear();
      Stack.push_back({Start, true});
      while (!Stack.empty() && !HasCycle) {
        auto Top = Stack.pop_back_val();
        unsigned C = Top.first;
        if (!Top.second) {
          DfsGrayGen[C] = 0;
          DfsBlackGen[C] = DfsGen;
          continue;
        }
        if (DfsBlackGen[C] == DfsGen)
          continue;
        if (DfsGrayGen[C] == DfsGen) {
          HasCycle = true;
          break;
        }
        DfsGrayGen[C] = DfsGen;
        Stack.push_back({C, false});
        auto visit = [&](unsigned Next) -> bool {
          if (DfsGrayGen[Next] == DfsGen) {
            HasCycle = true;
            return false;
          }
          if (DfsBlackGen[Next] != DfsGen)
            Stack.push_back({Next, true});
          return true;
        };
        if (C < NL) {
          for (unsigned S : DDGL.Succs[C])
            if (!visit(S))
              break;
          if (!HasCycle && AcycPartnerL[C] >= 0)
            for (unsigned S : DDGR.Succs[static_cast<unsigned>(AcycPartnerL[C])])
              if (!visit(canonR(S)))
                break;
        } else {
          for (unsigned S : DDGR.Succs[C - NL])
            if (!visit(canonR(S)))
              break;
        }
      }
      if (HasCycle)
        break;
    }
    if (HasCycle) {
      for (const auto &P : Cand) {
        AcycPartnerL[P.first] = -1;
        AcycPartnerR[P.second] = -1;
      }
    }
    return HasCycle;
  };

  // Layer 1A: Bucketed Hungarian assignment -> 1-to-1 candidate skeleton
  auto solveAlignmentBuckets = [&](bool UseInit) -> SmallVector<PairKey, 64> {
    SmallVector<PairKey, 64> Raw;
    for (const auto &B : Buckets) {
      if (B.Rows == 0 || B.Cols == 0)
        continue;
      const auto &Mat = UseInit ? B.InitScore : B.Score;
      if (B.UseHungarian) {
        for (const auto &M : solveMaxWeightBipartiteMatching(B.Rows, B.Cols, Mat)) {
          size_t Cell = static_cast<size_t>(M.first) * B.Cols + M.second;
          if (B.Compat[Cell] && Mat[Cell] > 1e-9)
            Raw.push_back({B.NodesL[M.first], B.NodesR[M.second]});
        }
      } else {
        struct EdgeC {
          unsigned I, J;
          double W;
        };
        SmallVector<EdgeC, 256> Cands;
        for (unsigned I = 0; I < B.Rows; ++I)
          for (unsigned J = 0; J < B.Cols; ++J) {
            size_t Cell = static_cast<size_t>(I) * B.Cols + J;
            if (B.Compat[Cell] && Mat[Cell] > 1e-9)
              Cands.push_back({I, J, Mat[Cell]});
          }
        std::sort(Cands.begin(), Cands.end(),
                  [](const EdgeC &A, const EdgeC &B) { return A.W > B.W; });
        SmallVector<uint8_t, 64> UsedI(B.Rows, 0), UsedJ(B.Cols, 0);
        for (const auto &E : Cands) {
          if (!UsedI[E.I] && !UsedJ[E.J]) {
            UsedI[E.I] = UsedJ[E.J] = 1;
            Raw.push_back({B.NodesL[E.I], B.NodesR[E.J]});
          }
        }
      }
    }
    return Raw;
  };

  // Exact directed s-t Min-Cut Closure on an acyclic skeleton Pi (Layer 2)
  struct CutSolution {
    SmallVector<PairKey, 64> Merged;
    DenseSet<ValPair> ActiveExt;
    double ExactObj = 0.0;
    unsigned TotalNodes = 0;
    unsigned ExtCacheNodes = 0;
  };

  auto solveDirectedMinCut = [&](const SmallVectorImpl<PairKey> &Pi,
                                 bool VerboseDump) -> CutSolution {
    CutSolution Sol;
    const unsigned K = Pi.size();
    if (K == 0)
      return Sol;

    DenseMap<PairKey, unsigned> PairToIdx;
    for (unsigned I = 0; I < K; ++I)
      PairToIdx[Pi[I]] = I;

    // Initial commutative orientation sigma(p_i) guided by skeleton Pi & cache
    SmallVector<uint8_t, 64> SwapVec(K, 0);
    auto pickOrientation = [&](unsigned I, const DenseSet<PairKey> *ActiveM,
                               const DenseSet<ValPair> *ActiveC) -> uint8_t {
      Instruction *U = DDGL.Insts[Pi[I].first], *V = DDGR.Insts[Pi[I].second];
      if (!isComm2Op(U) || U->getNumOperands() != 2)
        return 0;
      auto orientCost = [&](bool Swap) -> double {
        double Cost = 0.0;
        DenseSet<ValPair> Seen;
        for (unsigned OpK = 0; OpK < 2; ++OpK) {
          Value *OpL = U->getOperand(OpK);
          Value *OpR = V->getOperand(Swap ? (1 - OpK) : OpK);
          if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR) ||
              FreeExtSelects.count({OpL, OpR}))
            continue;
          if (!Seen.insert({OpL, OpR}).second)
            continue;
          if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
            PairKey PK{DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                       DDGR.InstToIdx.lookup(cast<Instruction>(OpR))};
            if (ActiveM ? ActiveM->count(PK) : PairToIdx.count(PK))
              continue;
          }
          if (ActiveC && ActiveC->count({OpL, OpR}))
            continue;
          Cost += opSelectCost(OpL);
        }
        return Cost;
      };
      return (orientCost(true) + 1e-9 < orientCost(false)) ? 1 : 0;
    };
    for (unsigned I = 0; I < K; ++I)
      SwapVec[I] = pickOrientation(I, nullptr, nullptr);

    const int64_t SCALE = 10000LL;
    const int64_t INF = 100000000000000LL;
    auto toCap = [&](double W) -> int64_t {
      return (W <= 1e-9) ? 0LL : static_cast<int64_t>(std::llround(W * SCALE));
    };

    // Run Dinic (up to 2 passes if a commutative flip strictly reduces min-cut)
    for (unsigned Pass = 0; Pass < 2; ++Pass) {
      DenseMap<ValPair, unsigned> ExtToNode;
      SmallVector<ValPair, 32> ExtPairs;
      auto getExtNode = [&](const Value *A, const Value *B) -> unsigned {
        auto It = ExtToNode.find({A, B});
        if (It != ExtToNode.end())
          return It->second;
        unsigned Id = 2 + K + ExtPairs.size();
        ExtToNode[{A, B}] = Id;
        ExtPairs.push_back({A, B});
        return Id;
      };

      // Pre-scan to allocate all external/unmatched select cache nodes C_{a,b}
      struct IntraEdgeSpec {
        unsigned FromI, ToJ;
        double Sel;
      };
      struct CacheEdgeSpec {
        unsigned FromI, CacheNode;
      };
      SmallVector<IntraEdgeSpec, 64> IntraEdges;
      SmallVector<CacheEdgeSpec, 64> CacheEdges;

      for (unsigned I = 0; I < K; ++I) {
        Instruction *U = DDGL.Insts[Pi[I].first];
        Instruction *V = DDGR.Insts[Pi[I].second];
        unsigned NumOps = U->getNumOperands();
        bool Swap = (SwapVec[I] != 0);
        DenseSet<ValPair> LocalSeen;
        for (unsigned OpK = 0; OpK < NumOps; ++OpK) {
          Value *OpL = U->getOperand(OpK);
          Value *OpR = V->getOperand((Swap && NumOps == 2) ? (1 - OpK) : OpK);
          if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR) ||
              FreeExtSelects.count({OpL, OpR}))
            continue;
          if (!LocalSeen.insert({OpL, OpR}).second)
            continue;
          if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
            PairKey PK{DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                       DDGR.InstToIdx.lookup(cast<Instruction>(OpR))};
            auto ItJ = PairToIdx.find(PK);
            if (ItJ != PairToIdx.end()) {
              IntraEdges.push_back({I, ItJ->second, opSelectCost(OpL)});
              continue;
            }
          }
          // External or unmatched in-block operand pair -> shared cache node C
          unsigned CNode = getExtNode(OpL, OpR);
          CacheEdges.push_back({I, CNode});
        }
      }

      const int Src = 0, Sink = 1;
      const int TotalV = static_cast<int>(2 + K + ExtPairs.size());
      DinicFlow Flow(TotalV);
      int64_t TotalSrcCap = 0;

      // Edge Type 1: Src -> p_i (Gain + Exit MergeBB PHI anchor)
      for (unsigned I = 0; I < K; ++I) {
        int BIdx = LocL[Pi[I].first].first;
        const auto &B = Buckets[BIdx];
        double Base =
            B.BaseGain[static_cast<size_t>(LocL[Pi[I].first].second) * B.Cols +
                       LocR[Pi[I].second].second];
        int64_t Cap = toCap(Base);
        if (Cap > 0) {
          Flow.addEdge(Src, static_cast<int>(2 + I), Cap);
          TotalSrcCap += Cap;
        }
      }
      // Edge Type 2: Intra-block directed SSA edge p_i -> p_j (cap = Sel(p_j))
      for (const auto &IE : IntraEdges)
        Flow.addEdge(static_cast<int>(2 + IE.FromI),
                     static_cast<int>(2 + IE.ToJ), toCap(IE.Sel));
      // Edge Type 3: Consumer -> Cache node p_i -INF-> C_{a,b}
      for (const auto &CE : CacheEdges)
        Flow.addEdge(static_cast<int>(2 + CE.FromI),
                     static_cast<int>(CE.CacheNode), INF);
      // Edge Type 4: Cache node -> Sink C_{a,b} -Sel(a,b)-> Sink
      for (unsigned EIdx = 0; EIdx < ExtPairs.size(); ++EIdx)
        Flow.addEdge(static_cast<int>(2 + K + EIdx), Sink,
                     toCap(opSelectCost(ExtPairs[EIdx].first)));

      int64_t MinCut = Flow.maxFlow(Src, Sink);
      auto InS = Flow.minCutSourceSide(Src);

      Sol.Merged.clear();
      Sol.ActiveExt = FreeExtSelects;
      DenseSet<PairKey> MergedSet;
      for (unsigned I = 0; I < K; ++I) {
        if (InS[2 + I]) {
          Sol.Merged.push_back(Pi[I]);
          MergedSet.insert(Pi[I]);
        }
      }
      for (unsigned EIdx = 0; EIdx < ExtPairs.size(); ++EIdx) {
        if (InS[2 + K + EIdx])
          Sol.ActiveExt.insert(ExtPairs[EIdx]);
      }
      Sol.ExactObj = static_cast<double>(TotalSrcCap - MinCut) / SCALE;
      Sol.TotalNodes = static_cast<unsigned>(TotalV);
      Sol.ExtCacheNodes = ExtPairs.size();

      if (VerboseDump && Pass == 0) {
        errs() << "=== DUAL_FLOW s-t Min-Cut Graph: " << LeftBB->getName()
               << " <-> " << RightBB->getName() << " (K=" << K
               << ", CacheNodes=" << ExtPairs.size()
               << ", FreeExt=" << FreeExtSelects.size() << ") ===\n";
        for (unsigned I = 0; I < K; ++I) {
          int BIdx = LocL[Pi[I].first].first;
          const auto &B = Buckets[BIdx];
          double Base =
              B.BaseGain[static_cast<size_t>(LocL[Pi[I].first].second) * B.Cols +
                         LocR[Pi[I].second].second];
          errs() << "  [" << (InS[2 + I] ? "S:MERGE" : "T:PRUNE") << "] p" << I
                 << " (" << DDGL.Insts[Pi[I].first]->getOpcodeName()
                 << " L#" << Pi[I].first << " <-> R#" << Pi[I].second
                 << ") SrcCap=" << format("%.2f", Base)
                 << (SwapVec[I] ? " [SWAP]" : "")
                 << (MergePhiSeedSet.count(Pi[I]) ? " [EXIT-PHI]" : "") << "\n";
        }
        for (const auto &IE : IntraEdges) {
          bool Cut = (InS[2 + IE.FromI] && !InS[2 + IE.ToJ]);
          errs() << "  Edge SSA   p" << IE.FromI << " -> p" << IE.ToJ
                 << " cap=" << format("%.2f", IE.Sel)
                 << (Cut ? "  <-- CUT (insert select)" : "") << "\n";
        }
        for (unsigned EIdx = 0; EIdx < ExtPairs.size(); ++EIdx) {
          bool Paid = InS[2 + K + EIdx];
          errs() << "  Cache C" << EIdx << " -> T cap="
                 << format("%.2f", opSelectCost(ExtPairs[EIdx].first))
                 << (Paid ? "  <-- CUT (emit 1 shared select)" : "  [unused]")
                 << "\n";
        }
        errs() << "  => TotalSrcCap=" << format("%.2f", double(TotalSrcCap) / SCALE)
               << ", MinCut=" << format("%.2f", double(MinCut) / SCALE)
               << ", ExactObj=" << format("%.2f", Sol.ExactObj)
               << " (Merged=" << Sol.Merged.size() << "/" << K << ")\n";
      }

      // Detail 1: 1-round commutative flip check given Dinic S-side solution
      bool AnyFlip = false;
      for (unsigned I = 0; I < K; ++I) {
        if (!InS[2 + I])
          continue;
        uint8_t NewSw = pickOrientation(I, &MergedSet, &Sol.ActiveExt);
        if (NewSw != SwapVec[I]) {
          SwapVec[I] = NewSw;
          AnyFlip = true;
        }
      }
      if (!AnyFlip)
        break;
    }
    return Sol;
  };

  // Layer 1B: Project raw 1-to-1 alignment onto an acyclic skeleton via 3-color
  // DFS + 2-opt same-bucket uncrossing (evaluated by exact directed Min-Cut!).
  auto projectToAcyclicSkeleton =
      [&](const SmallVectorImpl<PairKey> &Raw) -> SmallVector<PairKey, 64> {
    std::fill(AcycPartnerL.begin(), AcycPartnerL.end(), -1);
    std::fill(AcycPartnerR.begin(), AcycPartnerR.end(), -1);
    SmallVector<PairKey, 64> Skel;
    unsigned NM = Raw.size();
    if (NM == 0)
      return Skel;

    DenseMap<PairKey, unsigned> PairToIdx;
    for (unsigned K = 0; K < NM; ++K)
      PairToIdx[Raw[K]] = K;
    SmallVector<SmallVector<unsigned, 4>, 64> CompAdj(NM);
    for (unsigned K = 0; K < NM; ++K) {
      Instruction *U = DDGL.Insts[Raw[K].first], *V = DDGR.Insts[Raw[K].second];
      unsigned NumOps = U->getNumOperands();
      bool Comm2 = (isComm2Op(U) && NumOps == 2);
      auto link = [&](bool Swap) {
        for (unsigned OpK = 0; OpK < NumOps; ++OpK) {
          Value *OpL = U->getOperand(OpK);
          Value *OpR = V->getOperand((Swap && Comm2) ? (1 - OpK) : OpK);
          if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
            auto It = PairToIdx.find(
                {DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                 DDGR.InstToIdx.lookup(cast<Instruction>(OpR))});
            if (It != PairToIdx.end() && It->second != K) {
              CompAdj[K].push_back(It->second);
              CompAdj[It->second].push_back(K);
            }
          }
        }
      };
      link(false);
      if (Comm2)
        link(true);
    }

    struct Comp {
      SmallVector<PairKey, 16> Pairs;
      double Gain = 0.0;
    };
    SmallVector<Comp, 32> Comps;
    SmallVector<uint8_t, 64> Vis(NM, 0);
    for (unsigned K = 0; K < NM; ++K) {
      if (Vis[K])
        continue;
      Comp C;
      SmallVector<unsigned, 16> Q{K};
      Vis[K] = 1;
      while (!Q.empty()) {
        unsigned Cur = Q.pop_back_val();
        C.Pairs.push_back(Raw[Cur]);
        C.Gain += pairBen(DDGL.Insts[Raw[Cur].first], DDGR.Insts[Raw[Cur].second]);
        for (unsigned Nb : CompAdj[Cur])
          if (!Vis[Nb]) {
            Vis[Nb] = 1;
            Q.push_back(Nb);
          }
      }
      Comps.push_back(std::move(C));
    }
    std::sort(Comps.begin(), Comps.end(),
              [](const Comp &A, const Comp &B) { return A.Gain > B.Gain; });

    for (const auto &C : Comps) {
      if (!chainCreatesCycle(C.Pairs)) {
        Skel.append(C.Pairs.begin(), C.Pairs.end());
      } else {
        SmallVector<std::pair<double, PairKey>, 16> Ranked;
        for (const auto &P : C.Pairs)
          Ranked.push_back({pairBen(DDGL.Insts[P.first], DDGR.Insts[P.second]), P});
        std::sort(Ranked.begin(), Ranked.end(),
                  [](const std::pair<double, PairKey> &A,
                     const std::pair<double, PairKey> &B) {
                    return A.first > B.first;
                  });
        for (const auto &RP : Ranked) {
          SmallVector<PairKey, 1> Single{RP.second};
          if (!chainCreatesCycle(Single)) {
            Skel.push_back(RP.second);
          } else if (Skel.size() <= 256) {
            // 2-opt same-bucket uncrossing evaluated by exact Dinic objective
            unsigned U2 = RP.second.first, V2 = RP.second.second;
            int BIdx = LocL[U2].first;
            double CurObj = solveDirectedMinCut(Skel, false).ExactObj;
            int BestIdx = -1;
            double BestNewObj = CurObj + 1e-6;
            for (unsigned MIdx = 0; MIdx < Skel.size(); ++MIdx) {
              unsigned U1 = Skel[MIdx].first, V1 = Skel[MIdx].second;
              if (LocL[U1].first != BIdx)
                continue;
              if (!canPair(DDGL.Insts[U1], DDGR.Insts[V2]) ||
                  !canPair(DDGL.Insts[U2], DDGR.Insts[V1]))
                continue;
              AcycPartnerL[U1] = -1;
              AcycPartnerR[V1] = -1;
              SmallVector<PairKey, 2> Sw{{U1, V2}, {U2, V1}};
              if (!chainCreatesCycle(Sw)) {
                AcycPartnerL[U1] = -1;
                AcycPartnerR[V2] = -1;
                AcycPartnerL[U2] = -1;
                AcycPartnerR[V1] = -1;
                SmallVector<PairKey, 64> Trial = Skel;
                Trial[MIdx] = {U1, V2};
                Trial.push_back({U2, V1});
                double TObj = solveDirectedMinCut(Trial, false).ExactObj;
                if (TObj > BestNewObj) {
                  BestNewObj = TObj;
                  BestIdx = static_cast<int>(MIdx);
                }
              }
              AcycPartnerL[U1] = static_cast<int>(V1);
              AcycPartnerR[V1] = static_cast<int>(U1);
            }
            if (BestIdx >= 0) {
              unsigned U1 = Skel[BestIdx].first, V1 = Skel[BestIdx].second;
              AcycPartnerL[U1] = static_cast<int>(V2);
              AcycPartnerR[V2] = static_cast<int>(U1);
              AcycPartnerL[U2] = static_cast<int>(V1);
              AcycPartnerR[V1] = static_cast<int>(U2);
              Skel[BestIdx] = {U1, V2};
              Skel.push_back({U2, V1});
            }
          }
        }
      }
    }
    return Skel;
  };

  // Feedback from Dinic S-side solution back into Layer 1 bucket scores
  auto updateAlignmentScores = [&](const DenseMap<PairKey, double> &XMap,
                                   const DenseSet<ValPair> &ActiveExt) {
    for (auto &B : Buckets)
      if (B.Rows > 0 && B.Cols > 0)
        B.Score = B.LinearC;

    auto commScoreX = [&](Value *A, Value *B) -> double {
      if (A == B || ActiveExt.count({A, B}))
        return 2.0;
      if (isInBlock(A, LeftBB) && isInBlock(B, RightBB)) {
        auto *IA = cast<Instruction>(A), *IB = cast<Instruction>(B);
        double XV =
            XMap.lookup({DDGL.InstToIdx.lookup(IA), DDGR.InstToIdx.lookup(IB)});
        return XV + (canPair(IA, IB) ? 1e-3 : 0.0);
      }
      return 0.0;
    };

    for (const auto &Entry : XMap) {
      double XVal = Entry.second;
      if (XVal <= 1e-9)
        continue;
      unsigned IL = Entry.first.first, IR = Entry.first.second;
      // Forward pull: matched producer saves select for compatible consumers
      for (const auto &UL : InUsersL[IL]) {
        int BIdx = LocL[UL.UserIdx].first;
        if (BIdx < 0 || Buckets[BIdx].Rows == 0)
          continue;
        unsigned RowU = LocL[UL.UserIdx].second;
        bool Comm2 = (isComm2Op(DDGL.Insts[UL.UserIdx]) &&
                      DDGL.Insts[UL.UserIdx]->getNumOperands() == 2);
        for (const auto &UR : InUsersR[IR]) {
          if (LocR[UR.UserIdx].first != BIdx)
            continue;
          if (!Comm2 && UL.Slot != UR.Slot)
            continue;
          auto &B = Buckets[BIdx];
          size_t Cell = static_cast<size_t>(RowU) * B.Cols + LocR[UR.UserIdx].second;
          if (B.Compat[Cell])
            B.Score[Cell] += UL.SelCost * XVal;
        }
      }
      // Backward pull: matched consumer pulls compatible operands
      Instruction *U = DDGL.Insts[IL], *V = DDGR.Insts[IR];
      unsigned NumOps = U->getNumOperands();
      bool Swap = false;
      if (isComm2Op(U) && NumOps == 2) {
        double S0 = commScoreX(U->getOperand(0), V->getOperand(0)) +
                    commScoreX(U->getOperand(1), V->getOperand(1));
        double S1 = commScoreX(U->getOperand(0), V->getOperand(1)) +
                    commScoreX(U->getOperand(1), V->getOperand(0));
        Swap = (S1 > S0 + 1e-9);
      }
      DenseSet<PairKey> SeenIn;
      for (unsigned K = 0; K < NumOps; ++K) {
        Value *OpL = U->getOperand(K);
        Value *OpR = V->getOperand(Swap ? (1 - K) : K);
        if (OpL == OpR || !isInBlock(OpL, LeftBB) || !isInBlock(OpR, RightBB))
          continue;
        unsigned DLIdx = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
        unsigned DRIdx = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
        if (!SeenIn.insert({DLIdx, DRIdx}).second)
          continue;
        int BIdx = LocL[DLIdx].first;
        if (BIdx >= 0 && LocR[DRIdx].first == BIdx && Buckets[BIdx].Rows > 0) {
          auto &B = Buckets[BIdx];
          size_t Cell = static_cast<size_t>(LocL[DLIdx].second) * B.Cols +
                        LocR[DRIdx].second;
          if (B.Compat[Cell])
            B.Score[Cell] += opSelectCost(OpL) * XVal;
        }
      }
    }

    // Exact refund for external selects already paid on the Dinic S-side
    for (const auto &VP : ActiveExt) {
      if (FreeExtSelects.count(VP))
        continue; // already zero-cost in LinearC
      auto ItL = ExtUsersL.find(VP.first);
      auto ItR = ExtUsersR.find(VP.second);
      if (ItL == ExtUsersL.end() || ItR == ExtUsersR.end())
        continue;
      double Refund = opSelectCost(VP.first);
      DenseSet<PairKey> Refunded;
      for (const auto &UL : ItL->second) {
        int BIdx = LocL[UL.first].first;
        if (BIdx < 0 || Buckets[BIdx].Rows == 0)
          continue;
        unsigned RowU = LocL[UL.first].second;
        bool Comm2 = (isComm2Op(DDGL.Insts[UL.first]) &&
                      DDGL.Insts[UL.first]->getNumOperands() == 2);
        for (const auto &UR : ItR->second) {
          if (LocR[UR.first].first != BIdx)
            continue;
          if (!Comm2 && UL.second != UR.second)
            continue;
          if (!Refunded.insert({UL.first, UR.first}).second)
            continue;
          auto &B = Buckets[BIdx];
          size_t Cell = static_cast<size_t>(RowU) * B.Cols + LocR[UR.first].second;
          if (B.Compat[Cell])
            B.Score[Cell] += Refund;
        }
      }
    }
  };

  // 3. Dual-Flow Alternation: Alignment <-> Exact Directed Dinic s-t Min-Cut
  SmallVector<PairKey, 64> Skel0 =
      projectToAcyclicSkeleton(solveAlignmentBuckets(/*UseInit=*/true));
  CutSolution BestSol = solveDirectedMinCut(Skel0, /*VerboseDump=*/false);
  SmallVector<PairKey, 64> BestSkel = Skel0;

  DenseMap<PairKey, double> XMap;
  for (const auto &P : BestSol.Merged)
    XMap[P] = 1.0;
  DenseSet<ValPair> CurActiveExt = BestSol.ActiveExt;
  SmallVector<PairKey, 64> PrevM = BestSol.Merged;

  for (unsigned Iter = 1; Iter <= Cfg.MaxAltIters; ++Iter) {
    updateAlignmentScores(XMap, CurActiveExt);
    SmallVector<PairKey, 64> SkelT =
        projectToAcyclicSkeleton(solveAlignmentBuckets(/*UseInit=*/false));
    CutSolution SolT = solveDirectedMinCut(SkelT, /*VerboseDump=*/false);
    if (SolT.ExactObj > BestSol.ExactObj + 1e-6) {
      BestSol = SolT;
      BestSkel = SkelT;
    }
    if (SolT.Merged == PrevM)
      break;
    PrevM = SolT.Merged;
    CurActiveExt = SolT.ActiveExt;

    double Alpha = 2.0 / static_cast<double>(Iter + 1);
    if (Alpha >= 1.0 - 1e-9) {
      XMap.clear();
      for (const auto &P : SolT.Merged)
        XMap[P] = 1.0;
    } else {
      for (auto &KV : XMap)
        KV.second *= (1.0 - Alpha);
      for (const auto &P : SolT.Merged)
        XMap[P] += Alpha;
    }
  }

  // Final monotone acyclic augmentation + 1-shot Dinic verification
  std::fill(AcycPartnerL.begin(), AcycPartnerL.end(), -1);
  std::fill(AcycPartnerR.begin(), AcycPartnerR.end(), -1);
  for (const auto &P : BestSol.Merged) {
    AcycPartnerL[P.first] = static_cast<int>(P.second);
    AcycPartnerR[P.second] = static_cast<int>(P.first);
  }
  DenseMap<PairKey, double> FinalX;
  for (const auto &P : BestSol.Merged)
    FinalX[P] = 1.0;
  updateAlignmentScores(FinalX, BestSol.ActiveExt);
  SmallVector<std::pair<double, PairKey>, 32> AugCands;
  for (const auto &B : Buckets) {
    if (B.Rows == 0 || B.Cols == 0)
      continue;
    for (unsigned I = 0; I < B.Rows; ++I) {
      unsigned IL = B.NodesL[I];
      if (AcycPartnerL[IL] >= 0)
        continue;
      for (unsigned J = 0; J < B.Cols; ++J) {
        unsigned IR = B.NodesR[J];
        if (AcycPartnerR[IR] >= 0)
          continue;
        size_t Cell = static_cast<size_t>(I) * B.Cols + J;
        if (B.Compat[Cell] && B.Score[Cell] > 1e-6)
          AugCands.push_back({B.Score[Cell], {IL, IR}});
      }
    }
  }
  if (!AugCands.empty()) {
    std::sort(AugCands.begin(), AugCands.end(),
              [](const std::pair<double, PairKey> &A,
                 const std::pair<double, PairKey> &B) {
                return A.first > B.first;
              });
    SmallVector<PairKey, 64> AugSkel = BestSol.Merged;
    for (const auto &AC : AugCands) {
      if (AcycPartnerL[AC.second.first] >= 0 ||
          AcycPartnerR[AC.second.second] >= 0)
        continue;
      SmallVector<PairKey, 1> Single{AC.second};
      if (!chainCreatesCycle(Single))
        AugSkel.push_back(AC.second);
    }
    if (AugSkel.size() > BestSol.Merged.size()) {
      CutSolution AugSol = solveDirectedMinCut(AugSkel, false);
      if (AugSol.ExactObj > BestSol.ExactObj + 1e-6) {
        BestSol = std::move(AugSol);
        BestSkel = std::move(AugSkel);
      }
    }
  }

  if (Cfg.DumpFlowGraph && !BestSkel.empty())
    solveDirectedMinCut(BestSkel, /*VerboseDump=*/true);

  Out.Matching = std::move(BestSol.Merged);
  Out.QAPObjective = BestSol.ExactObj;
  Out.AcyclicComponents = Out.Matching.size();
  return Out;
}

} // namespace darm_qap
} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_DUALFLOWMATCHER_H
