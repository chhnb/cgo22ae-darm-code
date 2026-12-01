//===- IRDataflowMinCutMatcher.h - Unified Entry-to-Exit Dataflow Cut -----===//
//
// Models B2B instruction pairing across a divergent region
//   Entry (Dominator Live-Ins) -> (LeftBB | RightBB) -> Exit (MergeBB PHIs)
// as a Unified Skew-Symmetric s-t Minimum-Cut network G_{2V} with Row-Wise
// Incremental Residual-Flow Branch-and-Cut:
//
//   1. Entry live-in SSA values (OpL == OpR) are implicitly unified at Source S.
//   2. Exit MergeBB PHINodes wire S -> Val(valL, valR), so external PHI selects
//      are automatically free for internal users and in-block PHI producer
//      savings emerge purely from min-cut topology.
//   3. Dual-orientation commutative nodes, shared SSA select materialization
//      Val(a, b), and pre-barrier speculative ancestor cones Spec(d) all use
//      one universal submodular closure gadget:
//        (k - 1)*w*(1 - z) + sum_{r=1..k} w*z*(1 - x_r) - (k - 1)*w
//          = -w * z * (1 - sum_{r=1..k} x_r)   for sum_r x_r <= 1.
//   4. A K_3-free (degree <= 2) Entry-to-Exit cone subgraph provides an
//      integral primal warm-start in one flow, and on blocks up to N <= 128
//      the unpruned SoundIds G_{2V} certifies global optimality via Roof
//      Duality + row-wise incremental residual-flow branching.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_IRDATAFLOWMINCUTMATCHER_H
#define LLVM_TRANSFORMS_CFMELDER_IRDATAFLOWMINCUTMATCHER_H

#include "AcyclicQAPMatcher.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <utility>
#include <vector>

namespace llvm {
namespace darm_qap {

struct DataflowCutConfig {
  double CostSelectUnit = 1.0;
  double CostSpecFactor = 0.25;
  bool EnableIRCost = true;
  bool IsNVPTX = false;
  unsigned CompleteMaxInsts = 128;
  unsigned MaxBranchFlows = 2500;
};

struct DataflowCutStats {
  unsigned TotalPairs = 0;
  unsigned CertifiedOneFlow = 0;
  unsigned CertifiedResidualBnB = 0;
  unsigned LargeConeFlow = 0;
  uint64_t ExtraResidualFlows = 0;
};

/// Flat-CSR 64-bit Skew-Symmetric Dinic Flow Network G_{2V}.
/// Node u's dual literal is (u ^ 1): 0 = Src, 1 = Snk, (2i, 2i+1) = (Pos, Neg).
/// Each addSymEdge appends 4 consecutive directed edges (B..B+3) where
/// reverse is (e ^ 1) and skew-symmetric twin is (e ^ 2).
class SkewSymFlow {
public:
  struct Edge {
    int To, Next;
    int64_t Cap;
  };

private:
  std::vector<int> Head, Level, Ptr;
  std::vector<Edge> Edges;

  void addDirPair(int U, int V, int64_t Cap) {
    int E0 = static_cast<int>(Edges.size());
    Edges.push_back({V, Head[U], Cap});
    Head[U] = E0;
    Edges.push_back({U, Head[V], 0});
    Head[V] = E0 + 1;
  }

  int64_t dfs(int U, int T, int64_t Pushed) {
    if (Pushed == 0 || U == T)
      return Pushed;
    for (int &E = Ptr[U]; E >= 0; E = Edges[E].Next) {
      if (Edges[E].Cap <= 0 || Level[Edges[E].To] != Level[U] + 1)
        continue;
      if (int64_t Tr = dfs(Edges[E].To, T, std::min(Pushed, Edges[E].Cap))) {
        Edges[E].Cap -= Tr;
        Edges[E ^ 1].Cap += Tr;
        return Tr;
      }
    }
    return 0;
  }

public:
  explicit SkewSymFlow(unsigned NumVars = 0) : Head(2 + 2 * NumVars, -1) {}

  int addDualPair() {
    int Pos = static_cast<int>(Head.size());
    Head.push_back(-1);
    Head.push_back(-1);
    return Pos;
  }

  void addSymEdge(int U, int V, int64_t Cap) {
    if (Cap <= 0)
      return;
    addDirPair(U, V, Cap);
    addDirPair(V ^ 1, U ^ 1, Cap);
  }

  /// Universal submodular closure gadget for -HC * z * (1 - sum_{p in Sup} x_p)
  /// given mutually exclusive SupplyPos (sum x_p <= 1) and DemandPos.
  void addProtectedDemand(int64_t &FPos, int64_t HC, int64_t InfCap,
                          ArrayRef<int> DemandPos, ArrayRef<int> SupplyPos) {
    if (HC <= 0 || DemandPos.empty())
      return;
    const unsigned K = SupplyPos.size();
    if (K == 0 && DemandPos.size() == 1) {
      addSymEdge(DemandPos[0], 1, HC);
      return;
    }
    if (K == 1 && DemandPos.size() == 1) {
      if (DemandPos[0] != SupplyPos[0])
        addSymEdge(DemandPos[0], SupplyPos[0], HC);
      return;
    }
    int Z = addDualPair();
    for (int D : DemandPos) {
      bool IsSupply = false;
      for (int P : SupplyPos)
        if (D == P)
          IsSupply = true;
      if (!IsSupply)
        addSymEdge(D, Z, InfCap);
    }
    if (K == 0) {
      addSymEdge(Z, 1, HC);
    } else {
      if (K > 1) {
        int64_t Shift = static_cast<int64_t>(K - 1) * HC;
        addSymEdge(0, Z, Shift);
        FPos += Shift;
      }
      for (int P : SupplyPos)
        addSymEdge(Z, P, HC);
    }
  }

  int64_t maxFlow(int S = 0, int T = 1) {
    int64_t Flow = 0;
    const int N = static_cast<int>(Head.size());
    SmallVector<int, 256> Q;
    while (true) {
      Level.assign(N, -1);
      Level[S] = 0;
      Q.assign({S});
      for (unsigned H = 0; H < Q.size(); ++H) {
        for (int E = Head[Q[H]]; E >= 0; E = Edges[E].Next) {
          int To = Edges[E].To;
          if (Edges[E].Cap > 0 && Level[To] < 0) {
            Level[To] = Level[Q[H]] + 1;
            Q.push_back(To);
          }
        }
      }
      if (Level[T] < 0)
        break;
      Ptr = Head;
      while (int64_t P = dfs(S, T, std::numeric_limits<int64_t>::max() / 4))
        Flow += P;
    }
    return Flow;
  }

  void extractPersistencies(unsigned NumVars,
                            SmallVectorImpl<int8_t> &OutAutarky,
                            SmallVectorImpl<int8_t> *OutStrong = nullptr) const {
    const int N = static_cast<int>(Head.size());
    auto symPos = [&](int E) -> bool {
      return Edges[E].Cap > 0 || Edges[E ^ 2].Cap > 0;
    };

    std::vector<uint8_t> InS(N, 0), InT(N, 0);
    SmallVector<int, 256> Q;
    InS[0] = 1;
    Q.assign({0});
    for (unsigned H = 0; H < Q.size(); ++H)
      for (int E = Head[Q[H]]; E >= 0; E = Edges[E].Next)
        if (symPos(E) && !InS[Edges[E].To]) {
          InS[Edges[E].To] = 1;
          Q.push_back(Edges[E].To);
        }

    InT[1] = 1;
    Q.assign({1});
    for (unsigned H = 0; H < Q.size(); ++H)
      for (int E = Head[Q[H]]; E >= 0; E = Edges[E].Next)
        if (symPos(E ^ 1) && !InT[Edges[E].To]) {
          InT[Edges[E].To] = 1;
          Q.push_back(Edges[E].To);
        }

    std::vector<int> Dfn(N, -1), Low(N, -1), SccId(N, -1);
    std::vector<uint8_t> OnStk(N, 0);
    SmallVector<int, 256> Stk, SccRep;
    std::vector<SmallVector<int, 4>> SccNodes;
    struct Frame {
      int U, EdgeIt;
    };
    SmallVector<Frame, 256> CallStk;
    int Timer = 0, NumScc = 0;

    auto runTarjan = [&](int Root) {
      if (InS[Root] || InT[Root] || Dfn[Root] >= 0)
        return;
      Dfn[Root] = Low[Root] = Timer++;
      Stk.push_back(Root);
      OnStk[Root] = 1;
      CallStk.push_back({Root, Head[Root]});
      while (!CallStk.empty()) {
        Frame &F = CallStk.back();
        int U = F.U;
        if (F.EdgeIt >= 0) {
          int E = F.EdgeIt;
          F.EdgeIt = Edges[E].Next;
          int V = Edges[E].To;
          if (!symPos(E) || InS[V] || InT[V])
            continue;
          if (Dfn[V] < 0) {
            Dfn[V] = Low[V] = Timer++;
            Stk.push_back(V);
            OnStk[V] = 1;
            CallStk.push_back({V, Head[V]});
          } else if (OnStk[V]) {
            Low[U] = std::min(Low[U], Dfn[V]);
          }
        } else {
          if (Low[U] == Dfn[U]) {
            SccRep.push_back(U);
            SccNodes.emplace_back();
            while (true) {
              int W = Stk.pop_back_val();
              OnStk[W] = 0;
              SccId[W] = NumScc;
              SccNodes.back().push_back(W);
              if (W == U)
                break;
            }
            ++NumScc;
          }
          int Done = U;
          CallStk.pop_back();
          if (!CallStk.empty())
            Low[CallStk.back().U] = std::min(Low[CallStk.back().U], Low[Done]);
        }
      }
    };
    for (int R = 3; R < N; R += 2)
      runTarjan(R);
    for (int R = 2; R < N; R += 2)
      runTarjan(R);

    // Outward-closed skew-symmetric autarky: whenever DualC is placed in T (-1),
    // backward-propagate T (-1) to all residual predecessors of DualC (and S (+1)
    // to their duals) so no positive-residual edge ever crosses S -> T!
    std::vector<int8_t> SccSide(NumScc, 0);
    SmallVector<int, 64> SinkQ;
    for (int C = 0; C < NumScc; ++C) {
      if (SccSide[C] != 0)
        continue;
      int DualC = SccId[SccRep[C] ^ 1];
      if (DualC < 0 || DualC == C)
        continue;
      // Check if C can reach any self-dual frustrated SCC (cannot put C in S!)
      bool ReachesSelfDual = false;
      for (int U : SccNodes[C])
        for (int E = Head[U]; E >= 0; E = Edges[E].Next)
          if (symPos(E)) {
            int SC = SccId[Edges[E].To];
            if (SC >= 0 && SC != C && SccSide[SC] != +1)
              ReachesSelfDual = true;
          }
      if (ReachesSelfDual)
        continue;
      SccSide[C] = +1;
      SccSide[DualC] = -1;
      SinkQ.assign({DualC});
      for (unsigned H = 0; H < SinkQ.size(); ++H) {
        int CurT = SinkQ[H];
        for (int W : SccNodes[CurT]) {
          for (int E = Head[W]; E >= 0; E = Edges[E].Next) {
            if (!symPos(E ^ 1))
              continue;
            int Pred = Edges[E].To;
            int PredC = SccId[Pred];
            if (PredC < 0 || SccSide[PredC] != 0)
              continue;
            int DPredC = SccId[SccRep[PredC] ^ 1];
            if (DPredC < 0 || DPredC == PredC)
              continue;
            SccSide[PredC] = -1;
            SccSide[DPredC] = +1;
            SinkQ.push_back(PredC);
          }
        }
      }
    }

    OutAutarky.assign(NumVars, -1);
    if (OutStrong)
      OutStrong->assign(NumVars, -1);
    for (unsigned I = 0; I < NumVars; ++I) {
      int P = 2 + static_cast<int>(2 * I), M = P + 1;
      if ((InS[P] && !InS[M]) || (InT[M] && !InT[P])) {
        OutAutarky[I] = 1;
        if (OutStrong)
          (*OutStrong)[I] = 1;
      } else if ((InS[M] && !InS[P]) || (InT[P] && !InT[M])) {
        OutAutarky[I] = 0;
        if (OutStrong)
          (*OutStrong)[I] = 0;
      } else if (SccId[P] >= 0 && SccSide[SccId[P]] != 0) {
        OutAutarky[I] = (SccSide[SccId[P]] > 0) ? 1 : 0;
      }
    }
  }
};

inline bool isAMDGPUInlineLiteral(const Value *V) {
  if (auto *CI = dyn_cast<ConstantInt>(V))
    return CI->getBitWidth() <= 64 && CI->getSExtValue() >= -16 &&
           CI->getSExtValue() <= 64;
  if (auto *CFP = dyn_cast<ConstantFP>(V)) {
    if (CFP->isZero())
      return true;
    const APFloat &APF = CFP->getValueAPF();
    if (APF.isNaN() || APF.isInfinity())
      return false;
    double D = CFP->getType()->isFloatTy()
                   ? static_cast<double>(APF.convertToFloat())
                   : (CFP->getType()->isDoubleTy() ? APF.convertToDouble()
                                                   : 99.0);
    double A = std::abs(D);
    return A == 0.5 || A == 1.0 || A == 2.0 || A == 4.0;
  }
  return isa<ConstantPointerNull>(V);
}

template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename VGPRSlotsFn,
          typename CanSpecFn>
AcyclicQAPResult solveIRDataflowMinCut(
    const BasicBlock *LeftBB, const BasicBlock *RightBB,
    const BasicBlock *ExitBB, const BlockDDGT &DDGL, const BlockDDGT &DDGR,
    const DataflowCutConfig &Cfg, CanMatchFn &&canMatch, IsCommFn &&isComm2Op,
    InstBenFn &&getInstBen, CoalesceFn &&getCoalesce,
    VGPRSlotsFn &&getVGPRSlots, CanSpecFn &&canSpeculate,
    DataflowCutStats *OutStats = nullptr) {
  AcyclicQAPResult Out;
  const unsigned NL = DDGL.Insts.size(), NR = DDGR.Insts.size();
  if (NL == 0 || NR == 0 || NL + NR > 8192)
    return Out;
  if (OutStats)
    OutStats->TotalPairs++;

  auto isInBlock = [](const Value *V, const BasicBlock *BB) -> bool {
    auto *I = dyn_cast<Instruction>(V);
    return I && I->getParent() == BB;
  };
  auto baseSelectCost = [&](const Value *V) -> double {
    return V->getType()->isIntegerTy(1)
               ? 0.5 * Cfg.CostSelectUnit
               : Cfg.CostSelectUnit * std::max(1, getVGPRSlots(V->getType()));
  };
  auto pairSelectCost = [&](const Value *OpL, const Value *OpR) -> double {
    if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
      return 0.0;
    if (OpL->getType()->isIntegerTy(1))
      return 0.5 * Cfg.CostSelectUnit;
    int Slots = std::max(1, getVGPRSlots(OpL->getType()));
    double Unit = Cfg.CostSelectUnit;
    if (Cfg.EnableIRCost && !Cfg.IsNVPTX && isa<Constant>(OpL) &&
        isa<Constant>(OpR) && !isAMDGPUInlineLiteral(OpL) &&
        !isAMDGPUInlineLiteral(OpR))
      Unit += 0.75 * Cfg.CostSelectUnit;
    return Unit * Slots;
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
  auto isExactSSATwin = [&](const Instruction *U,
                            const Instruction *V) -> bool {
    if (!canSpeculate(U) || !canSpeculate(V) ||
        U->getNumOperands() != V->getNumOperands())
      return false;
    unsigned NOps = U->getNumOperands();
    if (NOps == 0)
      return false;
    auto sameOps = [&](bool Swap) {
      for (unsigned K = 0; K < NOps; ++K)
        if (U->getOperand(K) != V->getOperand(Swap ? (1 - K) : K))
          return false;
      return true;
    };
    return sameOps(false) || (isComm2Op(U) && NOps == 2 && sameOps(true));
  };
  auto forEachOpPair = [](Instruction *U, Instruction *V, bool Swap,
                          auto &&Fn) {
    unsigned NOps = U->getNumOperands();
    SmallVector<ValPair, 4> Seen;
    for (unsigned K = 0; K < NOps; ++K) {
      Value *OpL = U->getOperand(K);
      Value *OpR = V->getOperand(Swap ? (1 - K) : K);
      bool Ident = (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR));
      if (!Ident) {
        if (std::find(Seen.begin(), Seen.end(), ValPair{OpL, OpR}) != Seen.end())
          continue;
        Seen.push_back({OpL, OpR});
      }
      Fn(OpL, OpR, Ident);
    }
  };

  //===--------------------------------------------------------------------===//
  // 1. LLVM IR Entry -> (LeftBB, RightBB) -> Exit Dataflow Analysis
  //===--------------------------------------------------------------------===//
  SmallVector<ValPair, 16> ExitPHIs;
  DenseSet<ValPair> ExitExtSet;
  DenseMap<PairKey, double> ExitInBlockBonus;
  uint64_t PhiBit = 1ULL;
  SmallVector<uint64_t, 64> ExitMaskL(NL, 0), ExitMaskR(NR, 0);

  if (ExitBB) {
    DenseSet<ValPair> SeenPhi;
    for (const PHINode &PN : ExitBB->phis()) {
      int IdxL = PN.getBasicBlockIndex(LeftBB);
      int IdxR = PN.getBasicBlockIndex(RightBB);
      if (IdxL < 0 || IdxR < 0)
        continue;
      const Value *VL = PN.getIncomingValue(IdxL);
      const Value *VR = PN.getIncomingValue(IdxR);
      if (VL == VR || isa<UndefValue>(VL) || isa<UndefValue>(VR))
        continue;
      if (!SeenPhi.insert({VL, VR}).second)
        continue;
      ExitPHIs.push_back({VL, VR});
      bool InL = isInBlock(VL, LeftBB), InR = isInBlock(VR, RightBB);
      if (!InL && !InR)
        ExitExtSet.insert({VL, VR});
      if (InL)
        ExitMaskL[DDGL.InstToIdx.lookup(cast<Instruction>(VL))] |= PhiBit;
      if (InR)
        ExitMaskR[DDGR.InstToIdx.lookup(cast<Instruction>(VR))] |= PhiBit;
      if (InL && InR) {
        auto *IL = const_cast<Instruction *>(cast<Instruction>(VL));
        auto *IR = const_cast<Instruction *>(cast<Instruction>(VR));
        if (canPair(IL, IR)) {
          unsigned UL = DDGL.InstToIdx.lookup(IL);
          unsigned VRIdx = DDGR.InstToIdx.lookup(IR);
          ExitInBlockBonus[{UL, VRIdx}] += baseSelectCost(VL);
        }
      }
      if (PhiBit < (1ULL << 62))
        PhiBit <<= 1;
    }
  }

  unsigned WordsL = 0, WordsR = 0;
  std::vector<uint64_t> BitsL, BitsR;
  const bool HasReachBits = (std::max(NL, NR) <= 1024);
  if (HasReachBits) {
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
    buildReach(DDGL, NL, WordsL, BitsL);
    buildReach(DDGR, NR, WordsR, BitsR);
  }
  auto hasPath = [](const std::vector<uint64_t> &Bits, unsigned Words,
                    unsigned U, unsigned V) -> bool {
    return (Bits[static_cast<size_t>(U) * Words + (V >> 6)] >> (V & 63)) & 1ULL;
  };
  auto pairs2Cycle = [&](unsigned U1, unsigned V1, unsigned U2,
                         unsigned V2) -> bool {
    return (hasPath(BitsL, WordsL, U1, U2) && hasPath(BitsR, WordsR, V2, V1)) ||
           (hasPath(BitsL, WordsL, U2, U1) && hasPath(BitsR, WordsR, V1, V2));
  };

  //===--------------------------------------------------------------------===//
  // 2. Dense-Indexed Compatibility Buckets & Sound Domain Filter OptUB > 0
  //===--------------------------------------------------------------------===//
  using BucketKey = std::pair<unsigned, const Type *>;
  std::map<BucketKey, unsigned> BucketMap;
  struct Bucket {
    SmallVector<unsigned, 32> NodesL, NodesR;
    unsigned Rows = 0, Cols = 0;
    std::vector<int> CellToRawId;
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

  auto intrinsicGain = [&](unsigned IL, unsigned IR) -> double {
    Instruction *U = DDGL.Insts[IL], *V = DDGR.Insts[IR];
    double InstB = std::min(getInstBen(U), getInstBen(V));
    double G = InstB + getCoalesce(U, V) -
               0.02 * std::abs(static_cast<double>(IL) / NL -
                               static_cast<double>(IR) / NR);
    if (Cfg.EnableIRCost && isExactSSATwin(U, V))
      G += Cfg.CostSpecFactor * InstB;
    if (!Cfg.EnableIRCost)
      G += ExitInBlockBonus.lookup({IL, IR});
    return G;
  };

  struct RawCand {
    unsigned IL, IR, BIdx, Row, Col;
    double Gain;
  };
  std::vector<RawCand> RawCands;
  DenseMap<PairKey, int> HugeRawMap;
  for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
    auto &B = Buckets[BIdx];
    B.Rows = B.NodesL.size();
    B.Cols = B.NodesR.size();
    if (!B.Rows || !B.Cols)
      continue;
    size_t Cells = static_cast<size_t>(B.Rows) * B.Cols;
    const bool UseDense = (Cells <= 262144ULL);
    if (UseDense)
      B.CellToRawId.assign(Cells, -1);
    for (unsigned R = 0; R < B.Rows; ++R) {
      unsigned IL = B.NodesL[R];
      for (unsigned C = 0; C < B.Cols; ++C) {
        unsigned IR = B.NodesR[C];
        if (!canPair(DDGL.Insts[IL], DDGR.Insts[IR]))
          continue;
        int Id = static_cast<int>(RawCands.size());
        if (UseDense)
          B.CellToRawId[static_cast<size_t>(R) * B.Cols + C] = Id;
        else
          HugeRawMap[{IL, IR}] = Id;
        RawCands.push_back({IL, IR, BIdx, R, C, intrinsicGain(IL, IR)});
      }
    }
  }
  if (RawCands.empty()) {
    if (OutStats)
      OutStats->CertifiedOneFlow++;
    return Out;
  }

  auto getRawId = [&](unsigned IL, unsigned IR) -> int {
    int BIdx = LocL[IL].first;
    if (BIdx < 0 || LocR[IR].first != BIdx)
      return -1;
    const auto &B = Buckets[BIdx];
    if (!B.CellToRawId.empty())
      return B.CellToRawId[static_cast<size_t>(LocL[IL].second) * B.Cols +
                           LocR[IR].second];
    auto It = HugeRawMap.find({IL, IR});
    return (It != HugeRawMap.end()) ? It->second : -1;
  };

  // Pre-index all block operands in O(NL + NR) to avoid any hash-table or
  // pointer-cast lookups inside quadratic candidate loops.
  struct InstOp {
    Value *V;
    int InIdx;
    unsigned UseCnt;
    double BaseSC;
    bool IsConst, IsInlineConst, IsUndef, IsI1;
  };
  std::vector<SmallVector<InstOp, 4>> OpsL(NL), OpsR(NR);
  SmallVector<double, 64> InstBaseSCL(NL, 0.0);
  SmallVector<uint8_t, 64> IsComm2L(NL, 0);
  {
    auto indexSide = [&](const BlockDDGT &DDG, const BasicBlock *BB, unsigned N,
                         std::vector<SmallVector<InstOp, 4>> &OutOps) {
      SmallVector<unsigned, 64> InCnt(N, 0);
      DenseMap<const Value *, unsigned> ExtCnt;
      for (unsigned I = 0; I < N; ++I) {
        SmallVector<const Value *, 4> Seen;
        for (const Use &U : DDG.Insts[I]->operands()) {
          const Value *Op = U.get();
          if (std::find(Seen.begin(), Seen.end(), Op) != Seen.end())
            continue;
          Seen.push_back(Op);
          if (isInBlock(Op, BB))
            InCnt[DDG.InstToIdx.lookup(cast<Instruction>(Op))]++;
          else
            ExtCnt[Op]++;
        }
      }
      for (unsigned I = 0; I < N; ++I) {
        Instruction *Inst = DDG.Insts[I];
        auto &Vec = OutOps[I];
        Vec.reserve(Inst->getNumOperands());
        for (unsigned K = 0, E = Inst->getNumOperands(); K < E; ++K) {
          Value *Op = Inst->getOperand(K);
          int InIdx = isInBlock(Op, BB)
                          ? static_cast<int>(
                                DDG.InstToIdx.lookup(cast<Instruction>(Op)))
                          : -1;
          unsigned Cnt = (InIdx >= 0) ? InCnt[static_cast<unsigned>(InIdx)]
                                      : ExtCnt.lookup(Op);
          bool IsC = isa<Constant>(Op);
          Vec.push_back({Op, InIdx, Cnt, baseSelectCost(Op), IsC,
                         IsC && isAMDGPUInlineLiteral(Op), isa<UndefValue>(Op),
                         Op->getType()->isIntegerTy(1)});
        }
      }
    };
    indexSide(DDGL, LeftBB, NL, OpsL);
    indexSide(DDGR, RightBB, NR, OpsR);
    for (unsigned IL = 0; IL < NL; ++IL) {
      Instruction *U = DDGL.Insts[IL];
      InstBaseSCL[IL] = baseSelectCost(U);
      IsComm2L[IL] = (isComm2Op(U) && U->getNumOperands() == 2) ? 1 : 0;
    }
  }
  auto fastPairSC = [&](const InstOp &AL, const InstOp &BR) -> double {
    if (AL.V == BR.V || AL.IsUndef || BR.IsUndef)
      return 0.0;
    if (!Cfg.EnableIRCost || Cfg.IsNVPTX || AL.IsI1 || !AL.IsConst ||
        !BR.IsConst || AL.IsInlineConst || BR.IsInlineConst)
      return AL.BaseSC;
    return AL.BaseSC * 1.75;
  };

  const unsigned NumRaw = RawCands.size();
  std::vector<double> PhiBonusVec(NumRaw, 0.0);
  if (Cfg.EnableIRCost) {
    for (const auto &KV : ExitInBlockBonus) {
      int PId = getRawId(KV.first.first, KV.first.second);
      if (PId >= 0)
        PhiBonusVec[static_cast<unsigned>(PId)] = KV.second;
    }
  }

  std::vector<uint8_t> RawHasConsumer(NumRaw, 0);
  for (unsigned Id = 0; Id < NumRaw; ++Id) {
    const auto &RC = RawCands[Id];
    const auto &OL = OpsL[RC.IL], &OR = OpsR[RC.IR];
    const unsigned NOps = OL.size();
    const unsigned MaxO = IsComm2L[RC.IL] ? 2u : 1u;
    for (unsigned O = 0; O < MaxO; ++O)
      for (unsigned K = 0; K < NOps; ++K) {
        const InstOp &AL = OL[K], &BR = OR[O ? (1 - K) : K];
        if (AL.V != BR.V && AL.InIdx >= 0 && BR.InIdx >= 0) {
          int PId = getRawId(static_cast<unsigned>(AL.InIdx),
                             static_cast<unsigned>(BR.InIdx));
          if (PId >= 0)
            RawHasConsumer[static_cast<unsigned>(PId)] = 1;
        }
      }
  }

  const bool HasExitExt = !ExitExtSet.empty();
  SmallVector<unsigned, 128> SoundIds;
  SmallVector<unsigned, 64> SoundDegL(NL, 0), SoundDegR(NR, 0);
  unsigned MaxSoundDeg = 0;
  std::vector<double> OptUB(NumRaw, -1e9);
  for (unsigned Id = 0; Id < NumRaw; ++Id) {
    const auto &RC = RawCands[Id];
    const auto &OL = OpsL[RC.IL], &OR = OpsR[RC.IR];
    const unsigned NOps = OL.size();
    const unsigned MaxO = IsComm2L[RC.IL] ? 2u : 1u;
    double MinUnav = 1e18;
    for (unsigned O = 0; O < MaxO; ++O) {
      double Uv = 0.0;
      SmallVector<ValPair, 4> Seen;
      for (unsigned K = 0; K < NOps; ++K) {
        const InstOp &AL = OL[K], &BR = OR[O ? (1 - K) : K];
        if (AL.V == BR.V || AL.IsUndef || BR.IsUndef)
          continue;
        if (std::find(Seen.begin(), Seen.end(), ValPair{AL.V, BR.V}) !=
            Seen.end())
          continue;
        Seen.push_back({AL.V, BR.V});
        if (HasExitExt && AL.InIdx < 0 && BR.InIdx < 0 &&
            ExitExtSet.count({AL.V, BR.V}))
          continue;
        if (AL.InIdx >= 0 && BR.InIdx >= 0 &&
            getRawId(static_cast<unsigned>(AL.InIdx),
                     static_cast<unsigned>(BR.InIdx)) >= 0)
          continue;
        if (AL.UseCnt < 2 || BR.UseCnt < 2)
          Uv += fastPairSC(AL, BR);
      }
      MinUnav = std::min(MinUnav, Uv);
    }
    bool HasSink = RawHasConsumer[Id] || (PhiBonusVec[Id] > 0.0);
    OptUB[Id] = RC.Gain + (HasSink ? InstBaseSCL[RC.IL] : 0.0) - MinUnav;
    if (OptUB[Id] > 1e-9) {
      SoundIds.push_back(Id);
      MaxSoundDeg =
          std::max({MaxSoundDeg, ++SoundDegL[RC.IL], ++SoundDegR[RC.IR]});
    }
  }
  if (SoundIds.empty()) {
    if (OutStats)
      OutStats->CertifiedOneFlow++;
    return Out;
  }

  //===--------------------------------------------------------------------===//
  // 3. Entry-to-Exit Cone Propagation -> K_3-Free (Degree<=2) Primal Subgraph
  //===--------------------------------------------------------------------===//
  SmallVector<unsigned, 128> PrimalRawIds, ConeCurM, ConeM0;
  if (MaxSoundDeg <= 2 && SoundIds.size() <= 160) {
    PrimalRawIds.assign(SoundIds.begin(), SoundIds.end());
  } else {
    // Forward + backward Entry..Exit product DAG sweep + sparse Min-Cost
    // Bipartite Flow alignment -> K_3-free (degree <= 2) subgraph.
    std::vector<double> FwdVal(NumRaw, -1e9), UpBonus(NumRaw, 0.0),
        MaxDown(NumRaw, 0.0), DownBonus(NumRaw, 0.0), ConeScore(NumRaw, -1e9);

    using ProdRef = std::pair<int, std::pair<double, double>>;
    auto evalOrient = [&](const RawCand &RC, bool Sw, double &OutB,
                          SmallVectorImpl<ProdRef> *Prods) -> double {
      const auto &OL = OpsL[RC.IL], &OR = OpsR[RC.IR];
      const unsigned NOps = OL.size();
      double Pen = 0.0, Bonus = 0.0;
      SmallVector<ValPair, 4> Seen;
      SmallVector<unsigned, 4> ClaimL, ClaimR;
      for (unsigned K = 0; K < NOps; ++K) {
        const InstOp &AL = OL[K], &BR = OR[Sw ? (1 - K) : K];
        double SC = fastPairSC(AL, BR), BaseSC = AL.BaseSC;
        if (AL.V == BR.V || AL.IsUndef || BR.IsUndef) {
          Bonus += AL.IsConst ? 0.15 * BaseSC : 0.45 * BaseSC;
          continue;
        }
        if (std::find(Seen.begin(), Seen.end(), ValPair{AL.V, BR.V}) !=
            Seen.end()) {
          Bonus += 0.20 * BaseSC;
          continue;
        }
        Seen.push_back({AL.V, BR.V});
        if (HasExitExt && AL.InIdx < 0 && BR.InIdx < 0 &&
            ExitExtSet.count({AL.V, BR.V})) {
          Bonus += 0.30 * BaseSC;
          continue;
        }
        if (AL.InIdx >= 0 && BR.InIdx >= 0) {
          unsigned DL = static_cast<unsigned>(AL.InIdx);
          unsigned DR = static_cast<unsigned>(BR.InIdx);
          bool Busy =
              (std::find(ClaimL.begin(), ClaimL.end(), DL) != ClaimL.end()) ||
              (std::find(ClaimR.begin(), ClaimR.end(), DR) != ClaimR.end());
          if (!Busy && DL < RC.IL && DR < RC.IR) {
            int PId = getRawId(DL, DR);
            if (PId >= 0 && OptUB[PId] > 1e-9 && FwdVal[PId] > -1e8) {
              ClaimL.push_back(DL);
              ClaimR.push_back(DR);
              double Up = std::min(SC, std::max(0.0, FwdVal[PId] + SC));
              Pen += (SC - Up);
              Bonus += (0.45 / std::max(1u, NOps)) *
                       (std::max(0.0, FwdVal[PId] + SC) + UpBonus[PId]);
              if (Prods)
                Prods->push_back({PId, {SC, Up}});
              continue;
            }
          }
          Pen += SC;
        } else if (AL.InIdx < 0 && BR.InIdx < 0) {
          unsigned Mult = std::max(1u, std::min(AL.UseCnt, BR.UseCnt));
          Pen += SC / static_cast<double>(Mult);
        } else {
          Pen += SC;
        }
      }
      OutB = Bonus;
      return Pen;
    };

    for (unsigned Id : SoundIds) {
      const auto &RC = RawCands[Id];
      double B0 = 0.0, P0 = evalOrient(RC, false, B0, nullptr);
      if (IsComm2L[RC.IL]) {
        double B1 = 0.0, P1 = evalOrient(RC, true, B1, nullptr);
        if (P1 < P0 - 1e-9 || (std::abs(P1 - P0) <= 1e-9 && B1 > B0)) {
          P0 = P1;
          B0 = B1;
        }
      }
      FwdVal[Id] = RC.Gain + PhiBonusVec[Id] - P0;
      UpBonus[Id] = B0 + ((ExitMaskL[RC.IL] & ExitMaskR[RC.IR]) ? 0.5 : 0.0);
    }

    for (int SIdx = static_cast<int>(SoundIds.size()) - 1; SIdx >= 0; --SIdx) {
      unsigned Id = SoundIds[SIdx];
      const auto &RC = RawCands[Id];
      double Down = std::min(InstBaseSCL[RC.IL], MaxDown[Id]);
      if (FwdVal[Id] + Down > -0.05)
        ConeScore[Id] = FwdVal[Id] + Down + UpBonus[Id] + DownBonus[Id];
      const unsigned MaxO = IsComm2L[RC.IL] ? 2u : 1u;
      for (unsigned O = 0; O < MaxO; ++O) {
        double DB = 0.0;
        SmallVector<ProdRef, 4> Prods;
        double G = (RC.Gain - evalOrient(RC, O == 1, DB, &Prods)) + Down;
        for (const auto &Pr : Prods) {
          MaxDown[Pr.first] =
              std::max(MaxDown[Pr.first], G + (Pr.second.first - Pr.second.second));
          if (G > 0.0)
            DownBonus[Pr.first] =
                std::max(DownBonus[Pr.first], 0.25 * (G + DownBonus[Id]));
        }
      }
    }

    struct Arc {
      unsigned Row, Col, RawId;
      double W;
    };
    auto solveBucketFlow = [](unsigned Rows, unsigned Cols, ArrayRef<Arc> InArcs,
                              SmallVectorImpl<unsigned> &Chosen) {
      if (!Rows || !Cols || InArcs.empty())
        return;
      std::vector<Arc> Pruned;
      if (InArcs.size() > 24ULL * std::max(Rows, Cols)) {
        constexpr unsigned KTop = 14;
        std::vector<SmallVector<unsigned, 32>> ByR(Rows), ByC(Cols);
        for (unsigned I = 0; I < InArcs.size(); ++I)
          if (InArcs[I].W > 0.0) {
            ByR[InArcs[I].Row].push_back(I);
            ByC[InArcs[I].Col].push_back(I);
          }
        std::vector<uint8_t> Keep(InArcs.size(), 0);
        auto markTop = [&](SmallVectorImpl<unsigned> &Lst) {
          if (Lst.size() > KTop) {
            std::nth_element(Lst.begin(), Lst.begin() + KTop, Lst.end(),
                             [&](unsigned A, unsigned B) {
                               return InArcs[A].W > InArcs[B].W;
                             });
            Lst.resize(KTop);
          }
          for (unsigned Idx : Lst)
            Keep[Idx] = 1;
        };
        for (auto &L : ByR)
          markTop(L);
        for (auto &L : ByC)
          markTop(L);
        Pruned.reserve(KTop * (Rows + Cols));
        for (unsigned I = 0; I < InArcs.size(); ++I)
          if (Keep[I])
            Pruned.push_back(InArcs[I]);
        InArcs = Pruned;
      }
      const bool Flip = (Rows > Cols);
      const unsigned NL0 = Flip ? Cols : Rows, NR0 = Flip ? Rows : Cols;
      double MaxW = 0.0;
      for (const auto &A : InArcs)
        MaxW = std::max(MaxW, A.W);
      if (MaxW <= 0.0)
        return;
      const int64_t Shift =
          static_cast<int64_t>(std::llround((MaxW + 1.0) * 10000.0));
      struct MCEdge {
        int To, Rev, Cap;
        int64_t Cost;
        int RawId;
      };
      const int Snk = static_cast<int>(1 + NL0 + NR0), VTot = Snk + 1;
      std::vector<SmallVector<MCEdge, 8>> G(VTot);
      auto addMC = [&](int U, int V, int Cap, int64_t Cost, int RId) {
        G[U].push_back({V, static_cast<int>(G[V].size()), Cap, Cost, RId});
        G[V].push_back({U, static_cast<int>(G[U].size()) - 1, 0, -Cost, -1});
      };
      for (unsigned I = 0; I < NL0; ++I)
        addMC(0, 1 + static_cast<int>(I), 1, 0, -1);
      for (unsigned J = 0; J < NR0; ++J)
        addMC(1 + static_cast<int>(NL0 + J), Snk, 1, 0, -1);
      for (const auto &A : InArcs) {
        if (A.W <= 0.0)
          continue;
        unsigned R = Flip ? A.Col : A.Row, C = Flip ? A.Row : A.Col;
        int64_t Cost = std::max<int64_t>(
            0, Shift - static_cast<int64_t>(std::llround(A.W * 10000.0)));
        addMC(1 + static_cast<int>(R), 1 + static_cast<int>(NL0 + C), 1, Cost,
              static_cast<int>(A.RawId));
      }
      const int64_t INF64 = std::numeric_limits<int64_t>::max() / 4;
      std::vector<int64_t> Pot(VTot, 0), Dist(VTot, INF64);
      std::vector<int> PrevU(VTot, -1), PrevE(VTot, -1);
      SmallVector<int, 64> Touched, Settled;
      using QItem = std::pair<int64_t, int>;
      std::priority_queue<QItem, std::vector<QItem>, std::greater<QItem>> PQ;
      while (true) {
        Touched.clear();
        Settled.clear();
        PQ = decltype(PQ)();
        Dist[0] = 0;
        Touched.push_back(0);
        PQ.push({0, 0});
        while (!PQ.empty()) {
          auto Top = PQ.top();
          PQ.pop();
          int U = Top.second;
          if (Top.first != Dist[U])
            continue;
          if (U == Snk)
            break;
          Settled.push_back(U);
          for (int EI = 0; EI < static_cast<int>(G[U].size()); ++EI) {
            const MCEdge &E = G[U][EI];
            if (E.Cap <= 0)
              continue;
            int64_t ND = Top.first + E.Cost + Pot[U] - Pot[E.To];
            if (ND < Dist[E.To]) {
              if (Dist[E.To] >= INF64)
                Touched.push_back(E.To);
              Dist[E.To] = ND;
              PrevU[E.To] = U;
              PrevE[E.To] = EI;
              PQ.push({ND, E.To});
            }
          }
        }
        if (Dist[Snk] >= INF64 || Dist[Snk] + Pot[Snk] - Pot[0] >= Shift) {
          for (int U : Touched)
            Dist[U] = INF64;
          break;
        }
        int64_t DStar = Dist[Snk];
        for (int U : Settled)
          Pot[U] += Dist[U] - DStar;
        for (int V = Snk; V != 0; V = PrevU[V]) {
          int U = PrevU[V], EI = PrevE[V];
          G[U][EI].Cap -= 1;
          G[V][G[U][EI].Rev].Cap += 1;
        }
        for (int U : Touched)
          Dist[U] = INF64;
      }
      for (unsigned I = 0; I < NL0; ++I)
        for (const MCEdge &E : G[1 + I])
          if (E.RawId >= 0 && E.Cap == 0)
            Chosen.push_back(static_cast<unsigned>(E.RawId));
    };

    SmallVector<SmallVector<unsigned, 32>, 16> BucketSound(Buckets.size());
    for (unsigned Id : SoundIds)
      BucketSound[RawCands[Id].BIdx].push_back(Id);

    SmallVector<unsigned, 128> M0Ids, CurM;
    for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
      SmallVector<Arc, 64> Arcs;
      for (unsigned Id : BucketSound[BIdx])
        if (ConeScore[Id] > 1e-4)
          Arcs.push_back({RawCands[Id].Row, RawCands[Id].Col, Id, ConeScore[Id]});
      solveBucketFlow(Buckets[BIdx].Rows, Buckets[BIdx].Cols, Arcs, M0Ids);
    }

    // On massive blocks (N > 256), sparsify BucketSound to top-24 ConeScore per
    // row/col (+ M0Ids) so multi-pass alignment stays linear in block size.
    SmallVector<unsigned, 256> ActiveSound;
    if (std::max(NL, NR) > 256 && SoundIds.size() > 24000) {
      std::vector<uint8_t> KeepId(NumRaw, 0);
      for (unsigned Id : M0Ids)
        KeepId[Id] = 1;
      for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
        auto &BS = BucketSound[BIdx];
        const unsigned R = Buckets[BIdx].Rows, C = Buckets[BIdx].Cols;
        if (BS.size() > 32ULL * std::max(R, C)) {
          constexpr unsigned KKeep = 24;
          std::vector<SmallVector<unsigned, 32>> ByR(R), ByC(C);
          for (unsigned Id : BS) {
            ByR[RawCands[Id].Row].push_back(Id);
            ByC[RawCands[Id].Col].push_back(Id);
          }
          auto markIds = [&](SmallVectorImpl<unsigned> &Lst) {
            if (Lst.size() > KKeep) {
              std::nth_element(Lst.begin(), Lst.begin() + KKeep, Lst.end(),
                               [&](unsigned A, unsigned B) {
                                 return ConeScore[A] > ConeScore[B];
                               });
              Lst.resize(KKeep);
            }
            for (unsigned Id : Lst)
              KeepId[Id] = 1;
          };
          for (auto &L : ByR)
            markIds(L);
          for (auto &L : ByC)
            markIds(L);
          SmallVector<unsigned, 64> Filtered;
          for (unsigned Id : BS)
            if (KeepId[Id])
              Filtered.push_back(Id);
          BS = std::move(Filtered);
        }
        for (unsigned Id : BS)
          ActiveSound.push_back(Id);
      }
    } else {
      ActiveSound.assign(SoundIds.begin(), SoundIds.end());
    }

    const bool Asymmetric =
        (std::min(NL, NR) <= 128) && (std::max(NL, NR) > 2 * std::min(NL, NR));
    const unsigned Passes =
        Asymmetric ? 5u : ((std::max(NL, NR) <= 256) ? 4u : 2u);

    std::vector<double> XVec(NumRaw, 0.0), DownPullVec(NumRaw, 0.0);
    std::vector<uint8_t> InActiveX(NumRaw, 0), InDirtyDP(NumRaw, 0);
    SmallVector<unsigned, 256> ActiveX, DirtyDP;
    for (unsigned Id : M0Ids) {
      XVec[Id] = 1.0;
      InActiveX[Id] = 1;
      ActiveX.push_back(Id);
    }

    std::vector<double> FlowRef(NumRaw, -1e9);
    for (unsigned T = 0; T < Passes; ++T) {
      for (unsigned Id : DirtyDP) {
        DownPullVec[Id] = 0.0;
        InDirtyDP[Id] = 0;
      }
      DirtyDP.clear();
      DenseMap<ValPair, double> ExtLoad;
      for (unsigned Id : ActiveX) {
        double XV = XVec[Id];
        if (XV <= 1e-4)
          continue;
        const auto &RC = RawCands[Id];
        const auto &OL = OpsL[RC.IL], &OR = OpsR[RC.IR];
        const unsigned NOps = OL.size();
        const unsigned MaxO = IsComm2L[RC.IL] ? 2u : 1u;
        for (unsigned O = 0; O < MaxO; ++O) {
          SmallVector<ValPair, 4> Seen;
          for (unsigned K = 0; K < NOps; ++K) {
            const InstOp &AL = OL[K], &BR = OR[O ? (1 - K) : K];
            if (AL.V == BR.V || AL.IsUndef || BR.IsUndef)
              continue;
            if (std::find(Seen.begin(), Seen.end(), ValPair{AL.V, BR.V}) !=
                Seen.end())
              continue;
            Seen.push_back({AL.V, BR.V});
            if (AL.InIdx >= 0 && BR.InIdx >= 0) {
              int PId = getRawId(static_cast<unsigned>(AL.InIdx),
                                 static_cast<unsigned>(BR.InIdx));
              if (PId >= 0) {
                unsigned UPId = static_cast<unsigned>(PId);
                if (!InDirtyDP[UPId]) {
                  InDirtyDP[UPId] = 1;
                  DirtyDP.push_back(UPId);
                }
                DownPullVec[UPId] += AL.BaseSC * XV;
              }
            } else if (AL.InIdx < 0 && BR.InIdx < 0 && AL.UseCnt >= 2 &&
                       BR.UseCnt >= 2) {
              ExtLoad[{AL.V, BR.V}] += XV;
            }
          }
        }
      }
      const bool HasExtLoad = !ExtLoad.empty();
      for (unsigned Id : ActiveSound) {
        const auto &RC = RawCands[Id];
        const auto &OL = OpsL[RC.IL], &OR = OpsR[RC.IR];
        const unsigned NOps = OL.size();
        const unsigned MaxO = IsComm2L[RC.IL] ? 2u : 1u;
        double BestP = 1e18;
        for (unsigned O = 0; O < MaxO; ++O) {
          double P = 0.0;
          SmallVector<ValPair, 4> Seen;
          for (unsigned K = 0; K < NOps; ++K) {
            const InstOp &AL = OL[K], &BR = OR[O ? (1 - K) : K];
            if (AL.V == BR.V || AL.IsUndef || BR.IsUndef)
              continue;
            if (std::find(Seen.begin(), Seen.end(), ValPair{AL.V, BR.V}) !=
                Seen.end())
              continue;
            Seen.push_back({AL.V, BR.V});
            if (HasExitExt && AL.InIdx < 0 && BR.InIdx < 0 &&
                ExitExtSet.count({AL.V, BR.V}))
              continue;
            double SC = fastPairSC(AL, BR);
            if (AL.InIdx >= 0 && BR.InIdx >= 0) {
              int PId = getRawId(static_cast<unsigned>(AL.InIdx),
                                 static_cast<unsigned>(BR.InIdx));
              double XP =
                  (PId >= 0) ? std::min(1.0, XVec[static_cast<unsigned>(PId)])
                             : 0.0;
              P += SC * (1.0 - XP);
            } else if (AL.InIdx < 0 && BR.InIdx < 0 && HasExtLoad &&
                       AL.UseCnt >= 2 && BR.UseCnt >= 2) {
              P += SC / std::max(1.0, ExtLoad.lookup({AL.V, BR.V}));
            } else {
              P += SC;
            }
          }
          BestP = std::min(BestP, P);
        }
        double DP = DownPullVec[Id];
        if (!Asymmetric || T + 1 == Passes)
          DP = std::min(InstBaseSCL[RC.IL], DP);
        FlowRef[Id] = RC.Gain + PhiBonusVec[Id] + DP - BestP;
      }

      double RW = Asymmetric ? 0.0 : ((T + 1 < Passes) ? 0.25 : 0.10);
      CurM.clear();
      for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
        SmallVector<Arc, 64> Arcs;
        for (unsigned Id : BucketSound[BIdx]) {
          double W = FlowRef[Id] + RW * std::max(0.0, ConeScore[Id]);
          if (W > 1e-4)
            Arcs.push_back({RawCands[Id].Row, RawCands[Id].Col, Id, W});
        }
        solveBucketFlow(Buckets[BIdx].Rows, Buckets[BIdx].Cols, Arcs, CurM);
      }
      if (T + 1 < Passes) {
        double Alpha = (T == 0) ? 1.0 : (2.0 / static_cast<double>(T + 2));
        if (Alpha >= 0.999) {
          for (unsigned Id : ActiveX) {
            XVec[Id] = 0.0;
            InActiveX[Id] = 0;
          }
          ActiveX.clear();
        } else {
          for (unsigned Id : ActiveX)
            XVec[Id] *= (1.0 - Alpha);
        }
        for (unsigned Id : CurM) {
          if (!InActiveX[Id]) {
            InActiveX[Id] = 1;
            ActiveX.push_back(Id);
          }
          XVec[Id] += Alpha;
        }
      }
    }

    ConeCurM = CurM;
    ConeM0 = M0Ids;

    std::vector<uint8_t> InM1(NumRaw, 0);
    for (unsigned Id : CurM)
      InM1[Id] = 1;
    SmallVector<unsigned, 128> AltM;
    if (std::min(NL, NR) <= 256) {
      for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
        SmallVector<Arc, 64> Arcs;
        for (unsigned Id : BucketSound[BIdx]) {
          if (InM1[Id])
            continue;
          double W = 0.5 * std::max(0.0, FlowRef[Id]) +
                     0.5 * std::max(0.0, ConeScore[Id]);
          if (W > 1e-4)
            Arcs.push_back({RawCands[Id].Row, RawCands[Id].Col, Id, W});
        }
        solveBucketFlow(Buckets[BIdx].Rows, Buckets[BIdx].Cols, Arcs, AltM);
      }
    }

    DenseSet<unsigned> Added;
    SmallVector<unsigned, 64> DegL(NL, 0), DegR(NR, 0);
    auto pushRaw = [&](unsigned Id, bool CapDeg2) {
      const auto &RC = RawCands[Id];
      if (Added.count(Id) || (CapDeg2 && (DegL[RC.IL] >= 2 || DegR[RC.IR] >= 2)))
        return;
      Added.insert(Id);
      PrimalRawIds.push_back(Id);
      DegL[RC.IL]++;
      DegR[RC.IR]++;
    };
    for (unsigned Id : CurM)
      pushRaw(Id, false);
    for (unsigned Id : AltM)
      pushRaw(Id, false);
    if (!Asymmetric)
      for (unsigned Id : M0Ids)
        pushRaw(Id, true);
    for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx)
      if (Buckets[BIdx].Rows <= 2 && Buckets[BIdx].Cols <= 2)
        for (unsigned Id : BucketSound[BIdx])
          pushRaw(Id, true);
    for (unsigned I = 0; I < PrimalRawIds.size(); ++I) {
      const auto &RC = RawCands[PrimalRawIds[I]];
      const auto &OL = OpsL[RC.IL], &OR = OpsR[RC.IR];
      const unsigned NOps = OL.size();
      const unsigned MaxO = IsComm2L[RC.IL] ? 2u : 1u;
      for (unsigned O = 0; O < MaxO; ++O)
        for (unsigned K = 0; K < NOps; ++K) {
          const InstOp &AL = OL[K], &BR = OR[O ? (1 - K) : K];
          if (AL.V != BR.V && AL.InIdx >= 0 && BR.InIdx >= 0) {
            int PId = getRawId(static_cast<unsigned>(AL.InIdx),
                               static_cast<unsigned>(BR.InIdx));
            if (PId >= 0 && OptUB[PId] > 1e-9)
              pushRaw(static_cast<unsigned>(PId), true);
          }
        }
    }
  }

  //===--------------------------------------------------------------------===//
  // 4. Unified Entry -> Block -> Exit Skew-Symmetric Network Builder & Evaluator
  //===--------------------------------------------------------------------===//
  constexpr double HSCALE = 1000000.0;
  constexpr int64_t INF_CAP = 1000000000000LL;
  auto toCeilHC = [](double W) -> int64_t {
    return static_cast<int64_t>(std::ceil(W * HSCALE));
  };
  auto toFloorHC = [](double W) -> int64_t {
    return static_cast<int64_t>(std::floor(W * HSCALE));
  };
  auto posM = [](unsigned I) -> int { return 2 + static_cast<int>(2 * I); };
  auto negM = [](unsigned I) -> int { return 3 + static_cast<int>(2 * I); };

  // 3-color DFS on contracted DDG (returns concrete cycle of pairs if cyclic)
  SmallVector<int, 64> PartnerL(NL, -1), PartnerR(NR, -1);
  auto findContractedCycle =
      [&](ArrayRef<PairKey> Cand, SmallVectorImpl<PairKey> *OutCycle) -> bool {
    std::fill(PartnerL.begin(), PartnerL.end(), -1);
    std::fill(PartnerR.begin(), PartnerR.end(), -1);
    for (const auto &P : Cand) {
      PartnerL[P.first] = static_cast<int>(P.second);
      PartnerR[P.second] = static_cast<int>(P.first);
    }
    auto canonR = [&](unsigned V) -> unsigned {
      return (PartnerR[V] >= 0) ? static_cast<unsigned>(PartnerR[V]) : (NL + V);
    };
    SmallVector<uint8_t, 128> Color(NL + NR, 0);
    SmallVector<int, 128> Parent(NL + NR, -1);
    int CycStart = -1, CycEnd = -1;

    std::function<bool(unsigned)> dfsCyc = [&](unsigned C) -> bool {
      Color[C] = 1;
      auto stepTo = [&](unsigned Next) -> bool {
        if (Color[Next] == 1) {
          CycStart = static_cast<int>(Next);
          CycEnd = static_cast<int>(C);
          return true;
        }
        if (Color[Next] == 0) {
          Parent[Next] = static_cast<int>(C);
          if (dfsCyc(Next))
            return true;
        }
        return false;
      };
      if (C < NL) {
        for (unsigned S : DDGL.Succs[C])
          if (stepTo(S))
            return true;
        if (PartnerL[C] >= 0)
          for (unsigned S : DDGR.Succs[static_cast<unsigned>(PartnerL[C])])
            if (stepTo(canonR(S)))
              return true;
      } else {
        for (unsigned S : DDGR.Succs[C - NL])
          if (stepTo(canonR(S)))
            return true;
      }
      Color[C] = 2;
      return false;
    };

    bool HasCyc = false;
    for (const auto &P : Cand)
      if (Color[P.first] == 0 && dfsCyc(P.first)) {
        HasCyc = true;
        break;
      }
    if (HasCyc && OutCycle) {
      OutCycle->clear();
      DenseSet<PairKey> Seen;
      for (int Cur = CycEnd; Cur >= 0; Cur = Parent[Cur]) {
        if (Cur < static_cast<int>(NL) && PartnerL[Cur] >= 0) {
          PairKey PK{static_cast<unsigned>(Cur),
                     static_cast<unsigned>(PartnerL[Cur])};
          if (Seen.insert(PK).second)
            OutCycle->push_back(PK);
        }
        if (Cur == CycStart)
          break;
      }
    }
    return HasCyc;
  };

  auto evalGraphObjective =
      [&](ArrayRef<PairKey> Mat,
          const DenseMap<PairKey, bool> *HintSwap = nullptr) -> double {
    DenseSet<PairKey> MSet(Mat.begin(), Mat.end());
    auto evalMode = [&](bool UseHint) -> double {
      DenseSet<ValPair> Paid;
      double Total = 0.0;
      if (Cfg.EnableIRCost) {
        for (const ValPair &PhiVP : ExitPHIs) {
          double SC = pairSelectCost(PhiVP.first, PhiVP.second);
          Total += SC;
          if (isInBlock(PhiVP.first, LeftBB) &&
              isInBlock(PhiVP.second, RightBB) &&
              MSet.count(
                  {DDGL.InstToIdx.lookup(cast<Instruction>(PhiVP.first)),
                   DDGR.InstToIdx.lookup(cast<Instruction>(PhiVP.second))}))
            continue;
          if (Paid.insert(PhiVP).second)
            Total -= SC;
        }
      } else {
        Paid.insert(ExitExtSet.begin(), ExitExtSet.end());
      }

      for (unsigned Pass = 0; Pass < (UseHint ? 1u : 2u); ++Pass) {
        for (const auto &P : Mat) {
          Instruction *U = DDGL.Insts[P.first], *V = DDGR.Insts[P.second];
          bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
          if (!UseHint && ((Pass == 0 && Comm2) || (Pass == 1 && !Comm2)))
            continue;
          auto selC = [&](bool Sw, bool Commit) {
            double C = 0.0;
            forEachOpPair(U, V, Sw && Comm2,
                          [&](Value *OpL, Value *OpR, bool Ident) {
                            if (Ident)
                              return;
                            if (isInBlock(OpL, LeftBB) &&
                                isInBlock(OpR, RightBB) &&
                                MSet.count({DDGL.InstToIdx.lookup(
                                                cast<Instruction>(OpL)),
                                            DDGR.InstToIdx.lookup(
                                                cast<Instruction>(OpR))}))
                              return;
                            if (Paid.count({OpL, OpR}))
                              return;
                            if (Commit)
                              Paid.insert({OpL, OpR});
                            C += Cfg.EnableIRCost ? pairSelectCost(OpL, OpR)
                                                  : baseSelectCost(OpL);
                          });
            return C;
          };
          bool Sw = false;
          if (Comm2) {
            if (UseHint && HintSwap && HintSwap->count(P))
              Sw = HintSwap->lookup(P);
            else
              Sw = (selC(true, false) + 1e-9 < selC(false, false));
          }
          Total += intrinsicGain(P.first, P.second) - selC(Sw, true);
        }
      }
      return Total;
    };
    double Best = evalMode(false);
    if (HintSwap && !HintSwap->empty())
      Best = std::max(Best, evalMode(true));
    return Best;
  };

  struct MatchNode {
    unsigned IL, IR;
    bool Swap;
    double Gain;
  };
  struct BuiltCutNet {
    SmallVector<MatchNode, 128> Nodes;
    DenseMap<PairKey, SmallVector<unsigned, 2>> PairNodes;
    SmallVector<SmallVector<unsigned, 6>, 64> ByL, ByR;
    SkewSymFlow Flow;
    int64_t FPos = 0;
  };

  // Single unified Entry -> Block -> Exit G_{2V} builder!
  auto buildCutNetwork = [&](ArrayRef<unsigned> CandIds,
                             bool DualComm) -> BuiltCutNet {
    BuiltCutNet Net;
    Net.ByL.resize(NL);
    Net.ByR.resize(NR);
    DenseMap<ValPair, unsigned> CandOpFreq;
    if (!DualComm) {
      for (unsigned Id : CandIds) {
        const auto &RC = RawCands[Id];
        Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
          forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
            if (!Ident)
              CandOpFreq[{OpL, OpR}]++;
          });
      }
    }
    DenseSet<PairKey> CandSet;
    for (unsigned Id : CandIds)
      CandSet.insert({RawCands[Id].IL, RawCands[Id].IR});

    for (unsigned Id : CandIds) {
      const auto &RC = RawCands[Id];
      Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto pushNode = [&](bool Sw) {
        unsigned MIdx = Net.Nodes.size();
        Net.Nodes.push_back({RC.IL, RC.IR, Sw, RC.Gain});
        Net.PairNodes[{RC.IL, RC.IR}].push_back(MIdx);
        Net.ByL[RC.IL].push_back(MIdx);
        Net.ByR[RC.IR].push_back(MIdx);
      };
      auto rawSel = [&](bool Sw) {
        double C = 0.0;
        forEachOpPair(U, V, Sw, [&](Value *OpL, Value *OpR, bool Ident) {
          if (!Ident && !ExitExtSet.count({OpL, OpR}))
            C += Cfg.EnableIRCost ? pairSelectCost(OpL, OpR)
                                  : baseSelectCost(OpL);
        });
        return C;
      };
      if (!Comm2 || U->getOperand(0) == U->getOperand(1) ||
          V->getOperand(0) == V->getOperand(1) || rawSel(false) <= 1e-9) {
        pushNode(false);
      } else if (rawSel(true) <= 1e-9) {
        pushNode(true);
      } else if (DualComm) {
        pushNode(false);
        pushNode(true);
      } else {
        auto orientSav = [&](bool Sw) {
          double S = 0.0;
          forEachOpPair(U, V, Sw, [&](Value *OpL, Value *OpR, bool Ident) {
            double SC = Cfg.EnableIRCost ? pairSelectCost(OpL, OpR)
                                         : baseSelectCost(OpL);
            if (Ident || ExitExtSet.count({OpL, OpR}))
              S += SC;
            else if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB) &&
                     CandSet.count(
                         {DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                          DDGR.InstToIdx.lookup(cast<Instruction>(OpR))}))
              S += 0.90 * SC;
            else if (CandOpFreq.lookup({OpL, OpR}) > 1)
              S += 0.45 * SC;
          });
          return S;
        };
        pushNode(orientSav(true) > orientSav(false) + 1e-9);
      }
    }

    const unsigned FK = Net.Nodes.size();
    Net.Flow = SkewSymFlow(FK);
    DenseSet<PairKey> Conf;
    auto addC = [&](unsigned A, unsigned B) {
      if (A == B)
        return;
      if (A > B)
        std::swap(A, B);
      if (Conf.insert({A, B}).second)
        Net.Flow.addSymEdge(posM(A), negM(B), INF_CAP);
    };
    for (unsigned IL = 0; IL < NL; ++IL)
      for (unsigned A = 0; A < Net.ByL[IL].size(); ++A)
        for (unsigned B = A + 1; B < Net.ByL[IL].size(); ++B)
          addC(Net.ByL[IL][A], Net.ByL[IL][B]);
    for (unsigned IR = 0; IR < NR; ++IR)
      for (unsigned A = 0; A < Net.ByR[IR].size(); ++A)
        for (unsigned B = A + 1; B < Net.ByR[IR].size(); ++B)
          addC(Net.ByR[IR][A], Net.ByR[IR][B]);
    if (HasReachBits && FK <= 1200) {
      for (unsigned I = 0; I < FK; ++I)
        for (unsigned J = I + 1; J < FK; ++J)
          if (Net.Nodes[I].IL != Net.Nodes[J].IL &&
              Net.Nodes[I].IR != Net.Nodes[J].IR &&
              pairs2Cycle(Net.Nodes[I].IL, Net.Nodes[I].IR, Net.Nodes[J].IL,
                          Net.Nodes[J].IR))
            addC(I, J);
    }

    struct ValDemand {
      double Cost = 0.0;
      SmallVector<int, 6> Users;
    };
    DenseMap<ValPair, ValDemand> ValMap;
    SmallVector<ValPair, 128> ValOrder;
    auto recDem = [&](const Value *OpL, const Value *OpR, int UPos,
                      double Cost) {
      auto It = ValMap.find({OpL, OpR});
      if (It == ValMap.end()) {
        ValOrder.push_back({OpL, OpR});
        ValMap[{OpL, OpR}] = {Cost, {UPos}};
      } else if (std::find(It->second.Users.begin(), It->second.Users.end(),
                           UPos) == It->second.Users.end()) {
        It->second.Users.push_back(UPos);
      }
    };

    if (Cfg.EnableIRCost) {
      for (const ValPair &PhiVP : ExitPHIs) {
        double SC = pairSelectCost(PhiVP.first, PhiVP.second);
        int64_t HC = toFloorHC(SC);
        if (HC > 0) {
          Net.FPos += HC;
          recDem(PhiVP.first, PhiVP.second, /*Src=*/0, SC);
        }
      }
    } else {
      for (const ValPair &PhiVP : ExitPHIs) {
        if (!isInBlock(PhiVP.first, LeftBB) &&
            !isInBlock(PhiVP.second, RightBB)) {
          double SC = baseSelectCost(PhiVP.first);
          int64_t HC = toFloorHC(SC);
          if (HC > 0) {
            Net.FPos += HC;
            recDem(PhiVP.first, PhiVP.second, /*Src=*/0, SC);
          }
        }
      }
    }

    for (unsigned I = 0; I < FK; ++I) {
      if (Net.Nodes[I].Gain >= 0.0) {
        int64_t HC = toCeilHC(Net.Nodes[I].Gain);
        Net.Flow.addSymEdge(0, posM(I), HC);
        Net.FPos += HC;
      } else {
        Net.Flow.addSymEdge(posM(I), 1, toFloorHC(-Net.Nodes[I].Gain));
      }
      Instruction *U = DDGL.Insts[Net.Nodes[I].IL];
      Instruction *V = DDGR.Insts[Net.Nodes[I].IR];
      forEachOpPair(U, V, Net.Nodes[I].Swap,
                    [&](Value *OpL, Value *OpR, bool Ident) {
                      if (Ident)
                        return;
                      double SC = Cfg.EnableIRCost ? pairSelectCost(OpL, OpR)
                                                   : baseSelectCost(OpL);
                      recDem(OpL, OpR, posM(I), SC);
                    });
    }

    for (const ValPair &VP : ValOrder) {
      const auto &VD = ValMap[VP];
      int64_t HC = toFloorHC(VD.Cost);
      if (HC <= 0)
        continue;
      SmallVector<int, 2> SupPos;
      if (isInBlock(VP.first, LeftBB) && isInBlock(VP.second, RightBB)) {
        auto It = Net.PairNodes.find(
            {DDGL.InstToIdx.lookup(cast<Instruction>(VP.first)),
             DDGR.InstToIdx.lookup(cast<Instruction>(VP.second))});
        if (It != Net.PairNodes.end())
          for (unsigned MIdx : It->second)
            SupPos.push_back(posM(MIdx));
      }
      Net.Flow.addProtectedDemand(Net.FPos, HC, INF_CAP, VD.Users, SupPos);
    }
    return Net;
  };

  auto extractPrimalFromNet = [&](const BuiltCutNet &Net,
                                  const SmallVectorImpl<int8_t> &Autarky,
                                  SmallVectorImpl<PairKey> &OutM,
                                  DenseMap<PairKey, bool> *OutSw = nullptr) {
    const unsigned FK = Net.Nodes.size();
    SmallVector<unsigned, 64> Order;
    for (unsigned I = 0; I < FK; ++I)
      if (Autarky[I] == 1)
        Order.push_back(I);
    std::sort(Order.begin(), Order.end(), [&](unsigned A, unsigned B) {
      return Net.Nodes[A].Gain > Net.Nodes[B].Gain;
    });
    SmallVector<uint8_t, 64> ULUsed(NL, 0), VRUsed(NR, 0);
    SmallVector<PairKey, 64> Unique;
    for (unsigned I : Order) {
      unsigned UL = Net.Nodes[I].IL, VR = Net.Nodes[I].IR;
      if (!ULUsed[UL] && !VRUsed[VR]) {
        ULUsed[UL] = VRUsed[VR] = 1;
        Unique.push_back({UL, VR});
        if (OutSw)
          (*OutSw)[{UL, VR}] = Net.Nodes[I].Swap;
      }
    }
    if (Unique.empty())
      return;
    if (!findContractedCycle(Unique, nullptr)) {
      OutM = std::move(Unique);
      std::sort(OutM.begin(), OutM.end());
      return;
    }
    OutM.clear();
    for (const auto &P : Unique) {
      OutM.push_back(P);
      if (findContractedCycle(OutM, nullptr))
        OutM.pop_back();
    }
    std::sort(OutM.begin(), OutM.end());
  };

  //===--------------------------------------------------------------------===//
  // 5. Phase A: Solve K_3-Free Primal Cut + Residual Odd-Cycle Tie-Break
  //===--------------------------------------------------------------------===//
  BuiltCutNet PrimalNet = buildCutNetwork(PrimalRawIds, /*DualComm=*/false);
  const unsigned PK = PrimalNet.Nodes.size();
  SmallVector<PairKey, 64> BestM;
  double BestObj = 0.0;

  if (PK > 0) {
    PrimalNet.Flow.maxFlow(0, 1);
    SmallVector<int8_t, 128> PVal;
    PrimalNet.Flow.extractPersistencies(PK, PVal);

    // Exact residual cut tie-breaking for any rare frustrated odd cycles (-1)
    if (PK <= 450) {
      for (unsigned Step = 0; Step < 8; ++Step) {
        int Pivot = -1;
        double BestG = -1e18;
        for (unsigned I = 0; I < PK; ++I)
          if (PVal[I] == -1 && PrimalNet.Nodes[I].Gain > BestG) {
            BestG = PrimalNet.Nodes[I].Gain;
            Pivot = static_cast<int>(I);
          }
        if (Pivot < 0)
          break;
        int64_t PInf = INF_CAP << (Step + 1);
        SkewSymFlow Sub1 = PrimalNet.Flow;
        Sub1.addSymEdge(0, posM(Pivot), PInf);
        int64_t D1 = Sub1.maxFlow(0, 1);

        SkewSymFlow Sub0 = PrimalNet.Flow;
        Sub0.addSymEdge(posM(Pivot), 1, PInf);
        int64_t D0 = Sub0.maxFlow(0, 1);

        PrimalNet.Flow = (D1 <= D0) ? std::move(Sub1) : std::move(Sub0);
        SmallVector<int8_t, 128> NextVal;
        PrimalNet.Flow.extractPersistencies(PK, NextVal);
        for (unsigned I = 0; I < PK; ++I)
          if (PVal[I] == -1 && NextVal[I] != -1)
            PVal[I] = NextVal[I];
        if (PVal[Pivot] == -1)
          PVal[Pivot] = (D1 <= D0) ? 1 : 0;
      }
    }

    DenseMap<PairKey, bool> PSw;
    extractPrimalFromNet(PrimalNet, PVal, BestM, &PSw);

    // Polish BestM via exact closure cut if cycle projection dropped a producer
    if (!BestM.empty()) {
      SmallVector<unsigned, 64> BMIds;
      for (const auto &P : BestM) {
        int RId = getRawId(P.first, P.second);
        if (RId >= 0)
          BMIds.push_back(static_cast<unsigned>(RId));
      }
      BuiltCutNet PolNet = buildCutNetwork(BMIds, /*DualComm=*/false);
      PolNet.Flow.maxFlow(0, 1);
      SmallVector<int8_t, 64> PolVal;
      PolNet.Flow.extractPersistencies(PolNet.Nodes.size(), PolVal);
      SmallVector<PairKey, 64> PolM;
      DenseMap<PairKey, bool> PolSw;
      extractPrimalFromNet(PolNet, PolVal, PolM, &PolSw);
      if (evalGraphObjective(PolM, &PolSw) >
          evalGraphObjective(BestM, &PSw) + 1e-6) {
        BestM = std::move(PolM);
        PSw = std::move(PolSw);
      }
    }

    // Recover any zero-select-penalty free pairs freed by commutative orientation
    if (!BestM.empty()) {
      SmallVector<int, 64> CurPL(NL, -1), CurPR(NR, -1);
      DenseSet<ValPair> Avail = ExitExtSet;
      for (const ValPair &PhiVP : ExitPHIs)
        if (Cfg.EnableIRCost)
          Avail.insert(PhiVP);
      auto addOps = [&](unsigned UL, unsigned VR) {
        Instruction *U = DDGL.Insts[UL], *V = DDGR.Insts[VR];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        auto pen = [&](bool Sw) {
          double P = 0.0;
          forEachOpPair(U, V, Sw && Comm2,
                        [&](Value *OpL, Value *OpR, bool Ident) {
                          if (Ident || Avail.count({OpL, OpR}))
                            return;
                          if (isInBlock(OpL, LeftBB) &&
                              isInBlock(OpR, RightBB)) {
                            unsigned DL =
                                DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
                            unsigned DR =
                                DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
                            if (CurPL[DL] == static_cast<int>(DR))
                              return;
                          }
                          P += pairSelectCost(OpL, OpR);
                        });
          return P;
        };
        bool Sw = Comm2 && (pen(true) + 1e-9 < pen(false));
        forEachOpPair(U, V, Sw, [&](Value *OpL, Value *OpR, bool Ident) {
          if (!Ident)
            Avail.insert({OpL, OpR});
        });
      };
      for (const auto &P : BestM) {
        CurPL[P.first] = static_cast<int>(P.second);
        CurPR[P.second] = static_cast<int>(P.first);
      }
      for (const auto &P : BestM)
        addOps(P.first, P.second);

      SmallVector<PairKey, 16> Extra;
      for (unsigned UL = 0; UL < NL; ++UL) {
        if (CurPL[UL] >= 0 || PrimalNet.ByL[UL].empty())
          continue;
        int BestNode = -1;
        double BestNet = 1e-6;
        for (unsigned MIdx : PrimalNet.ByL[UL]) {
          unsigned VR = PrimalNet.Nodes[MIdx].IR;
          if (CurPR[VR] >= 0)
            continue;
          Instruction *U = DDGL.Insts[UL], *V = DDGR.Insts[VR];
          bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
          double BestP = 1e18;
          for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
            double P = 0.0;
            forEachOpPair(U, V, O == 1,
                          [&](Value *OpL, Value *OpR, bool Ident) {
                            if (Ident || Avail.count({OpL, OpR}))
                              return;
                            if (isInBlock(OpL, LeftBB) &&
                                isInBlock(OpR, RightBB)) {
                              unsigned DL = DDGL.InstToIdx.lookup(
                                  cast<Instruction>(OpL));
                              unsigned DR = DDGR.InstToIdx.lookup(
                                  cast<Instruction>(OpR));
                              if (CurPL[DL] == static_cast<int>(DR))
                                return;
                            }
                            P += pairSelectCost(OpL, OpR);
                          });
            BestP = std::min(BestP, P);
          }
          double DSav = Avail.count({U, V}) ? baseSelectCost(U) : 0.0;
          double NetG = PrimalNet.Nodes[MIdx].Gain + DSav - BestP;
          if (NetG > BestNet + 1e-9) {
            BestNet = NetG;
            BestNode = static_cast<int>(MIdx);
          }
        }
        if (BestNode >= 0) {
          unsigned VR = PrimalNet.Nodes[BestNode].IR;
          Extra.push_back({UL, VR});
          CurPL[UL] = static_cast<int>(VR);
          CurPR[VR] = static_cast<int>(UL);
          addOps(UL, VR);
        }
      }
      if (!Extra.empty()) {
        SmallVector<PairKey, 64> Trial = BestM;
        for (const auto &EP : Extra) {
          Trial.push_back(EP);
          if (findContractedCycle(Trial, nullptr))
            Trial.pop_back();
        }
        std::sort(Trial.begin(), Trial.end());
        if (evalGraphObjective(Trial) > evalGraphObjective(BestM, &PSw) + 1e-6)
          BestM = std::move(Trial);
      }
    }

    BestObj = BestM.empty() ? 0.0 : std::max(0.0, evalGraphObjective(BestM, &PSw));
    if (BestObj <= 0.0)
      BestM.clear();

    auto tryWarmList = [&](ArrayRef<unsigned> RawList) {
      if (RawList.empty())
        return;
      SmallVector<unsigned, 128> Sorted(RawList.begin(), RawList.end());
      std::sort(Sorted.begin(), Sorted.end(), [&](unsigned A, unsigned B) {
        return RawCands[A].Gain > RawCands[B].Gain;
      });
      SmallVector<PairKey, 64> Acyc;
      for (unsigned Id : Sorted) {
        PairKey PK{RawCands[Id].IL, RawCands[Id].IR};
        Acyc.push_back(PK);
        if (findContractedCycle(Acyc, nullptr))
          Acyc.pop_back();
      }
      if (Acyc.empty())
        return;
      std::sort(Acyc.begin(), Acyc.end());
      double DirectObj = evalGraphObjective(Acyc);
      if (DirectObj > BestObj + 1e-6) {
        BestObj = DirectObj;
        BestM = Acyc;
      }
      if (Acyc.size() <= 512) {
        SmallVector<unsigned, 64> AIds;
        for (const auto &P : Acyc) {
          int RId = getRawId(P.first, P.second);
          if (RId >= 0)
            AIds.push_back(static_cast<unsigned>(RId));
        }
        BuiltCutNet WNet = buildCutNetwork(AIds, /*DualComm=*/false);
        WNet.Flow.maxFlow(0, 1);
        SmallVector<int8_t, 64> WVal;
        WNet.Flow.extractPersistencies(WNet.Nodes.size(), WVal);
        SmallVector<PairKey, 64> WM;
        DenseMap<PairKey, bool> WSw;
        extractPrimalFromNet(WNet, WVal, WM, &WSw);
        double WObj = WM.empty() ? 0.0 : evalGraphObjective(WM, &WSw);
        if (WObj > BestObj + 1e-6) {
          BestObj = WObj;
          BestM = std::move(WM);
        }
      }
    };
    tryWarmList(ConeCurM);
    tryWarmList(ConeM0);
  }

  //===--------------------------------------------------------------------===//
  // 6. Phase B: Complete Unpruned G_{2V} Certificate & Row-Wise Residual BnB
  //===--------------------------------------------------------------------===//
  const bool RunCompleteCert =
      (std::max(NL, NR) <= Cfg.CompleteMaxInsts) && (SoundIds.size() <= 900);
  if (!RunCompleteCert) {
    if (OutStats)
      OutStats->LargeConeFlow++;
    Out.Matching = std::move(BestM);
    Out.AcyclicComponents = Out.Matching.size();
    return Out;
  }

  BuiltCutNet FullNet = buildCutNetwork(SoundIds, /*DualComm=*/true);
  const unsigned FK = FullNet.Nodes.size();
  if (FK == 0 || FK > 1600) {
    if (OutStats)
      OutStats->LargeConeFlow++;
    Out.Matching = std::move(BestM);
    Out.AcyclicComponents = Out.Matching.size();
    return Out;
  }

  int64_t RootCut = FullNet.Flow.maxFlow(0, 1);
  double RootUB = static_cast<double>(2 * FullNet.FPos - RootCut) / (2.0 * HSCALE);

  // Check if FullNet's own 1st flow already yields an even better primal!
  {
    SmallVector<int8_t, 128> FVal;
    FullNet.Flow.extractPersistencies(FK, FVal);
    SmallVector<PairKey, 64> FM;
    DenseMap<PairKey, bool> FSw;
    extractPrimalFromNet(FullNet, FVal, FM, &FSw);
    double FObj = FM.empty() ? 0.0 : evalGraphObjective(FM, &FSw);
    if (FObj > BestObj + 1e-6) {
      BestObj = FObj;
      BestM = std::move(FM);
    }
  }

  if (RootUB <= BestObj + 1e-4) {
    if (OutStats)
      OutStats->CertifiedOneFlow++;
    Out.Matching = std::move(BestM);
    Out.AcyclicComponents = Out.Matching.size();
    return Out;
  }

  // Row-wise Incremental Residual-Flow Branch-and-Cut directly on FullNet.Flow!
  SmallVector<int, 64> IncumbentL(NL, -1);
  for (const auto &P : BestM)
    IncumbentL[P.first] = static_cast<int>(P.second);

  uint64_t ExtraFlows = 0;
  bool HitBudget = false;
  const double MaxMs = (FK <= 600) ? 8.0 : 2.5;
  auto TStart = std::chrono::steady_clock::now();

  std::function<void(const SkewSymFlow &, int64_t)> solveResidual =
      [&](const SkewSymFlow &CurFlow, int64_t CurCut) {
        if (HitBudget)
          return;
        double CurUB =
            static_cast<double>(2 * FullNet.FPos - CurCut) / (2.0 * HSCALE);
        if (CurUB <= BestObj + 1e-4)
          return;

        SmallVector<int8_t, 128> Autarky;
        CurFlow.extractPersistencies(FK, Autarky);

        SmallVector<PairKey, 64> RawIntPairs, CycPairs;
        DenseMap<PairKey, bool> HintSw;
        SmallVector<uint8_t, 64> ULSeen(NL, 0), VRSeen(NR, 0);
        for (unsigned I = 0; I < FK; ++I) {
          if (Autarky[I] == 1) {
            unsigned UL = FullNet.Nodes[I].IL, VR = FullNet.Nodes[I].IR;
            if (!ULSeen[UL] && !VRSeen[VR]) {
              ULSeen[UL] = VRSeen[VR] = 1;
              RawIntPairs.push_back({UL, VR});
              HintSw[{UL, VR}] = FullNet.Nodes[I].Swap;
            }
          }
        }
        bool HasCyc =
            !RawIntPairs.empty() && findContractedCycle(RawIntPairs, &CycPairs);
        if (!HasCyc) {
          std::sort(RawIntPairs.begin(), RawIntPairs.end());
          double Obj = RawIntPairs.empty()
                           ? 0.0
                           : evalGraphObjective(RawIntPairs, &HintSw);
          if (Obj > BestObj + 1e-6) {
            BestObj = Obj;
            BestM = RawIntPairs;
          }
          if (CurUB <= BestObj + 1e-4)
            return;
        } else {
          SmallVector<PairKey, 64> ProjM;
          extractPrimalFromNet(FullNet, Autarky, ProjM);
          double Obj = ProjM.empty() ? 0.0 : evalGraphObjective(ProjM);
          if (Obj > BestObj + 1e-6) {
            BestObj = Obj;
            BestM = std::move(ProjM);
          }
          if (CurUB <= BestObj + 1e-4)
            return;
        }

        auto runChild = [&](SkewSymFlow &Child, int64_t BaseC) {
          if (++ExtraFlows > Cfg.MaxBranchFlows ||
              ((ExtraFlows & 31ULL) == 0 &&
               std::chrono::duration<double, std::milli>(
                   std::chrono::steady_clock::now() - TStart)
                       .count() > MaxMs)) {
            HitBudget = true;
            return;
          }
          int64_t NC = BaseC + Child.maxFlow(0, 1);
          solveResidual(Child, NC);
        };

        // Case A: Pick the highest-impact row UL with frustrated (-1) candidates
        auto pickBranchRow = [&](const SmallVectorImpl<int8_t> &VMap,
                                 SmallVectorImpl<unsigned> &OutUndec) -> int {
          int BestUL = -1;
          double BestMax = -1e18;
          unsigned BestDeg = 9999;
          for (unsigned UL = 0; UL < NL; ++UL) {
            bool HasOne = false;
            unsigned Cnt = 0;
            double RMax = -1e18;
            for (unsigned MIdx : FullNet.ByL[UL]) {
              if (VMap[MIdx] == 1)
                HasOne = true;
              else if (VMap[MIdx] == -1) {
                Cnt++;
                RMax = std::max(RMax, FullNet.Nodes[MIdx].Gain);
              }
            }
            if (HasOne || Cnt == 0)
              continue;
            if (RMax > BestMax + 1e-6 ||
                (std::abs(RMax - BestMax) <= 1e-6 && Cnt < BestDeg)) {
              BestMax = RMax;
              BestDeg = Cnt;
              BestUL = static_cast<int>(UL);
            }
          }
          if (BestUL >= 0)
            for (unsigned MIdx : FullNet.ByL[static_cast<unsigned>(BestUL)])
              if (VMap[MIdx] == -1)
                OutUndec.push_back(MIdx);
          return BestUL;
        };

        SmallVector<unsigned, 8> UndecM;
        int BranchUL = pickBranchRow(Autarky, UndecM);

        if (BranchUL >= 0) {
          unsigned UL = static_cast<unsigned>(BranchUL);
          int IncVR = IncumbentL[UL];
          std::sort(UndecM.begin(), UndecM.end(), [&](unsigned A, unsigned B) {
            bool AInc = (static_cast<int>(FullNet.Nodes[A].IR) == IncVR);
            bool BInc = (static_cast<int>(FullNet.Nodes[B].IR) == IncVR);
            return (AInc != BInc)
                       ? AInc
                       : (FullNet.Nodes[A].Gain > FullNet.Nodes[B].Gain);
          });

          // Multi-way row partition: either one undecided MIdx is 1, or all 0!
          for (unsigned MIdx : UndecM) {
            if (HitBudget || CurUB <= BestObj + 1e-4)
              break;
            SkewSymFlow Sub1 = CurFlow;
            Sub1.addSymEdge(0, posM(MIdx), INF_CAP);
            runChild(Sub1, CurCut);
          }
          if (!HitBudget && CurUB > BestObj + 1e-4) {
            SkewSymFlow Sub0 = CurFlow;
            for (unsigned MIdx : UndecM)
              Sub0.addSymEdge(posM(MIdx), 1, INF_CAP);
            runChild(Sub0, CurCut);
          }
          return;
        }

        // If Autarky is completely integral and acyclic, RawIntPairs is already
        // the exact constrained minimum cut of CurFlow's entire subtree.
        if (!HasCyc)
          return;

        // Case B: All variables integral -> lazy >=3-hop contracted-DDG cycle
        if (!CycPairs.empty()) {
          SkewSymFlow PrefixFlow = CurFlow;
          int64_t PrefixCut = CurCut;
          for (unsigned R = 0; R < CycPairs.size(); ++R) {
            if (HitBudget || CurUB <= BestObj + 1e-4)
              break;
            const auto &Ors = FullNet.PairNodes[CycPairs[R]];
            SkewSymFlow Sub = PrefixFlow;
            for (unsigned MIdx : Ors)
              Sub.addSymEdge(posM(MIdx), 1, INF_CAP);
            runChild(Sub, PrefixCut);
            if (Ors.size() == 1 && R + 1 < CycPairs.size()) {
              PrefixFlow.addSymEdge(0, posM(Ors[0]), INF_CAP);
              if (++ExtraFlows > Cfg.MaxBranchFlows) {
                HitBudget = true;
                break;
              }
              PrefixCut += PrefixFlow.maxFlow(0, 1);
            }
          }
        }
      };

  solveResidual(FullNet.Flow, RootCut);

  if (OutStats) {
    OutStats->ExtraResidualFlows += ExtraFlows;
    if (!HitBudget)
      OutStats->CertifiedResidualBnB++;
    else
      OutStats->LargeConeFlow++;
  }
  Out.Matching = std::move(BestM);
  Out.AcyclicComponents = Out.Matching.size();
  return Out;
}

} // namespace darm_qap
} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_IRDATAFLOWMINCUTMATCHER_H
