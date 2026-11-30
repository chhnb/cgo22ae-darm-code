//===- QPBOMatcher.h - Pure Graph-Theoretic QPBO Instruction Matcher ------===//
//
// Recasts GPU B2B basic-block instruction matching into a pure Graph-Theoretic
// Maximum-Flow / Roof-Duality (QPBO) problem with ZERO Hungarian calls:
//
//   1. Compiler-Guided Sparsification (O(N*d)):
//      Uses fine-grained equivalence classes + bidirectional rooted DAG
//      expression-tree similarity (seeded by external SSA identity, MergeBB
//      PHIs, and memory objects) to retain at most Top-d candidate partners
//      per instruction.
//
//   2. Skew-Symmetric Doubled Flow Network G_{2V} (QPBO / Roof Duality):
//      Models each candidate pair m_i = (u_i, v_i) by literal nodes Pos(i)
//      ("merge m_i") and Neg(i) ("skip m_i"):
//        - Operand select savings & SelectCache sharing -> submodular edges
//          Pos(u) -> Pos(p) and Neg(p) -> Neg(u) (via relay nodes on fan-out);
//        - 1-to-1 exclusivity & 2-pair crossing cycles  -> conflict INF edges
//          Pos(i) -> Neg(j) and Pos(j) -> Neg(i).
//
//   3. Single Max-Flow + Flow Symmetrization + Tarjan SCC Autarky:
//      - Strong Persistency (R(S) / R^-1(T)): provably globally optimal 0/1s;
//      - Weak Persistency (exact skew-symmetric flow symmetrization + Tarjan
//        sink-first SCC induction): resolves 100% of bipartite/even-cycle ties
//        to optimal 0/1 integers in O(V+E) with zero extra max-flow calls;
//      - Residual Odd-Clique Fixing: incrementally resolves any remaining odd
//        frustrated cliques (Scc[Pos] == Scc[Neg]) on the residual network.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_QPBOMATCHER_H
#define LLVM_TRANSFORMS_CFMELDER_QPBOMATCHER_H

#include "AcyclicQAPMatcher.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <queue>
#include <tuple>
#include <utility>
#include <vector>

namespace llvm {
namespace darm_qap {

struct QPBOStats {
  unsigned TotalCands = 0;
  unsigned StrongPersist = 0; // Decided directly by R(S) U R^-1(T) in 1st flow
  unsigned WeakPersist = 0;   // Decided by Tarjan SCC autarky in 1st flow
  unsigned OddTieFixes = 0;   // Odd-clique ties broken on residual network
};

/// 64-bit integer Skew-Symmetric QPBO Dinic Max-Flow + Tarjan SCC Autarky.
class QPBODinicFlow {
public:
  struct Edge {
    int To, Rev;
    int64_t Cap;
  };

private:
  struct SymPair {
    int U1, Idx1, U2, Idx2;
  };
  std::vector<SmallVector<Edge, 8>> Adj;
  std::vector<int> DualOf;
  std::vector<SymPair> SymPairs;
  std::vector<int> Level, Ptr;

  int64_t dfs(int U, int T, int64_t Pushed) {
    if (Pushed == 0 || U == T)
      return Pushed;
    for (int &Cid = Ptr[U]; Cid < static_cast<int>(Adj[U].size()); ++Cid) {
      Edge &E = Adj[U][Cid];
      if (E.Cap <= 0 || Level[E.To] != Level[U] + 1)
        continue;
      if (int64_t Tr = dfs(E.To, T, std::min(Pushed, E.Cap))) {
        E.Cap -= Tr;
        Adj[E.To][E.Rev].Cap += Tr;
        return Tr;
      }
    }
    return 0;
  }

public:
  explicit QPBODinicFlow(unsigned NumVars = 0) : Adj(2 + 2 * NumVars) {
    DualOf.resize(2 + 2 * NumVars);
    DualOf[0] = 1;
    DualOf[1] = 0;
    for (unsigned I = 0; I < NumVars; ++I) {
      DualOf[2 + 2 * I] = static_cast<int>(3 + 2 * I);
      DualOf[3 + 2 * I] = static_cast<int>(2 + 2 * I);
    }
  }

  int numNodes() const { return static_cast<int>(Adj.size()); }

  int addNode() {
    Adj.emplace_back();
    int Id = static_cast<int>(Adj.size()) - 1;
    DualOf.push_back(Id);
    return Id;
  }

  std::pair<int, int> addDualNodePair() {
    int P = static_cast<int>(Adj.size());
    Adj.emplace_back();
    Adj.emplace_back();
    DualOf.push_back(P + 1);
    DualOf.push_back(P);
    return {P, P + 1};
  }

  void addEdge(int U, int V, int64_t Cap) {
    if (Cap <= 0)
      return;
    Adj[U].push_back({V, static_cast<int>(Adj[V].size()), Cap});
    Adj[V].push_back({U, static_cast<int>(Adj[U].size()) - 1, 0});
  }

  /// Adds skew-symmetric edge pair (U -> V, Cap) and (Dual(V) -> Dual(U), Cap).
  void addSymEdge(int U, int V, int64_t Cap) {
    if (Cap <= 0)
      return;
    int DU = DualOf[U], DV = DualOf[V];
    int Idx1 = static_cast<int>(Adj[U].size());
    addEdge(U, V, Cap);
    int Idx2 = static_cast<int>(Adj[DV].size());
    addEdge(DV, DU, Cap);
    SymPairs.push_back({U, Idx1, DV, Idx2});
  }

  int64_t maxFlow(int S, int T) {
    int64_t Flow = 0;
    const int N = numNodes();
    SmallVector<int, 256> Q;
    while (true) {
      Level.assign(N, -1);
      Level[S] = 0;
      Q.assign({S});
      for (unsigned H = 0; H < Q.size(); ++H)
        for (const Edge &E : Adj[Q[H]])
          if (E.Cap > 0 && Level[E.To] < 0) {
            Level[E.To] = Level[Q[H]] + 1;
            Q.push_back(E.To);
          }
      if (Level[T] < 0)
        break;
      Ptr.assign(N, 0);
      while (int64_t P = dfs(S, T, std::numeric_limits<int64_t>::max() / 4))
        Flow += P;
    }
    return Flow;
  }

  bool inSourceSide(int U) const {
    return U >= 0 && U < static_cast<int>(Level.size()) && Level[U] >= 0;
  }

  /// Symmetrizes the residual network (f' = f + dual(f) on 2*Cap) so the
  /// residual graph is 100% skew-symmetric with exact integer capacities.
  void symmetrizeResidual() {
    for (const auto &SP : SymPairs) {
      Edge &E1 = Adj[SP.U1][SP.Idx1];
      Edge &R1 = Adj[E1.To][E1.Rev];
      Edge &E2 = Adj[SP.U2][SP.Idx2];
      Edge &R2 = Adj[E2.To][E2.Rev];
      int64_t Fwd = E1.Cap + E2.Cap;
      int64_t Rev = R1.Cap + R2.Cap;
      E1.Cap = E2.Cap = Fwd;
      R1.Cap = R2.Cap = Rev;
    }
  }

  /// Extract QPBO persistencies on a skew-symmetric residual network:
  ///   +1 => x_i = 1
  ///    0 => x_i = 0
  ///   -1 => odd-cycle frustrated tie (Scc[Pos(i)] == Scc[Neg(i)])
  void extractQPBOPersistencies(int S, int T, unsigned NumVars,
                                SmallVectorImpl<int8_t> &OutVal,
                                unsigned *OutStrong = nullptr,
                                unsigned *OutWeak = nullptr) const {
    const int N = numNodes();
    std::vector<uint8_t> InS(N, 0), InT(N, 0);
    SmallVector<int, 256> Q;

    InS[S] = 1;
    Q.assign({S});
    for (unsigned H = 0; H < Q.size(); ++H) {
      int U = Q[H];
      for (const Edge &E : Adj[U])
        if (E.Cap > 0 && !InS[E.To]) {
          InS[E.To] = 1;
          Q.push_back(E.To);
        }
    }

    InT[T] = 1;
    Q.assign({T});
    for (unsigned H = 0; H < Q.size(); ++H) {
      int U = Q[H];
      for (const Edge &E : Adj[U])
        if (Adj[E.To][E.Rev].Cap > 0 && !InT[E.To]) {
          InT[E.To] = 1;
          Q.push_back(E.To);
        }
    }

    // Iterative Tarjan SCC on V \ (InS U InT) in sink-first topological order
    std::vector<int> Dfn(N, -1), Low(N, -1), SccId(N, -1);
    std::vector<uint8_t> OnStk(N, 0);
    SmallVector<int, 256> Stk;
    struct Frame {
      int U;
      unsigned NextIdx;
    };
    SmallVector<Frame, 256> CallStk;
    int Timer = 0, NumScc = 0;
    SmallVector<int, 256> SccRep;

    // Visit Neg literals (odd) before Pos literals (even) so isolated 0-gain
    // ties naturally place Neg in S (x_i = 0) without breaking sink-first order.
    auto runTarjanFrom = [&](int Root) {
      if (InS[Root] || InT[Root] || Dfn[Root] >= 0)
        return;
      CallStk.push_back({Root, 0});
      Dfn[Root] = Low[Root] = Timer++;
      Stk.push_back(Root);
      OnStk[Root] = 1;

      while (!CallStk.empty()) {
        Frame &F = CallStk.back();
        int U = F.U;
        if (F.NextIdx < Adj[U].size()) {
          const Edge &E = Adj[U][F.NextIdx++];
          int V = E.To;
          if (E.Cap <= 0 || InS[V] || InT[V])
            continue;
          if (Dfn[V] < 0) {
            Dfn[V] = Low[V] = Timer++;
            Stk.push_back(V);
            OnStk[V] = 1;
            CallStk.push_back({V, 0});
          } else if (OnStk[V]) {
            Low[U] = std::min(Low[U], Dfn[V]);
          }
        } else {
          if (Low[U] == Dfn[U]) {
            SccRep.push_back(U);
            while (true) {
              int W = Stk.pop_back_val();
              OnStk[W] = 0;
              SccId[W] = NumScc;
              if (W == U)
                break;
            }
            ++NumScc;
          }
          int DoneU = U;
          CallStk.pop_back();
          if (!CallStk.empty())
            Low[CallStk.back().U] = std::min(Low[CallStk.back().U], Low[DoneU]);
        }
      }
    };
    for (int Root = 3; Root < N; Root += 2)
      runTarjanFrom(Root);
    for (int Root = 2; Root < N; Root += 2)
      runTarjanFrom(Root);

    // Exact skew-symmetric sink-first dual SCC assignment: put sink SCC C into
    // S (+1) and its dual source SCC Dual(C) into T (-1) whenever C != Dual(C).
    std::vector<int8_t> SccSide(NumScc, 0);
    for (int C = 0; C < NumScc; ++C) {
      if (SccSide[C] != 0)
        continue;
      int DualNode = DualOf[SccRep[C]];
      int DualC = (DualNode >= 0 && DualNode < N) ? SccId[DualNode] : -1;
      if (DualC >= 0 && DualC != C) {
        SccSide[C] = +1;
        SccSide[DualC] = -1;
      }
    }

    OutVal.assign(NumVars, -1);
    unsigned StrongCnt = 0, WeakCnt = 0;
    for (unsigned I = 0; I < NumVars; ++I) {
      int P = 2 + static_cast<int>(2 * I);
      int M = P + 1;
      if ((InS[P] && !InS[M]) || (InT[M] && !InT[P])) {
        OutVal[I] = 1;
        ++StrongCnt;
      } else if ((InS[M] && !InS[P]) || (InT[P] && !InT[M])) {
        OutVal[I] = 0;
        ++StrongCnt;
      } else if (SccId[P] >= 0 && SccSide[SccId[P]] != 0) {
        OutVal[I] = (SccSide[SccId[P]] > 0) ? 1 : 0;
        ++WeakCnt;
      } else {
        OutVal[I] = -1;
      }
    }
    if (OutStrong)
      *OutStrong = StrongCnt;
    if (OutWeak)
      *OutWeak = WeakCnt;
  }
};

template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename VGPRSlotsFn>
AcyclicQAPResult
solveQPBOMatching(const BasicBlock *LeftBB, const BasicBlock *RightBB,
                  const BlockDDGT &DDGL, const BlockDDGT &DDGR,
                  const DenseSet<PairKey> &MergePhiSeedSet,
                  const DenseSet<ValPair> &FreeExtSelects,
                  const AcyclicQAPConfig &Cfg, CanMatchFn &&canMatch,
                  IsCommFn &&isComm2Op, InstBenFn &&getInstBen,
                  CoalesceFn &&getCoalesce, VGPRSlotsFn &&getVGPRSlots,
                  QPBOStats *OutStats = nullptr) {
  AcyclicQAPResult Out;
  const unsigned NL = DDGL.Insts.size(), NR = DDGR.Insts.size();
  if (NL == 0 || NR == 0 || NL + NR > 8192)
    return Out;

  auto isInBlock = [](const Value *V, const BasicBlock *BB) -> bool {
    auto *I = dyn_cast<Instruction>(V);
    return I && I->getParent() == BB;
  };
  auto opSelectCost = [&](const Value *V) -> double {
    return V->getType()->isIntegerTy(1)
               ? 0.5 * Cfg.CostSelectUnit
               : Cfg.CostSelectUnit * std::max(1, getVGPRSlots(V->getType()));
  };
  auto canPair = [&](Instruction *U, Instruction *V) -> bool {
    if (!canMatch(U, V))
      return false;
    if (isa<SelectInst>(U) && isa<SelectInst>(V) &&
        U->getOperand(0) != V->getOperand(0)) {
      auto *CL = dyn_cast<Instruction>(U->getOperand(0));
      auto *CR = dyn_cast<Instruction>(V->getOperand(0));
      if (!(CL && CR && CL->getParent() == LeftBB &&
            CR->getParent() == RightBB && canMatch(CL, CR)))
        return false;
    }
    return true;
  };
  auto forEachOpPair = [](const Instruction *U, const Instruction *V, bool Swap,
                          auto &&Fn) {
    unsigned NumOps = U->getNumOperands();
    SmallVector<ValPair, 4> Seen;
    for (unsigned K = 0; K < NumOps; ++K) {
      Value *OpL = U->getOperand(K);
      Value *OpR = V->getOperand(Swap ? (1 - K) : K);
      if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR)) {
        Fn(OpL, OpR, /*IsIdent=*/true);
        continue;
      }
      if (std::find(Seen.begin(), Seen.end(), ValPair{OpL, OpR}) != Seen.end())
        continue;
      Seen.push_back({OpL, OpR});
      Fn(OpL, OpR, /*IsIdent=*/false);
    }
  };
  auto baseGainOfPair = [&](unsigned IL, unsigned IR) -> double {
    Instruction *U = DDGL.Insts[IL], *V = DDGR.Insts[IR];
    double Base = std::min(getInstBen(U), getInstBen(V)) + getCoalesce(U, V) +
                  (MergePhiSeedSet.count({IL, IR}) ? opSelectCost(U) : 0.0);
    Base -= 0.02 * std::abs(static_cast<double>(IL) / NL -
                            static_cast<double>(IR) / NR);
    return Base;
  };

  //===--------------------------------------------------------------------===//
  // 1. Compiler-Guided Candidate Sparsification (FineKey + Bidirectional TreeSim)
  //===--------------------------------------------------------------------===//
  using FineKey =
      std::tuple<unsigned, unsigned, const Type *, const Type *, uintptr_t>;
  auto makeKey = [](const Instruction *I) -> FineKey {
    const Type *Op0Ty =
        I->getNumOperands() ? I->getOperand(0)->getType() : nullptr;
    uintptr_t Sub = 0;
    if (auto *CI = dyn_cast<CallInst>(I))
      Sub = reinterpret_cast<uintptr_t>(CI->getCalledFunction());
    else if (auto *Cmp = dyn_cast<CmpInst>(I))
      Sub = static_cast<uintptr_t>(Cmp->getPredicate());
    else if (auto *GEP = dyn_cast<GetElementPtrInst>(I))
      Sub = (reinterpret_cast<uintptr_t>(GEP->getSourceElementType()) << 1) |
            (GEP->isInBounds() ? 1ULL : 0ULL);
    else if (auto *LI = dyn_cast<LoadInst>(I))
      Sub = (static_cast<uintptr_t>(LI->getPointerAddressSpace()) << 1) |
            (LI->isVolatile() ? 1ULL : 0ULL);
    else if (auto *SI = dyn_cast<StoreInst>(I))
      Sub = (static_cast<uintptr_t>(SI->getPointerAddressSpace()) << 1) |
            (SI->isVolatile() ? 1ULL : 0ULL);
    return {I->getOpcode(), I->getNumOperands(), I->getType(), Op0Ty, Sub};
  };

  struct Bucket {
    SmallVector<unsigned, 32> NodesL, NodesR;
    unsigned Rows = 0, Cols = 0;
    std::vector<int> DenseIdx;
  };
  std::map<FineKey, unsigned> BucketMap;
  SmallVector<Bucket, 24> Buckets;
  SmallVector<std::pair<int, unsigned>, 64> LocL(NL, {-1, 0}),
      LocR(NR, {-1, 0});

  for (unsigned IL = 0; IL < NL; ++IL) {
    auto &BIdx = BucketMap.emplace(makeKey(DDGL.Insts[IL]), Buckets.size())
                     .first->second;
    if (BIdx == Buckets.size())
      Buckets.emplace_back();
    LocL[IL] = {static_cast<int>(BIdx),
                static_cast<unsigned>(Buckets[BIdx].NodesL.size())};
    Buckets[BIdx].NodesL.push_back(IL);
  }
  for (unsigned IR = 0; IR < NR; ++IR) {
    auto It = BucketMap.find(makeKey(DDGR.Insts[IR]));
    if (It == BucketMap.end())
      continue;
    unsigned BIdx = It->second;
    LocR[IR] = {static_cast<int>(BIdx),
                static_cast<unsigned>(Buckets[BIdx].NodesR.size())};
    Buckets[BIdx].NodesR.push_back(IR);
  }

  DenseMap<const Value *, unsigned> ExtCountL, ExtCountR;
  auto countExtOps = [&](const BlockDDGT &DDG, const BasicBlock *BB,
                         auto &Cnt) {
    for (Instruction *Inst : DDG.Insts) {
      SmallVector<const Value *, 4> Seen;
      for (Value *Op : Inst->operands())
        if (!isa<UndefValue>(Op) && !isInBlock(Op, BB) &&
            std::find(Seen.begin(), Seen.end(), Op) == Seen.end()) {
          Seen.push_back(Op);
          Cnt[Op]++;
        }
    }
  };
  countExtOps(DDGL, LeftBB, ExtCountL);
  countExtOps(DDGR, RightBB, ExtCountR);

  struct RawCand {
    unsigned IL, IR, BIdx, Row, Col;
    double BaseGain;
  };
  std::vector<RawCand> RawCands;
  DenseMap<PairKey, int> LargeCandMap;
  const int64_t DiagWin = (std::max(NL, NR) > 512) ? 18 : 24;

  for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
    auto &B = Buckets[BIdx];
    B.Rows = B.NodesL.size();
    B.Cols = B.NodesR.size();
    if (!B.Rows || !B.Cols ||
        static_cast<uint64_t>(B.Rows) * B.Cols > 2000000ULL) {
      B.Rows = B.Cols = 0;
      continue;
    }
    const bool UseDense = (static_cast<uint64_t>(B.Rows) * B.Cols <= 2048ULL);
    if (UseDense)
      B.DenseIdx.assign(static_cast<size_t>(B.Rows) * B.Cols, -1);

    for (unsigned R = 0; R < B.Rows; ++R) {
      unsigned IL = B.NodesL[R];
      Instruction *U = DDGL.Insts[IL];
      for (unsigned C = 0; C < B.Cols; ++C) {
        if (!UseDense) {
          int64_t Diff = std::abs(static_cast<int64_t>(R) * B.Cols -
                                  static_cast<int64_t>(C) * B.Rows);
          if (Diff > DiagWin * std::max(B.Rows, B.Cols) &&
              !MergePhiSeedSet.count({IL, B.NodesR[C]}))
            continue;
        }
        unsigned IR = B.NodesR[C];
        if (!canPair(U, DDGR.Insts[IR]))
          continue;
        RawCands.push_back({IL, IR, BIdx, R, C, baseGainOfPair(IL, IR)});
      }
    }
  }

  auto finishWithOracle = [&]() -> AcyclicQAPResult {
    if (Cfg.RunExactBnB && std::max(NL, NR) <= Cfg.ExactMaxInsts) {
      Out = solveAcyclicQAP(
          LeftBB, RightBB, DDGL, DDGR, MergePhiSeedSet, FreeExtSelects, Cfg,
          std::forward<CanMatchFn>(canMatch),
          std::forward<IsCommFn>(isComm2Op),
          std::forward<InstBenFn>(getInstBen),
          std::forward<CoalesceFn>(getCoalesce),
          std::forward<VGPRSlotsFn>(getVGPRSlots), &Out);
    }
    return Out;
  };

  if (RawCands.empty())
    return finishWithOracle();

  std::sort(RawCands.begin(), RawCands.end(),
            [](const RawCand &A, const RawCand &B) {
              unsigned SA = A.IL + A.IR, SB = B.IL + B.IR;
              return (SA != SB) ? (SA < SB)
                                : ((A.IL != B.IL) ? (A.IL < B.IL)
                                                  : (A.IR < B.IR));
            });

  for (unsigned Id = 0; Id < RawCands.size(); ++Id) {
    const auto &RC = RawCands[Id];
    auto &B = Buckets[RC.BIdx];
    if (!B.DenseIdx.empty())
      B.DenseIdx[static_cast<size_t>(RC.Row) * B.Cols + RC.Col] =
          static_cast<int>(Id);
    else
      LargeCandMap[{RC.IL, RC.IR}] = static_cast<int>(Id);
  }

  auto getRawId = [&](unsigned IL, unsigned IR) -> int {
    int BL = LocL[IL].first;
    if (BL < 0 || LocR[IR].first != BL || !Buckets[BL].Rows)
      return -1;
    const auto &B = Buckets[BL];
    if (!B.DenseIdx.empty())
      return B.DenseIdx[static_cast<size_t>(LocL[IL].second) * B.Cols +
                        LocR[IR].second];
    auto It = LargeCandMap.find({IL, IR});
    return (It != LargeCandMap.end()) ? It->second : -1;
  };

  // Single-pass Forward + Backward Expression-DAG Similarity (1-WL + TreeSim)
  const unsigned NumRaw = RawCands.size();
  std::vector<double> FwdVal(NumRaw, -1e9), UpTreeBonus(NumRaw, 0.0),
      MaxDownVal(NumRaw, 0.0), DownTreeBonus(NumRaw, 0.0),
      RankScore(NumRaw, -1e9);

  using ProdRef = std::pair<int, std::pair<double, double>>;
  auto evalRawOrient = [&](const RawCand &RC, bool Swap, double &OutBonus,
                           SmallVectorImpl<ProdRef> *Prods) -> double {
    Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
    unsigned NumOps = U->getNumOperands();
    double Pen = 0.0, Bonus = 0.0;
    SmallVector<ValPair, 4> Seen;
    SmallVector<unsigned, 4> ClaimL, ClaimR;
    for (unsigned K = 0; K < NumOps; ++K) {
      Value *OpL = U->getOperand(K);
      Value *OpR = V->getOperand(Swap ? (1 - K) : K);
      double SC = opSelectCost(OpL);
      if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR)) {
        Bonus += isa<Constant>(OpL) ? 0.15 * SC : 0.45 * SC;
        continue;
      }
      if (std::find(Seen.begin(), Seen.end(), ValPair{OpL, OpR}) !=
          Seen.end()) {
        Bonus += 0.20 * SC;
        continue;
      }
      Seen.push_back({OpL, OpR});
      if (FreeExtSelects.count({OpL, OpR})) {
        Bonus += 0.30 * SC;
        continue;
      }
      bool InL = isInBlock(OpL, LeftBB), InR = isInBlock(OpR, RightBB);
      if (InL && InR) {
        unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
        unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
        bool Busy =
            (std::find(ClaimL.begin(), ClaimL.end(), DL) != ClaimL.end()) ||
            (std::find(ClaimR.begin(), ClaimR.end(), DR) != ClaimR.end());
        if (!Busy && DL < RC.IL && DR < RC.IR) {
          int PId = getRawId(DL, DR);
          if (PId >= 0 && FwdVal[PId] > -1e8) {
            ClaimL.push_back(DL);
            ClaimR.push_back(DR);
            double Up = std::min(SC, std::max(0.0, FwdVal[PId] + SC));
            Pen += (SC - Up);
            const double PropW = 0.45 / std::max(1u, NumOps);
            Bonus += PropW * (std::max(0.0, FwdVal[PId] + SC) + UpTreeBonus[PId]);
            if (Prods)
              Prods->push_back({PId, {SC, Up}});
            continue;
          }
        }
        Pen += SC;
      } else if (!InL && !InR) {
        unsigned Mult =
            std::max(1u, std::min(ExtCountL.lookup(OpL), ExtCountR.lookup(OpR)));
        Pen += SC / static_cast<double>(Mult);
      } else {
        Pen += SC;
      }
    }
    OutBonus = Bonus;
    return Pen;
  };

  for (unsigned Id = 0; Id < NumRaw; ++Id) {
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL];
    double B0 = 0.0, BestPen = evalRawOrient(RC, false, B0, nullptr), BestB = B0;
    if (isComm2Op(U) && U->getNumOperands() == 2) {
      double B1 = 0.0, P1 = evalRawOrient(RC, true, B1, nullptr);
      if (P1 < BestPen - 1e-9 || (std::abs(P1 - BestPen) <= 1e-9 && B1 > BestB)) {
        BestPen = P1;
        BestB = B1;
      }
    }
    FwdVal[Id] = RC.BaseGain - BestPen;
    UpTreeBonus[Id] = BestB + (MergePhiSeedSet.count({RC.IL, RC.IR}) ? 1.5 : 0.0);
  }

  for (int Id = static_cast<int>(NumRaw) - 1; Id >= 0; --Id) {
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL];
    double Down = std::min(opSelectCost(U), MaxDownVal[Id]);
    double Viability = FwdVal[Id] + Down;
    if (Viability > -0.05)
      RankScore[Id] = Viability + UpTreeBonus[Id] + DownTreeBonus[Id];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
      double DummyB = 0.0;
      SmallVector<ProdRef, 4> Prods;
      double G = (RC.BaseGain - evalRawOrient(RC, O == 1, DummyB, &Prods)) + Down;
      for (const auto &Pr : Prods) {
        double GC = G + (Pr.second.first - Pr.second.second);
        if (GC > MaxDownVal[Pr.first])
          MaxDownVal[Pr.first] = GC;
        if (G > 0.0)
          DownTreeBonus[Pr.first] =
              std::max(DownTreeBonus[Pr.first], 0.25 * (G + DownTreeBonus[Id]));
      }
    }
  }

  //===--------------------------------------------------------------------===//
  // 1b. Degree-<=2 Two-Matching Network-Flow Sparsification (M^(1*) U M^(2))
  //     Constructs a K_3-free bipartite candidate subgraph via Successive
  //     Shortest Path (Dijkstra + Johnson potentials) Min-Cost Max-Flow so
  //     1-to-1 constraints have ZERO >=3-clique LP integrality gap in QPBO!
  //===--------------------------------------------------------------------===//
  struct SparseWeightedArc {
    unsigned Row, Col, RawId;
    double Weight;
  };
  auto solveSparseMinCostMatching =
      [](unsigned Rows, unsigned Cols,
         const SmallVectorImpl<SparseWeightedArc> &Arcs,
         SmallVectorImpl<unsigned> &OutRawIds) {
        if (!Rows || !Cols || Arcs.empty())
          return;
        const bool Flip = (Rows > Cols);
        const unsigned NL0 = Flip ? Cols : Rows;
        const unsigned NR0 = Flip ? Rows : Cols;
        double MaxW = 0.0;
        for (const auto &A : Arcs)
          if (A.Weight > MaxW)
            MaxW = A.Weight;
        if (MaxW <= 0.0)
          return;
        const int64_t Shift =
            static_cast<int64_t>(std::llround((MaxW + 1.0) * 10000.0));

        struct MCEdge {
          int To, Rev;
          int Cap;
          int64_t Cost;
          int RawId;
        };
        const int Src0 = 0, Snk0 = static_cast<int>(1 + NL0 + NR0);
        const int VTot = Snk0 + 1;
        std::vector<SmallVector<MCEdge, 8>> G(VTot);
        auto addMC = [&](int U, int V, int Cap, int64_t Cost, int RId) {
          G[U].push_back({V, static_cast<int>(G[V].size()), Cap, Cost, RId});
          G[V].push_back(
              {U, static_cast<int>(G[U].size()) - 1, 0, -Cost, -1});
        };
        for (unsigned I = 0; I < NL0; ++I)
          addMC(Src0, 1 + static_cast<int>(I), 1, 0, -1);
        for (unsigned J = 0; J < NR0; ++J)
          addMC(1 + static_cast<int>(NL0 + J), Snk0, 1, 0, -1);
        for (const auto &A : Arcs) {
          if (A.Weight <= 0.0)
            continue;
          unsigned R = Flip ? A.Col : A.Row;
          unsigned C = Flip ? A.Row : A.Col;
          int64_t Cost = std::max<int64_t>(
              0, Shift - static_cast<int64_t>(std::llround(A.Weight * 10000.0)));
          addMC(1 + static_cast<int>(R), 1 + static_cast<int>(NL0 + C), 1, Cost,
                static_cast<int>(A.RawId));
        }

        const int64_t INF64 = std::numeric_limits<int64_t>::max() / 4;
        std::vector<int64_t> Pot(VTot, 0), Dist(VTot, INF64);
        std::vector<int> PrevU(VTot, -1), PrevE(VTot, -1);
        std::vector<uint8_t> Vis(VTot, 0);
        using QItem = std::pair<int64_t, int>;
        std::priority_queue<QItem, std::vector<QItem>, std::greater<QItem>> PQ;

        while (true) {
          std::fill(Dist.begin(), Dist.end(), INF64);
          Dist[Src0] = 0;
          if (VTot <= 320) {
            std::fill(Vis.begin(), Vis.end(), 0);
            for (int Step = 0; Step < VTot; ++Step) {
              int U = -1;
              int64_t BestD = INF64;
              for (int X = 0; X < VTot; ++X)
                if (!Vis[X] && Dist[X] < BestD) {
                  BestD = Dist[X];
                  U = X;
                }
              if (U < 0)
                break;
              Vis[U] = 1;
              for (int EI = 0; EI < static_cast<int>(G[U].size()); ++EI) {
                const MCEdge &E = G[U][EI];
                if (E.Cap <= 0)
                  continue;
                int64_t ND = BestD + E.Cost + Pot[U] - Pot[E.To];
                if (ND < Dist[E.To]) {
                  Dist[E.To] = ND;
                  PrevU[E.To] = U;
                  PrevE[E.To] = EI;
                }
              }
            }
          } else {
            PQ.push({0, Src0});
            while (!PQ.empty()) {
              auto Top = PQ.top();
              PQ.pop();
              int64_t D = Top.first;
              int U = Top.second;
              if (D != Dist[U])
                continue;
              for (int EI = 0; EI < static_cast<int>(G[U].size()); ++EI) {
                const MCEdge &E = G[U][EI];
                if (E.Cap <= 0)
                  continue;
                int64_t ND = D + E.Cost + Pot[U] - Pot[E.To];
                if (ND < Dist[E.To]) {
                  Dist[E.To] = ND;
                  PrevU[E.To] = U;
                  PrevE[E.To] = EI;
                  PQ.push({ND, E.To});
                }
              }
            }
          }
          if (Dist[Snk0] >= INF64)
            break;
          int64_t TrueCost = Dist[Snk0] + Pot[Snk0] - Pot[Src0];
          if (TrueCost >= Shift)
            break; // Net marginal weight gain <= 0
          for (int U = 0; U < VTot; ++U)
            if (Dist[U] < INF64)
              Pot[U] += Dist[U];
          for (int V = Snk0; V != Src0; V = PrevU[V]) {
            int U = PrevU[V], EI = PrevE[V];
            G[U][EI].Cap -= 1;
            G[V][G[U][EI].Rev].Cap += 1;
          }
        }

        for (unsigned I = 0; I < NL0; ++I)
          for (const MCEdge &E : G[1 + I])
            if (E.RawId >= 0 && E.Cap == 0)
              OutRawIds.push_back(static_cast<unsigned>(E.RawId));
      };

  SmallVector<SmallVector<unsigned, 32>, 24> BucketRaw(Buckets.size());
  for (unsigned Id = 0; Id < NumRaw; ++Id)
    BucketRaw[RawCands[Id].BIdx].push_back(Id);

  // Flow 1: Global Product-DAG Walk Min-Cost Flow -> M^(1)
  SmallVector<unsigned, 128> M1Ids;
  for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
    const auto &B = Buckets[BIdx];
    if (!B.Rows || !B.Cols || BucketRaw[BIdx].empty())
      continue;
    SmallVector<SparseWeightedArc, 64> Arcs;
    for (unsigned Id : BucketRaw[BIdx]) {
      const auto &RC = RawCands[Id];
      double W = RankScore[Id] +
                 (MergePhiSeedSet.count({RC.IL, RC.IR}) ? 6.0 : 0.0);
      if (W > 1e-4)
        Arcs.push_back({RC.Row, RC.Col, Id, W});
    }
    solveSparseMinCostMatching(B.Rows, B.Cols, Arcs, M1Ids);
  }

  // Compute 1-step M^(1)-consistent edge scores (resolves symmetric leaf tiles)
  SmallVector<int, 64> P1L(NL, -1);
  for (unsigned Id : M1Ids)
    P1L[RawCands[Id].IL] = static_cast<int>(RawCands[Id].IR);

  DenseMap<ValPair, unsigned> M1OpCnt;
  DenseMap<PairKey, double> DownSav1;
  for (unsigned Id : M1Ids) {
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
      forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
        if (Ident)
          return;
        if (!isInBlock(OpL, LeftBB) && !isInBlock(OpR, RightBB))
          M1OpCnt[{OpL, OpR}]++;
        if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
          DownSav1[{DL, DR}] += opSelectCost(OpL);
        }
      });
  }

  std::vector<double> FlowRefined(NumRaw, -1e9);
  for (unsigned Id = 0; Id < NumRaw; ++Id) {
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    double BestPen = 1e18;
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
      double P = 0.0;
      forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
        if (Ident || FreeExtSelects.count({OpL, OpR}))
          return;
        double SC = opSelectCost(OpL);
        bool InL = isInBlock(OpL, LeftBB), InR = isInBlock(OpR, RightBB);
        if (InL && InR) {
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
          if (P1L[DL] == static_cast<int>(DR))
            return;
          P += SC;
        } else if (!InL && !InR) {
          unsigned Mult = std::max(1u, M1OpCnt.lookup({OpL, OpR}));
          P += SC / static_cast<double>(Mult);
        } else {
          P += SC;
        }
      });
      BestPen = std::min(BestPen, P);
    }
    double DS = std::min(opSelectCost(U), DownSav1.lookup({RC.IL, RC.IR}));
    FlowRefined[Id] = RC.BaseGain + DS - BestPen;
  }

  // Flow 1*: Refined Primary Matching M^(1*) + Flow 2: Disjoint Runner-Up M^(2)
  SmallVector<unsigned, 128> M1StarIds, M2Ids;
  std::vector<uint8_t> InM1Star(NumRaw, 0);
  const bool RunDisjointM2 = (std::max(NL, NR) <= 256);
  for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
    const auto &B = Buckets[BIdx];
    if (!B.Rows || !B.Cols || BucketRaw[BIdx].empty())
      continue;
    SmallVector<SparseWeightedArc, 64> Arcs1;
    for (unsigned Id : BucketRaw[BIdx]) {
      if (RankScore[Id] <= -1e8 && FlowRefined[Id] <= 0.0)
        continue;
      const auto &RC = RawCands[Id];
      double W = FlowRefined[Id] + 0.35 * std::max(0.0, RankScore[Id]) +
                 (MergePhiSeedSet.count({RC.IL, RC.IR}) ? 6.0 : 0.0);
      if (W > 1e-4)
        Arcs1.push_back({RC.Row, RC.Col, Id, W});
    }
    unsigned PrevSz = M1StarIds.size();
    solveSparseMinCostMatching(B.Rows, B.Cols, Arcs1, M1StarIds);
    for (unsigned K0 = PrevSz; K0 < M1StarIds.size(); ++K0)
      InM1Star[M1StarIds[K0]] = 1;

    if (RunDisjointM2) {
      SmallVector<SparseWeightedArc, 64> Arcs2;
      for (unsigned Id : BucketRaw[BIdx]) {
        if (InM1Star[Id] || (RankScore[Id] <= 0.0 && FlowRefined[Id] <= 0.0))
          continue;
        const auto &RC = RawCands[Id];
        double W = 0.50 * std::max(0.0, FlowRefined[Id]) +
                   0.50 * std::max(0.0, RankScore[Id]);
        if (W > 1e-4)
          Arcs2.push_back({RC.Row, RC.Col, Id, W});
      }
      solveSparseMinCostMatching(B.Rows, B.Cols, Arcs2, M2Ids);
    }
  }

  struct CandNode {
    unsigned IL, IR;
    double BaseGain, Rank;
  };
  SmallVector<CandNode, 128> Cands;
  DenseMap<PairKey, unsigned> CandIdx;
  SmallVector<unsigned, 64> DegL(NL, 0), DegR(NR, 0);
  auto addCandRaw = [&](unsigned Id) {
    const auto &RC = RawCands[Id];
    if (CandIdx.count({RC.IL, RC.IR}))
      return;
    double R = std::max(RankScore[Id], FlowRefined[Id]);
    unsigned Idx = Cands.size();
    Cands.push_back({RC.IL, RC.IR, RC.BaseGain, R});
    CandIdx[{RC.IL, RC.IR}] = Idx;
    DegL[RC.IL]++;
    DegR[RC.IR]++;
  };
  for (unsigned Id : M1StarIds)
    addCandRaw(Id);
  for (unsigned Id : M2Ids)
    addCandRaw(Id);
  for (unsigned Id : M1Ids)
    if (DegL[RawCands[Id].IL] < 2 && DegR[RawCands[Id].IR] < 2)
      addCandRaw(Id);
  // Upward operand closure strictly preserving Degree <= 2 (K_3-free!)
  for (unsigned I = 0; I < Cands.size(); ++I) {
    Instruction *U = DDGL.Insts[Cands[I].IL], *V = DDGR.Insts[Cands[I].IR];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
      forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
        if (Ident || !isInBlock(OpL, LeftBB) || !isInBlock(OpR, RightBB))
          return;
        unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
        unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
        if (CandIdx.count({DL, DR}) || DegL[DL] >= 2 || DegR[DR] >= 2)
          return;
        int RId = getRawId(DL, DR);
        if (RId >= 0)
          addCandRaw(static_cast<unsigned>(RId));
      });
  }

  const unsigned K = Cands.size();
  if (K == 0)
    return finishWithOracle();

  //===--------------------------------------------------------------------===//
  // 2. Build Skew-Symmetric Doubled QPBO Flow Network G_{2V}
  //===--------------------------------------------------------------------===//
  // Scale 1e5 preserves fine diagonal symmetry-breaking while allowing up to
  // 8 exact 2-branch probing symmetrizations (>10^5x below int64_t max).
  constexpr double HALF_SCALE = 100000.0;
  constexpr int64_t INF_CAP = 100000000000LL; // 1e11 << 2^62
  auto toHalfCap = [](double W) -> int64_t {
    return static_cast<int64_t>(std::llround(W * HALF_SCALE));
  };
  auto posN = [](unsigned I) -> int { return 2 + static_cast<int>(2 * I); };
  auto negN = [](unsigned I) -> int { return 3 + static_cast<int>(2 * I); };

  QPBODinicFlow Flow(K);
  const int Src = 0, Snk = 1;

  // 2a. 1-to-1 Mutual-Exclusion Conflict Edges
  SmallVector<SmallVector<unsigned, 6>, 64> ByL(NL), ByR(NR);
  for (unsigned I = 0; I < K; ++I) {
    ByL[Cands[I].IL].push_back(I);
    ByR[Cands[I].IR].push_back(I);
  }
  DenseSet<PairKey> AddedConflict;
  auto addConflict = [&](unsigned A, unsigned B) {
    if (A == B)
      return;
    if (A > B)
      std::swap(A, B);
    if (AddedConflict.insert({A, B}).second)
      Flow.addSymEdge(posN(A), negN(B), INF_CAP);
  };
  for (unsigned IL = 0; IL < NL; ++IL)
    for (unsigned A = 0; A < ByL[IL].size(); ++A)
      for (unsigned B = A + 1; B < ByL[IL].size(); ++B)
        addConflict(ByL[IL][A], ByL[IL][B]);
  for (unsigned IR = 0; IR < NR; ++IR)
    for (unsigned A = 0; A < ByR[IR].size(); ++A)
      for (unsigned B = A + 1; B < ByR[IR].size(); ++B)
        addConflict(ByR[IR][A], ByR[IR][B]);

  // 2b. 2-Pair Crossing Cycle Conflict Edges
  if (K <= 600) {
    auto buildReach = [](const BlockDDGT &DDG, unsigned N, unsigned &Words,
                         std::vector<uint64_t> &Bits) {
      Words = (N + 63) / 64;
      Bits.assign(static_cast<size_t>(N) * Words, 0ULL);
      for (int U = static_cast<int>(N) - 1; U >= 0; --U) {
        Bits[static_cast<size_t>(U) * Words + (U >> 6)] |= (1ULL << (U & 63));
        for (unsigned S : DDG.Succs[U])
          for (unsigned W = 0; W < Words; ++W)
            Bits[static_cast<size_t>(U) * Words + W] |=
                Bits[static_cast<size_t>(S) * Words + W];
      }
    };
    unsigned WL = 0, WR = 0;
    std::vector<uint64_t> BitsL, BitsR;
    buildReach(DDGL, NL, WL, BitsL);
    buildReach(DDGR, NR, WR, BitsR);
    auto hasP = [](const std::vector<uint64_t> &Bits, unsigned Words,
                   unsigned U, unsigned V) -> bool {
      return (Bits[static_cast<size_t>(U) * Words + (V >> 6)] >> (V & 63)) &
             1ULL;
    };
    for (unsigned I = 0; I < K; ++I) {
      unsigned UI = Cands[I].IL, VI = Cands[I].IR;
      for (unsigned J = I + 1; J < K; ++J) {
        unsigned UJ = Cands[J].IL, VJ = Cands[J].IR;
        if (UI == UJ || VI == VJ)
          continue;
        if ((hasP(BitsL, WL, UI, UJ) && hasP(BitsR, WR, VJ, VI)) ||
            (hasP(BitsL, WL, UJ, UI) && hasP(BitsR, WR, VI, VJ)))
          addConflict(I, J);
      }
    }
  }

  // 2c. Unary Rewards & Submodular Synergy / SelectCache Relay Edges
  DenseMap<ValPair, unsigned> CandOpFreq;
  for (unsigned I = 0; I < K; ++I) {
    Instruction *U = DDGL.Insts[Cands[I].IL], *V = DDGR.Insts[Cands[I].IR];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
      forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
        if (!Ident)
          CandOpFreq[{OpL, OpR}]++;
      });
  }

  struct ValGroup {
    double Cost = 0.0;
    SmallVector<unsigned, 4> Users;
  };
  DenseMap<ValPair, ValGroup> ValMap;
  SmallVector<ValPair, 128> ValOrder;

  for (unsigned I = 0; I < K; ++I) {
    double W = Cands[I].BaseGain;
    int64_t HCap = toHalfCap(std::abs(W));
    if (W >= 0.0)
      Flow.addSymEdge(Src, posN(I), HCap);
    else
      Flow.addSymEdge(posN(I), Snk, HCap);

    Instruction *U = DDGL.Insts[Cands[I].IL], *V = DDGR.Insts[Cands[I].IR];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    auto orientScore = [&](bool Swap) -> double {
      double S = 0.0;
      SmallVector<unsigned, 4> CL, CR;
      forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
        double SC = opSelectCost(OpL);
        if (Ident || FreeExtSelects.count({OpL, OpR})) {
          S += SC;
          return;
        }
        if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
          auto It = CandIdx.find({DL, DR});
          if (It != CandIdx.end() &&
              std::find(CL.begin(), CL.end(), DL) == CL.end() &&
              std::find(CR.begin(), CR.end(), DR) == CR.end()) {
            CL.push_back(DL);
            CR.push_back(DR);
            double PosR = std::max(0.0, Cands[It->second].Rank);
            S += 0.90 * SC + 0.20 * SC * (PosR / (PosR + 10.0));
            return;
          }
        }
        if (CandOpFreq.lookup({OpL, OpR}) > 1)
          S += 0.45 * SC;
      });
      return S;
    };
    bool Swap = Comm2 && (orientScore(true) > orientScore(false) + 1e-9);
    forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
      if (Ident || FreeExtSelects.count({OpL, OpR}))
        return;
      auto It = ValMap.find({OpL, OpR});
      if (It == ValMap.end()) {
        ValOrder.push_back({OpL, OpR});
        ValMap[{OpL, OpR}] = {opSelectCost(OpL), {I}};
      } else {
        It->second.Users.push_back(I);
      }
    });
  }

  for (const ValPair &VP : ValOrder) {
    const auto &VG = ValMap[VP];
    int64_t HCap = toHalfCap(VG.Cost);
    if (HCap <= 0)
      continue;
    int Prod = -1;
    if (isInBlock(VP.first, LeftBB) && isInBlock(VP.second, RightBB)) {
      auto It = CandIdx.find({DDGL.InstToIdx.lookup(cast<Instruction>(VP.first)),
                              DDGR.InstToIdx.lookup(cast<Instruction>(VP.second))});
      if (It != CandIdx.end())
        Prod = static_cast<int>(It->second);
    }

    if (Prod < 0) {
      auto Z = Flow.addDualNodePair();
      Flow.addSymEdge(Z.first, Snk, HCap);
      for (unsigned UIdx : VG.Users)
        Flow.addSymEdge(posN(UIdx), Z.first, INF_CAP);
    } else if (VG.Users.size() == 1) {
      if (VG.Users[0] != static_cast<unsigned>(Prod))
        Flow.addSymEdge(posN(VG.Users[0]), posN(Prod), HCap);
    } else {
      auto Z = Flow.addDualNodePair();
      Flow.addSymEdge(Z.first, posN(Prod), HCap);
      for (unsigned UIdx : VG.Users)
        if (UIdx != static_cast<unsigned>(Prod))
          Flow.addSymEdge(posN(UIdx), Z.first, INF_CAP);
    }
  }

  //===--------------------------------------------------------------------===//
  // 3. Single Max-Flow + Exact Skew-Symmetrization + Tarjan SCC Autarky
  //===--------------------------------------------------------------------===//
  Flow.maxFlow(Src, Snk);
  Flow.symmetrizeResidual();

  SmallVector<int8_t, 128> Val;
  unsigned Strong0 = 0, Weak0 = 0, OddFixes = 0;
  Flow.extractQPBOPersistencies(Src, Snk, K, Val, &Strong0, &Weak0);

  // Resolve any remaining 2-cycle odd-triangle ties (Val[I] == -1) via Exact
  // 2-Branch QPBO Min-Cut Probing (Cut(x_p=1) vs Cut(x_p=0)) on the residual
  // network when K <= 400, plus Rank-ordered independent-set fallback.
  auto hasConflictPair = [&](unsigned A, unsigned B) -> bool {
    if (A == B || Cands[A].IL == Cands[B].IL || Cands[A].IR == Cands[B].IR)
      return true;
    if (A > B)
      std::swap(A, B);
    return AddedConflict.count({A, B}) > 0;
  };

  if (K <= 400) {
    for (unsigned ProbeStep = 0; ProbeStep < 8; ++ProbeStep) {
      int Pivot = -1;
      double BestR = -1e18;
      for (unsigned I = 0; I < K; ++I)
        if (Val[I] == -1 && Cands[I].Rank > BestR) {
          BestR = Cands[I].Rank;
          Pivot = static_cast<int>(I);
        }
      if (Pivot < 0)
        break;
      ++OddFixes;
      int64_t ProbeInf = INF_CAP << (ProbeStep + 1);
      QPBODinicFlow Probe1 = Flow;
      Probe1.addSymEdge(Src, posN(Pivot), ProbeInf);
      int64_t Delta1 = Probe1.maxFlow(Src, Snk);

      QPBODinicFlow Probe0 = Flow;
      Probe0.addSymEdge(posN(Pivot), Snk, ProbeInf);
      int64_t Delta0 = Probe0.maxFlow(Src, Snk);

      bool PickOne =
          (Delta1 < Delta0) || (Delta1 == Delta0 && Cands[Pivot].Rank > 0.0);
      Flow = PickOne ? std::move(Probe1) : std::move(Probe0);
      Flow.symmetrizeResidual();
      SmallVector<int8_t, 128> NextVal;
      Flow.extractQPBOPersistencies(Src, Snk, K, NextVal);
      for (unsigned I = 0; I < K; ++I)
        if (Val[I] == -1 && NextVal[I] != -1)
          Val[I] = NextVal[I];
      if (Val[Pivot] == -1)
        Val[Pivot] = PickOne ? 1 : 0;
    }
  }

  SmallVector<unsigned, 64> Undec;
  for (unsigned I = 0; I < K; ++I)
    if (Val[I] == -1)
      Undec.push_back(I);
  if (!Undec.empty()) {
    std::sort(Undec.begin(), Undec.end(), [&](unsigned A, unsigned B) {
      return (std::abs(Cands[A].Rank - Cands[B].Rank) > 1e-9)
                 ? (Cands[A].Rank > Cands[B].Rank)
                 : (A < B);
    });
    for (unsigned Idx : Undec) {
      ++OddFixes;
      if (Cands[Idx].Rank <= 0.0) {
        Val[Idx] = 0;
        continue;
      }
      bool Clash = false;
      for (unsigned J : ByL[Cands[Idx].IL])
        if (Val[J] == 1)
          Clash = true;
      for (unsigned J : ByR[Cands[Idx].IR])
        if (Val[J] == 1)
          Clash = true;
      if (!Clash) {
        for (unsigned J = 0; J < K && !Clash; ++J)
          if (Val[J] == 1 && hasConflictPair(Idx, J))
            Clash = true;
      }
      Val[Idx] = Clash ? 0 : 1;
    }
  }

  if (OutStats) {
    OutStats->TotalCands += K;
    OutStats->StrongPersist += Strong0;
    OutStats->WeakPersist += Weak0;
    OutStats->OddTieFixes += OddFixes;
  }

  //===--------------------------------------------------------------------===//
  // 4. Verify >=3-Cycle Acyclicity & Exact Single-Sided Closure Polish
  //===--------------------------------------------------------------------===//
  SmallVector<PairKey, 64> Selected;
  for (unsigned I = 0; I < K; ++I)
    if (Val[I] == 1)
      Selected.push_back({Cands[I].IL, Cands[I].IR});

  std::sort(Selected.begin(), Selected.end(),
            [&](const PairKey &A, const PairKey &B) {
              return Cands[CandIdx.lookup(A)].Rank >
                     Cands[CandIdx.lookup(B)].Rank;
            });

  SmallVector<int, 32> PartnerL(NL, -1), PartnerR(NR, -1);
  SmallVector<uint32_t, 64> GrayGen(NL + NR, 0), BlackGen(NL + NR, 0);
  uint32_t DfsGen = 0;
  auto createsCycle = [&](unsigned UL, unsigned VR) -> bool {
    if (PartnerL[UL] >= 0 || PartnerR[VR] >= 0)
      return true;
    PartnerL[UL] = static_cast<int>(VR);
    PartnerR[VR] = static_cast<int>(UL);
    if (++DfsGen == 0) {
      std::fill(GrayGen.begin(), GrayGen.end(), 0);
      std::fill(BlackGen.begin(), BlackGen.end(), 0);
      DfsGen = 1;
    }
    auto canonR = [&](unsigned V) -> unsigned {
      return (PartnerR[V] >= 0) ? static_cast<unsigned>(PartnerR[V]) : (NL + V);
    };
    bool Cyc = false;
    SmallVector<std::pair<unsigned, bool>, 64> Stk{{UL, true}};
    while (!Stk.empty() && !Cyc) {
      auto Top = Stk.pop_back_val();
      unsigned C = Top.first;
      if (!Top.second) {
        GrayGen[C] = 0;
        BlackGen[C] = DfsGen;
        continue;
      }
      if (BlackGen[C] == DfsGen)
        continue;
      if (GrayGen[C] == DfsGen) {
        Cyc = true;
        break;
      }
      GrayGen[C] = DfsGen;
      Stk.push_back({C, false});
      auto visit = [&](unsigned Next) -> bool {
        if (GrayGen[Next] == DfsGen)
          return !(Cyc = true);
        if (BlackGen[Next] != DfsGen)
          Stk.push_back({Next, true});
        return true;
      };
      if (C < NL) {
        for (unsigned S : DDGL.Succs[C])
          if (!visit(S))
            break;
        if (!Cyc && PartnerL[C] >= 0)
          for (unsigned S : DDGR.Succs[static_cast<unsigned>(PartnerL[C])])
            if (!visit(canonR(S)))
              break;
      } else {
        for (unsigned S : DDGR.Succs[C - NL])
          if (!visit(canonR(S)))
            break;
      }
    }
    if (Cyc) {
      PartnerL[UL] = -1;
      PartnerR[VR] = -1;
    }
    return Cyc;
  };

  auto isContractedAcyclic = [&]() -> bool {
    if (++DfsGen == 0) {
      std::fill(GrayGen.begin(), GrayGen.end(), 0);
      std::fill(BlackGen.begin(), BlackGen.end(), 0);
      DfsGen = 1;
    }
    auto canonR = [&](unsigned V) -> unsigned {
      return (PartnerR[V] >= 0) ? static_cast<unsigned>(PartnerR[V]) : (NL + V);
    };
    SmallVector<std::pair<unsigned, bool>, 128> Stk;
    for (unsigned Root = 0; Root < NL + NR; ++Root) {
      if (Root >= NL && PartnerR[Root - NL] >= 0)
        continue;
      if (BlackGen[Root] == DfsGen)
        continue;
      Stk.push_back({Root, true});
      while (!Stk.empty()) {
        auto Top = Stk.pop_back_val();
        unsigned C = Top.first;
        if (!Top.second) {
          GrayGen[C] = 0;
          BlackGen[C] = DfsGen;
          continue;
        }
        if (BlackGen[C] == DfsGen)
          continue;
        if (GrayGen[C] == DfsGen)
          return false;
        GrayGen[C] = DfsGen;
        Stk.push_back({C, false});
        auto visit = [&](unsigned Next) -> bool {
          if (GrayGen[Next] == DfsGen)
            return false;
          if (BlackGen[Next] != DfsGen)
            Stk.push_back({Next, true});
          return true;
        };
        if (C < NL) {
          for (unsigned S : DDGL.Succs[C])
            if (!visit(S))
              return false;
          if (PartnerL[C] >= 0)
            for (unsigned S : DDGR.Succs[static_cast<unsigned>(PartnerL[C])])
              if (!visit(canonR(S)))
                return false;
        } else {
          for (unsigned S : DDGR.Succs[C - NL])
            if (!visit(canonR(S)))
              return false;
        }
      }
    }
    return true;
  };

  SmallVector<PairKey, 64> M0;
  SmallVector<PairKey, 64> UniqueSel;
  UniqueSel.reserve(Selected.size());
  for (const auto &P : Selected) {
    if (PartnerL[P.first] < 0 && PartnerR[P.second] < 0) {
      PartnerL[P.first] = static_cast<int>(P.second);
      PartnerR[P.second] = static_cast<int>(P.first);
      UniqueSel.push_back(P);
    }
  }
  if (!UniqueSel.empty() && isContractedAcyclic()) {
    M0 = std::move(UniqueSel);
  } else {
    std::fill(PartnerL.begin(), PartnerL.end(), -1);
    std::fill(PartnerR.begin(), PartnerR.end(), -1);
    for (const auto &P : UniqueSel)
      if (!createsCycle(P.first, P.second))
        M0.push_back(P);
  }

  // Topological recovery of free candidates unlocked by commutative swap or
  // >=3-cycle conflict fallback (strictly non-speculative against M0).
  if (!M0.empty()) {
    DenseSet<ValPair> NeededByM0 = FreeExtSelects;
    auto recordM0Ops = [&](unsigned UL, unsigned VR) {
      Instruction *U = DDGL.Insts[UL], *V = DDGR.Insts[VR];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto penOf = [&](bool Swap) -> double {
        double P = 0.0;
        forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
          if (Ident || NeededByM0.count({OpL, OpR}))
            return;
          if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
            unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
            unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
            if (PartnerL[DL] == static_cast<int>(DR))
              return;
          }
          P += opSelectCost(OpL);
        });
        return P;
      };
      bool BestSwap = Comm2 && (penOf(true) + 1e-9 < penOf(false));
      forEachOpPair(U, V, BestSwap, [&](Value *OpL, Value *OpR, bool Ident) {
        if (!Ident)
          NeededByM0.insert({OpL, OpR});
      });
    };
    for (const auto &P : M0)
      recordM0Ops(P.first, P.second);

    SmallVector<PairKey, 16> Extra;
    DenseSet<ValPair> BaseNeeded = NeededByM0;
    for (unsigned UL = 0; UL < NL; ++UL) {
      if (PartnerL[UL] >= 0 || ByL[UL].empty())
        continue;
      int BestCand = -1;
      double BestGain = 1e-6;
      for (unsigned CIdx : ByL[UL]) {
        unsigned VR = Cands[CIdx].IR;
        if (PartnerR[VR] >= 0)
          continue;
        Instruction *U = DDGL.Insts[UL], *V = DDGR.Insts[VR];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        double BestPen = 1e18;
        for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
          double P = 0.0;
          forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
            if (Ident || NeededByM0.count({OpL, OpR}))
              return;
            if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
              unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
              unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
              if (PartnerL[DL] == static_cast<int>(DR))
                return;
            }
            P += opSelectCost(OpL);
          });
          BestPen = std::min(BestPen, P);
        }
        double DownSav = NeededByM0.count({U, V}) ? opSelectCost(U) : 0.0;
        double Net = Cands[CIdx].BaseGain + DownSav - BestPen;
        if (Net > BestGain + 1e-9 ||
            (std::abs(Net - BestGain) <= 1e-9 && BestCand >= 0 &&
             Cands[CIdx].Rank > Cands[BestCand].Rank)) {
          BestGain = Net;
          BestCand = static_cast<int>(CIdx);
        }
      }
      if (BestCand >= 0) {
        unsigned VR = Cands[BestCand].IR;
        PartnerL[UL] = static_cast<int>(VR);
        PartnerR[VR] = static_cast<int>(UL);
        Extra.push_back({UL, VR});
        recordM0Ops(UL, VR);
      }
    }
    if (!Extra.empty()) {
      if (isContractedAcyclic()) {
        M0.append(Extra.begin(), Extra.end());
      } else {
        for (const auto &EP : Extra) {
          PartnerL[EP.first] = -1;
          PartnerR[EP.second] = -1;
        }
        NeededByM0 = std::move(BaseNeeded);
        for (const auto &EP : Extra)
          if (!createsCycle(EP.first, EP.second)) {
            M0.push_back(EP);
            recordM0Ops(EP.first, EP.second);
          }
      }
    }
  }

  if (!M0.empty()) {
    std::sort(M0.begin(), M0.end());
    const unsigned M = M0.size();
    DenseMap<PairKey, unsigned> MIdx(M * 2);
    for (unsigned I = 0; I < M; ++I)
      MIdx[M0[I]] = I;

    DenseMap<ValPair, unsigned> MFreq;
    for (unsigned I = 0; I < M; ++I) {
      Instruction *U = DDGL.Insts[M0[I].first], *V = DDGR.Insts[M0[I].second];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
        forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
          if (!Ident)
            MFreq[{OpL, OpR}]++;
        });
    }

    QPBODinicFlow Polish;
    for (unsigned I = 0; I < M; ++I)
      Polish.addNode();
    DenseMap<ValPair, ValGroup> PValMap;
    SmallVector<ValPair, 64> PValOrder;
    for (unsigned I = 0; I < M; ++I) {
      double W = baseGainOfPair(M0[I].first, M0[I].second);
      if (W >= 0.0)
        Polish.addEdge(0, 2 + I, toHalfCap(W));
      else
        Polish.addEdge(2 + I, 1, toHalfCap(-W));

      Instruction *U = DDGL.Insts[M0[I].first], *V = DDGR.Insts[M0[I].second];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto sav = [&](bool Swap) -> double {
        double S = 0.0;
        forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
          double SC = opSelectCost(OpL);
          if (Ident || FreeExtSelects.count({OpL, OpR}))
            S += SC;
          else if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB) &&
                   MIdx.count({DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                               DDGR.InstToIdx.lookup(cast<Instruction>(OpR))}))
            S += 0.95 * SC;
          else if (MFreq.lookup({OpL, OpR}) > 1)
            S += 0.50 * SC;
        });
        return S;
      };
      bool Swap = Comm2 && (sav(true) > sav(false) + 1e-9);
      forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
        if (Ident || FreeExtSelects.count({OpL, OpR}))
          return;
        auto It = PValMap.find({OpL, OpR});
        if (It == PValMap.end()) {
          PValOrder.push_back({OpL, OpR});
          PValMap[{OpL, OpR}] = {opSelectCost(OpL), {I}};
        } else {
          It->second.Users.push_back(I);
        }
      });
    }
    for (const ValPair &VP : PValOrder) {
      const auto &VG = PValMap[VP];
      int64_t Cap = toHalfCap(VG.Cost);
      if (Cap <= 0)
        continue;
      int Prod = -1;
      if (isInBlock(VP.first, LeftBB) && isInBlock(VP.second, RightBB)) {
        auto It = MIdx.find({DDGL.InstToIdx.lookup(cast<Instruction>(VP.first)),
                             DDGR.InstToIdx.lookup(cast<Instruction>(VP.second))});
        if (It != MIdx.end())
          Prod = static_cast<int>(It->second);
      }
      if (Prod < 0) {
        int Z = Polish.addNode();
        Polish.addEdge(Z, 1, Cap);
        for (unsigned UIdx : VG.Users)
          Polish.addEdge(2 + UIdx, Z, INF_CAP);
      } else if (VG.Users.size() == 1) {
        if (VG.Users[0] != static_cast<unsigned>(Prod))
          Polish.addEdge(2 + VG.Users[0], 2 + Prod, Cap);
      } else {
        int Relay = Polish.addNode();
        Polish.addEdge(Relay, 2 + Prod, Cap);
        for (unsigned UIdx : VG.Users)
          if (UIdx != static_cast<unsigned>(Prod))
            Polish.addEdge(2 + UIdx, Relay, INF_CAP);
      }
    }
    Polish.maxFlow(0, 1);
    for (unsigned I = 0; I < M; ++I)
      if (Polish.inSourceSide(2 + I))
        Out.Matching.push_back(M0[I]);
  }

  auto evalDiscreteQAP = [&](const SmallVectorImpl<PairKey> &Mat) -> double {
    DenseSet<PairKey> MSet(Mat.begin(), Mat.end());
    DenseSet<ValPair> Cache = FreeExtSelects;
    double Total = 0.0;
    for (const auto &P : Mat) {
      Instruction *U = DDGL.Insts[P.first], *V = DDGR.Insts[P.second];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto selCost = [&](bool Swap, bool Commit) -> double {
        double C = 0.0;
        forEachOpPair(U, V, Swap && Comm2,
                      [&](Value *OpL, Value *OpR, bool Ident) {
                        if (Ident)
                          return;
                        if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB) &&
                            MSet.count(
                                {DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                                 DDGR.InstToIdx.lookup(cast<Instruction>(OpR))}))
                          return;
                        if (Cache.count({OpL, OpR}))
                          return;
                        if (Commit)
                          Cache.insert({OpL, OpR});
                        C += opSelectCost(OpL);
                      });
        return C;
      };
      bool Swap = Comm2 && (selCost(true, false) + 1e-9 < selCost(false, false));
      Total += baseGainOfPair(P.first, P.second) - selCost(Swap, true);
    }
    return Total;
  };

  Out.AcyclicComponents = Out.Matching.size();
  Out.QAPObjective = evalDiscreteQAP(Out.Matching);
  return finishWithOracle();
}

} // namespace darm_qap
} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_QPBOMATCHER_H
