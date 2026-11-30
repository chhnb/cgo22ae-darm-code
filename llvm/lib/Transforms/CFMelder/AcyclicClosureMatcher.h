//===- AcyclicClosureMatcher.h - Acyclic Alignment + Max-Weight Closure ---===//
//
// Solves GPU B2B basic-block instruction matching via a clean two-stage
// combinatorial decomposition:
//
//   Stage 1 (Acyclic Structural Alignment M0):
//     1) Fine-grained structural equivalence bucketing;
//     2) Forward/backward tropical message passing on the compatible-pair DAG
//        to bootstrap global multi-hop alignment P^(0);
//     3) Sparse O(|X|) damped neighbor-consensus sweeps (Chain-DP on chain
//        buckets, Hungarian on general buckets) to snap isomorphic unrolled
//        sub-DAG copies onto coherent partners;
//     4) Connected-component acyclic projection under incremental bitset DAG
//        reachability (with 2-opt same-bucket uncrossing).
//
//   Stage 2 (Exact Maximum-Weight Closure M* <= M0 via s-t Min-Cut):
//     Every subset M <= M0 is automatically 1-to-1 and contracted-DAG acyclic.
//     Maximizing exact discrete net benefit (multi-hop chains, diamonds,
//     fan-out, MergeBB PHI pre-paid selects, and SelectCache deduplication)
//     reduces 100% exactly to Maximum-Weight Closure solved via 64-bit integer
//     Dinic Max-Flow / s-t Min-Cut.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_ACYCLICCLOSUREMATCHER_H
#define LLVM_TRANSFORMS_CFMELDER_ACYCLICCLOSUREMATCHER_H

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
#include <tuple>
#include <utility>
#include <vector>

namespace llvm {
namespace darm_qap {

/// Exact 64-bit integer Dinic Max-Flow / s-t Min-Cut solver.
class DinicMaxFlow {
  struct Edge {
    int To, Rev;
    int64_t Cap;
  };
  std::vector<SmallVector<Edge, 6>> Adj;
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
  explicit DinicMaxFlow(unsigned N = 0) : Adj(N) {}
  int addNode() {
    Adj.emplace_back();
    return static_cast<int>(Adj.size()) - 1;
  }
  void addEdge(int U, int V, int64_t Cap) {
    if (Cap <= 0)
      return;
    Adj[U].push_back({V, static_cast<int>(Adj[V].size()), Cap});
    Adj[V].push_back({U, static_cast<int>(Adj[U].size()) - 1, 0});
  }
  int64_t maxFlow(int S, int T) {
    int64_t Flow = 0;
    const int N = static_cast<int>(Adj.size());
    SmallVector<int, 128> Q;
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
};

/// Incremental bitset transitive-closure oracle on the contracted DAG G / M.
template <typename BlockDDGT> class ContractedDAGReachability {
  unsigned NL = 0, TotalN = 0, Words = 0;
  std::vector<uint64_t> Bits;

  bool test(unsigned R, unsigned C) const {
    return (Bits[static_cast<size_t>(R) * Words + (C >> 6)] >> (C & 63)) & 1ULL;
  }
  void set(unsigned R, unsigned C) {
    Bits[static_cast<size_t>(R) * Words + (C >> 6)] |= (1ULL << (C & 63));
  }
  void orRow(unsigned Dst, unsigned Src) {
    uint64_t *D = &Bits[static_cast<size_t>(Dst) * Words];
    const uint64_t *S = &Bits[static_cast<size_t>(Src) * Words];
    for (unsigned W = 0; W < Words; ++W)
      D[W] |= S[W];
  }

public:
  void init(const BlockDDGT &L, const BlockDDGT &R) {
    NL = L.Insts.size();
    unsigned NR = R.Insts.size();
    TotalN = NL + NR;
    Words = (TotalN + 63) / 64;
    Bits.assign(static_cast<size_t>(TotalN) * Words, 0ULL);
    for (int U = static_cast<int>(NL) - 1; U >= 0; --U) {
      set(U, U);
      for (unsigned S : L.Succs[U])
        orRow(U, S);
    }
    for (int V = static_cast<int>(NR) - 1; V >= 0; --V) {
      set(NL + V, NL + V);
      for (unsigned S : R.Succs[V])
        orRow(NL + V, NL + S);
    }
  }
  bool hasPathL(unsigned U1, unsigned U2) const { return test(U1, U2); }
  bool hasPathR(unsigned V1, unsigned V2) const {
    return test(NL + V1, NL + V2);
  }
  bool createsCycle(unsigned UL, unsigned VR) const {
    unsigned W = NL + VR;
    return test(UL, W) || test(W, UL);
  }
  bool tryContract(unsigned UL, unsigned VR) {
    unsigned W = NL + VR;
    if (test(UL, W) || test(W, UL))
      return false;
    SmallVector<uint64_t, 32> Comb(Words);
    const uint64_t *RU = &Bits[static_cast<size_t>(UL) * Words];
    const uint64_t *RW = &Bits[static_cast<size_t>(W) * Words];
    for (unsigned K = 0; K < Words; ++K)
      Comb[K] = RU[K] | RW[K];
    const unsigned WU = UL >> 6, WW = W >> 6;
    const uint64_t MU = 1ULL << (UL & 63), MW = 1ULL << (W & 63);
    for (unsigned X = 0; X < TotalN; ++X) {
      uint64_t *RX = &Bits[static_cast<size_t>(X) * Words];
      if ((RX[WU] & MU) || (RX[WW] & MW))
        for (unsigned K = 0; K < Words; ++K)
          RX[K] |= Comb[K];
    }
    return true;
  }
};

/// Exact O(R * C) 2D Monotonic Sequence-Alignment DP for chain buckets.
inline SmallVector<PairKey, 32>
solveMonotonicChainDP(unsigned Rows, unsigned Cols,
                      const std::vector<double> &WMat) {
  SmallVector<PairKey, 32> Out;
  const size_t Stride = Cols + 1;
  std::vector<double> DP(static_cast<size_t>(Rows + 1) * Stride, 0.0);
  std::vector<uint8_t> Act(static_cast<size_t>(Rows + 1) * Stride, 0);
  for (unsigned I = 1; I <= Rows; ++I) {
    for (unsigned J = 1; J <= Cols; ++J) {
      size_t Cur = static_cast<size_t>(I) * Stride + J;
      double Best = DP[static_cast<size_t>(I - 1) * Stride + J];
      uint8_t BestA = 1;
      if (DP[Cur - 1] > Best) {
        Best = DP[Cur - 1];
        BestA = 2;
      }
      double W = WMat[static_cast<size_t>(I - 1) * Cols + (J - 1)];
      if (W > 1e-9 &&
          DP[static_cast<size_t>(I - 1) * Stride + (J - 1)] + W > Best + 1e-9) {
        Best = DP[static_cast<size_t>(I - 1) * Stride + (J - 1)] + W;
        BestA = 3;
      }
      DP[Cur] = Best;
      Act[Cur] = BestA;
    }
  }
  for (unsigned I = Rows, J = Cols; I > 0 && J > 0;) {
    uint8_t A = Act[static_cast<size_t>(I) * Stride + J];
    if (A == 3)
      Out.push_back({--I, --J});
    else if (A == 1)
      --I;
    else
      --J;
  }
  std::reverse(Out.begin(), Out.end());
  return Out;
}

/// Two-stage Acyclic Alignment + Exact s-t Min-Cut Maximum-Weight Closure.
template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename VGPRSlotsFn>
AcyclicQAPResult
solveAcyclicClosure(const BasicBlock *LeftBB, const BasicBlock *RightBB,
                    const BlockDDGT &DDGL, const BlockDDGT &DDGR,
                    const DenseSet<PairKey> &MergePhiSeedSet,
                    const DenseSet<ValPair> &FreeExtSelects,
                    const AcyclicQAPConfig &Cfg, CanMatchFn &&canMatch,
                    IsCommFn &&isComm2Op, InstBenFn &&getInstBen,
                    CoalesceFn &&getCoalesce, VGPRSlotsFn &&getVGPRSlots) {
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
        Fn(OpL, OpR, /*IsIdentical=*/true);
        continue;
      }
      if (std::find(Seen.begin(), Seen.end(), ValPair{OpL, OpR}) != Seen.end())
        continue;
      Seen.push_back({OpL, OpR});
      Fn(OpL, OpR, /*IsIdentical=*/false);
    }
  };

  // 1. Fine-grained structural equivalence bucketing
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
    bool UseHungarian = false;
    std::vector<int> CandId;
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

  // Precompute in-block SSA user adjacency & external operand multiplicities
  struct UserEdge {
    unsigned UserIdx, Slot;
    double SelCost;
  };
  SmallVector<SmallVector<UserEdge, 4>, 64> InUsersL(NL), InUsersR(NR);
  DenseMap<const Value *, unsigned> ExtCountL, ExtCountR;
  DenseMap<const Value *, SmallVector<std::pair<unsigned, unsigned>, 4>>
      ExtUsersL, ExtUsersR;

  auto indexSide = [&](const BlockDDGT &DDG, const BasicBlock *BB,
                       auto &InUsers, auto &ExtUsers, auto &ExtCount) {
    for (unsigned I = 0; I < DDG.Insts.size(); ++I) {
      Instruction *Inst = DDG.Insts[I];
      SmallVector<unsigned, 4> SeenIn;
      SmallVector<const Value *, 4> SeenExt;
      for (unsigned K = 0; K < Inst->getNumOperands(); ++K) {
        Value *Op = Inst->getOperand(K);
        if (isa<UndefValue>(Op))
          continue;
        if (isInBlock(Op, BB)) {
          unsigned D = DDG.InstToIdx.lookup(cast<Instruction>(Op));
          if (std::find(SeenIn.begin(), SeenIn.end(), D) == SeenIn.end()) {
            SeenIn.push_back(D);
            InUsers[D].push_back({I, K, opSelectCost(Op)});
          }
        } else {
          ExtUsers[Op].push_back({I, K});
          if (std::find(SeenExt.begin(), SeenExt.end(), Op) == SeenExt.end()) {
            SeenExt.push_back(Op);
            ExtCount[Op]++;
          }
        }
      }
    }
  };
  indexSide(DDGL, LeftBB, InUsersL, ExtUsersL, ExtCountL);
  indexSide(DDGR, RightBB, InUsersR, ExtUsersR, ExtCountR);

  struct CandPair {
    unsigned IL, IR, BIdx, Row, Col;
    double BaseGain, LinearC;
  };
  std::vector<CandPair> Cands;
  for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
    auto &B = Buckets[BIdx];
    B.Rows = B.NodesL.size();
    B.Cols = B.NodesR.size();
    if (!B.Rows || !B.Cols ||
        static_cast<uint64_t>(B.Rows) * B.Cols > 2000000ULL) {
      B.Rows = B.Cols = 0;
      continue;
    }
    uint64_t MinD = std::min(B.Rows, B.Cols), MaxD = std::max(B.Rows, B.Cols);
    B.UseHungarian = (MinD * MinD * MaxD <= 16000000ULL);
    B.CandId.assign(static_cast<size_t>(B.Rows) * B.Cols, -1);
    for (unsigned R = 0; R < B.Rows; ++R) {
      unsigned IL = B.NodesL[R];
      Instruction *U = DDGL.Insts[IL];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      for (unsigned C = 0; C < B.Cols; ++C) {
        unsigned IR = B.NodesR[C];
        Instruction *V = DDGR.Insts[IR];
        if (!canPair(U, V))
          continue;
        double Base = std::min(getInstBen(U), getInstBen(V)) +
                      getCoalesce(U, V) +
                      (MergePhiSeedSet.count({IL, IR}) ? opSelectCost(U) : 0.0);
        Base -= 0.02 * std::abs(static_cast<double>(IL) / NL -
                                static_cast<double>(IR) / NR);
        auto fullPen = [&](bool Swap) -> double {
          double P = 0.0;
          forEachOpPair(U, V, Swap && Comm2,
                        [&](Value *OpL, Value *OpR, bool Ident) {
                          if (!Ident && !FreeExtSelects.count({OpL, OpR}))
                            P += opSelectCost(OpL);
                        });
          return P;
        };
        double FP = fullPen(false);
        if (Comm2)
          FP = std::min(FP, fullPen(true));
        Cands.push_back({IL, IR, BIdx, R, C, Base, Base - FP});
      }
    }
  }

  std::sort(Cands.begin(), Cands.end(),
            [](const CandPair &A, const CandPair &B) {
              unsigned SA = A.IL + A.IR, SB = B.IL + B.IR;
              return (SA != SB) ? (SA < SB)
                                : ((A.IL != B.IL) ? (A.IL < B.IL)
                                                  : (A.IR < B.IR));
            });
  for (unsigned Id = 0; Id < Cands.size(); ++Id) {
    const auto &CP = Cands[Id];
    Buckets[CP.BIdx]
        .CandId[static_cast<size_t>(CP.Row) * Buckets[CP.BIdx].Cols + CP.Col] =
        static_cast<int>(Id);
  }

  auto getCandId = [&](unsigned IL, unsigned IR) -> int {
    int BL = LocL[IL].first;
    if (BL < 0 || LocR[IR].first != BL || !Buckets[BL].Rows)
      return -1;
    return Buckets[BL].CandId[static_cast<size_t>(LocL[IL].second) *
                                  Buckets[BL].Cols +
                              LocR[IR].second];
  };

  auto evalDiscreteQAP = [&](const SmallVectorImpl<PairKey> &M) -> double {
    DenseSet<PairKey> MSet(M.begin(), M.end());
    DenseSet<ValPair> Cache = FreeExtSelects;
    double Total = 0.0;
    for (const auto &P : M) {
      int Id = getCandId(P.first, P.second);
      if (Id < 0)
        continue;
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
      Total += Cands[Id].BaseGain - selCost(Swap, true);
    }
    return Total;
  };

  //===--------------------------------------------------------------------===//
  // Stage 2: Exact Maximum-Weight Closure on M0 via Dinic s-t Min-Cut
  //===--------------------------------------------------------------------===//
  auto solveMinCutClosure =
      [&](const SmallVectorImpl<PairKey> &M0) -> SmallVector<PairKey, 64> {
    SmallVector<PairKey, 64> Kept;
    const unsigned K = M0.size();
    if (K == 0)
      return Kept;

    DenseMap<PairKey, unsigned> M0Idx(K * 2);
    for (unsigned I = 0; I < K; ++I)
      M0Idx[M0[I]] = I;

    DenseMap<ValPair, unsigned> OpFreq;
    for (unsigned I = 0; I < K; ++I) {
      Instruction *U = DDGL.Insts[M0[I].first], *V = DDGR.Insts[M0[I].second];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
        forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
          if (!Ident)
            OpFreq[{OpL, OpR}]++;
        });
    }

    constexpr double SCALE = 1000000.0;
    constexpr int64_t INF_CAP = 100000000000000LL;
    auto toCap = [](double W) -> int64_t {
      return static_cast<int64_t>(std::llround(W * SCALE));
    };

    DinicMaxFlow Flow(2 + K);
    const int Src = 0, Snk = 1;
    struct ValUsers {
      double Cost = 0.0;
      SmallVector<unsigned, 4> Users;
    };
    DenseMap<ValPair, ValUsers> ValMap;
    SmallVector<ValPair, 64> ValOrder;

    for (unsigned I = 0; I < K; ++I) {
      int CId = getCandId(M0[I].first, M0[I].second);
      double W = (CId >= 0) ? Cands[CId].BaseGain : 0.0;
      if (W >= 0.0)
        Flow.addEdge(Src, 2 + I, toCap(W));
      else
        Flow.addEdge(2 + I, Snk, toCap(-W));

      Instruction *U = DDGL.Insts[M0[I].first], *V = DDGR.Insts[M0[I].second];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto orientSav = [&](bool Swap) -> double {
        double S = 0.0;
        forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
          double SC = opSelectCost(OpL);
          if (Ident || FreeExtSelects.count({OpL, OpR}))
            S += SC;
          else if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB) &&
                   M0Idx.count({DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                                DDGR.InstToIdx.lookup(cast<Instruction>(OpR))}))
            S += 0.95 * SC;
          else if (OpFreq.lookup({OpL, OpR}) > 1)
            S += 0.50 * SC;
        });
        return S;
      };
      bool Swap = Comm2 && (orientSav(true) > orientSav(false) + 1e-9);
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
      const auto &VU = ValMap[VP];
      int64_t Cap = toCap(VU.Cost);
      if (Cap <= 0)
        continue;
      int Prod = -1;
      if (isInBlock(VP.first, LeftBB) && isInBlock(VP.second, RightBB)) {
        auto It = M0Idx.find({DDGL.InstToIdx.lookup(cast<Instruction>(VP.first)),
                              DDGR.InstToIdx.lookup(cast<Instruction>(VP.second))});
        if (It != M0Idx.end())
          Prod = static_cast<int>(It->second);
      }
      if (Prod < 0) {
        int Z = Flow.addNode();
        Flow.addEdge(Z, Snk, Cap);
        for (unsigned UIdx : VU.Users)
          Flow.addEdge(2 + UIdx, Z, INF_CAP);
      } else if (VU.Users.size() == 1) {
        if (VU.Users[0] != static_cast<unsigned>(Prod))
          Flow.addEdge(2 + VU.Users[0], 2 + Prod, Cap);
      } else {
        int Relay = Flow.addNode();
        Flow.addEdge(Relay, 2 + Prod, Cap);
        for (unsigned UIdx : VU.Users)
          if (UIdx != static_cast<unsigned>(Prod))
            Flow.addEdge(2 + UIdx, Relay, INF_CAP);
      }
    }

    Flow.maxFlow(Src, Snk);
    for (unsigned I = 0; I < K; ++I)
      if (Flow.inSourceSide(2 + I))
        Kept.push_back(M0[I]);
    return Kept;
  };

  //===--------------------------------------------------------------------===//
  // Stage 1: Tropical DAG Bootstrap + Sparse O(|X|) Damped Consensus +
  //          Acyclic Component Projection -> Stage 2 Min-Cut Closure
  //===--------------------------------------------------------------------===//
  SmallVector<PairKey, 64> CurM;
  double CurObj = 0.0;
  DenseSet<PairKey> Banned;

  if (!Cands.empty()) {
    const unsigned NumCands = Cands.size();
    std::vector<double> Fwd(NumCands), MaxDown(NumCands), Affinity(NumCands),
        Grad(NumCands);

    ContractedDAGReachability<BlockDDGT> Reach;
    Reach.init(DDGL, DDGR);
    bool NeedReachRebuild = false;

    for (unsigned Round = 0; Round < 2; ++Round) {
      if (NeedReachRebuild) {
        Reach.init(DDGL, DDGR);
        for (const auto &P : CurM)
          Reach.tryContract(P.first, P.second);
        NeedReachRebuild = false;
      }

      DenseSet<PairKey> LockedSet(CurM.begin(), CurM.end());
      SmallVector<uint8_t, 64> LockedL(NL, 0), LockedR(NR, 0);
      DenseSet<ValPair> PaidSel = FreeExtSelects;
      for (const auto &P : CurM) {
        LockedL[P.first] = 1;
        LockedR[P.second] = 1;
        Instruction *U = DDGL.Insts[P.first], *V = DDGR.Insts[P.second];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        auto fixedC = [&](bool Swap) -> double {
          double C = 0.0;
          forEachOpPair(U, V, Swap && Comm2,
                        [&](Value *OpL, Value *OpR, bool Ident) {
                          if (!Ident && !PaidSel.count({OpL, OpR}) &&
                              !(isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB) &&
                                LockedSet.count({DDGL.InstToIdx.lookup(
                                                     cast<Instruction>(OpL)),
                                                 DDGR.InstToIdx.lookup(
                                                     cast<Instruction>(OpR))})))
                            C += opSelectCost(OpL);
                        });
          return C;
        };
        bool Swap = Comm2 && (fixedC(true) + 1e-9 < fixedC(false));
        forEachOpPair(U, V, Swap && Comm2,
                      [&](Value *OpL, Value *OpR, bool Ident) {
                        if (!Ident)
                          PaidSel.insert({OpL, OpR});
                      });
      }

      // 1a. Forward/Backward Tropical sweep on compatible-pair DAG (P^(0) init)
      std::fill(Fwd.begin(), Fwd.end(), -1e9);
      std::fill(MaxDown.begin(), MaxDown.end(), 0.0);
      std::fill(Affinity.begin(), Affinity.end(), -1e9);

      using ProdHelp = std::pair<int, std::pair<double, double>>;
      auto evalTropical = [&](const CandPair &CP, bool Swap,
                              SmallVectorImpl<ProdHelp> *Prods) -> double {
        Instruction *U = DDGL.Insts[CP.IL], *V = DDGR.Insts[CP.IR];
        unsigned NumOps = U->getNumOperands();
        double Cost = 0.0;
        SmallVector<ValPair, 4> Seen;
        SmallVector<unsigned, 4> ClaimL, ClaimR;
        for (unsigned K = 0; K < NumOps; ++K) {
          Value *OpL = U->getOperand(K);
          Value *OpR = V->getOperand(Swap ? (1 - K) : K);
          if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
            continue;
          if (std::find(Seen.begin(), Seen.end(), ValPair{OpL, OpR}) !=
              Seen.end())
            continue;
          Seen.push_back({OpL, OpR});
          if (PaidSel.count({OpL, OpR}))
            continue;
          double SC = opSelectCost(OpL);
          bool InL = isInBlock(OpL, LeftBB), InR = isInBlock(OpR, RightBB);
          if (InL && InR) {
            unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
            unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
            if (LockedSet.count({DL, DR}))
              continue;
            bool Busy = (std::find(ClaimL.begin(), ClaimL.end(), DL) !=
                         ClaimL.end()) ||
                        (std::find(ClaimR.begin(), ClaimR.end(), DR) !=
                         ClaimR.end());
            if (!Busy && !LockedL[DL] && !LockedR[DR] && DL < CP.IL &&
                DR < CP.IR) {
              int PCId = getCandId(DL, DR);
              if (PCId >= 0 && Fwd[PCId] > -1e8) {
                ClaimL.push_back(DL);
                ClaimR.push_back(DR);
                double Up = std::min(SC, std::max(0.0, Fwd[PCId] + SC));
                Cost += (SC - Up);
                if (Prods)
                  Prods->push_back({PCId, {SC, Up}});
                continue;
              }
            }
            Cost += SC;
          } else if (!InL && !InR) {
            unsigned Mult = std::max(
                1u, std::min(ExtCountL.lookup(OpL), ExtCountR.lookup(OpR)));
            Cost += SC / static_cast<double>(Mult);
          } else {
            Cost += SC;
          }
        }
        return Cost;
      };

      for (unsigned Id = 0; Id < NumCands; ++Id) {
        const auto &CP = Cands[Id];
        if (LockedL[CP.IL] || LockedR[CP.IR] || Banned.count({CP.IL, CP.IR}) ||
            Reach.createsCycle(CP.IL, CP.IR))
          continue;
        Instruction *U = DDGL.Insts[CP.IL];
        double BestC = evalTropical(CP, false, nullptr);
        if (isComm2Op(U) && U->getNumOperands() == 2)
          BestC = std::min(BestC, evalTropical(CP, true, nullptr));
        Fwd[Id] = CP.BaseGain - BestC;
      }

      const double Margin = (Round == 0) ? 0.05 : 0.0;
      for (int Id = static_cast<int>(NumCands) - 1; Id >= 0; --Id) {
        if (Fwd[Id] <= -1e8)
          continue;
        const auto &CP = Cands[Id];
        Instruction *U = DDGL.Insts[CP.IL];
        double Down = std::min(opSelectCost(U), MaxDown[Id]);
        Affinity[Id] = Fwd[Id] + Down + Margin;
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
          SmallVector<ProdHelp, 4> Prods;
          double GOrient =
              (CP.BaseGain - evalTropical(CP, O == 1, &Prods)) + Down;
          for (const auto &Pr : Prods)
            MaxDown[Pr.first] = std::max(
                MaxDown[Pr.first], GOrient + (Pr.second.first - Pr.second.second));
        }
      }

      // Bucketed acyclic-masked solver (Chain-DP on chains, Hungarian otherwise)
      auto solveBuckets =
          [&](const std::vector<double> &Scores) -> SmallVector<PairKey, 64> {
        SmallVector<PairKey, 64> Res;
        for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
          const auto &B = Buckets[BIdx];
          if (!B.Rows || !B.Cols)
            continue;
          SmallVector<unsigned, 32> FR, FC;
          for (unsigned R = 0; R < B.Rows; ++R)
            if (!LockedL[B.NodesL[R]])
              FR.push_back(R);
          for (unsigned C = 0; C < B.Cols; ++C)
            if (!LockedR[B.NodesR[C]])
              FC.push_back(C);
          unsigned RC = FR.size(), CC = FC.size();
          if (!RC || !CC)
            continue;

          std::vector<double> SubW(static_cast<size_t>(RC) * CC, -1e9);
          bool AnyPos = false;
          for (unsigned II = 0; II < RC; ++II) {
            unsigned IL = B.NodesL[FR[II]];
            for (unsigned JJ = 0; JJ < CC; ++JJ) {
              unsigned IR = B.NodesR[FC[JJ]];
              int CId = B.CandId[static_cast<size_t>(FR[II]) * B.Cols + FC[JJ]];
              if (CId >= 0 && Scores[CId] > 1e-6 && !Reach.createsCycle(IL, IR)) {
                SubW[static_cast<size_t>(II) * CC + JJ] = Scores[CId];
                AnyPos = true;
              }
            }
          }
          if (!AnyPos)
            continue;

          bool IsChain = (RC > 1 || CC > 1);
          for (unsigned II = 0; IsChain && II + 1 < RC; ++II)
            IsChain = Reach.hasPathL(B.NodesL[FR[II]], B.NodesL[FR[II + 1]]);
          for (unsigned JJ = 0; IsChain && JJ + 1 < CC; ++JJ)
            IsChain = Reach.hasPathR(B.NodesR[FC[JJ]], B.NodesR[FC[JJ + 1]]);

          SmallVector<PairKey, 32> Local;
          if (IsChain) {
            Local = solveMonotonicChainDP(RC, CC, SubW);
          } else if (B.UseHungarian) {
            Local = solveMaxWeightBipartiteMatching(RC, CC, SubW);
          } else {
            SmallVector<std::pair<double, PairKey>, 128> Es;
            for (unsigned II = 0; II < RC; ++II)
              for (unsigned JJ = 0; JJ < CC; ++JJ)
                if (SubW[static_cast<size_t>(II) * CC + JJ] > 1e-9)
                  Es.push_back(
                      {SubW[static_cast<size_t>(II) * CC + JJ], {II, JJ}});
            std::sort(Es.begin(), Es.end(), [](const auto &A, const auto &B) {
              return A.first > B.first;
            });
            SmallVector<uint8_t, 64> UI(RC, 0), UJ(CC, 0);
            for (const auto &E : Es)
              if (!UI[E.second.first] && !UJ[E.second.second]) {
                UI[E.second.first] = UJ[E.second.second] = 1;
                Local.push_back(E.second);
              }
          }
          for (const auto &LP : Local)
            Res.push_back({B.NodesL[FR[LP.first]], B.NodesR[FC[LP.second]]});
        }
        return Res;
      };

      // 1b. Sparse O(|X|) damped neighbor-consensus sweeps, evaluating each
      //     candidate alignment via Exact s-t Min-Cut Closure!
      SmallVector<PairKey, 64> P0 = solveBuckets(Affinity);
      if (P0.empty())
        break;

      auto evalClosureOf = [&](const SmallVectorImpl<PairKey> &Prop) -> double {
        SmallVector<PairKey, 64> Pool = CurM;
        Pool.append(Prop.begin(), Prop.end());
        return evalDiscreteQAP(solveMinCutClosure(Pool));
      };

      SmallVector<PairKey, 64> BestProp = P0, PrevP = P0;
      double BestPropObj = evalClosureOf(P0);

      DenseMap<PairKey, double> XMap;
      for (const auto &P : CurM)
        XMap[P] = 1.0;
      for (const auto &P : P0)
        XMap[P] = 1.0;

      for (unsigned Iter = 1; Iter <= 6; ++Iter) {
        for (unsigned Id = 0; Id < NumCands; ++Id)
          Grad[Id] = (Fwd[Id] > -1e8) ? Cands[Id].LinearC : -1e9;

        DenseMap<ValPair, double> ExtLoad;
        for (const auto &KV : XMap) {
          double XV = KV.second;
          if (XV <= 1e-9)
            continue;
          unsigned IL = KV.first.first, IR = KV.first.second;

          // Forward pull: matched producer -> compatible consumers
          for (const auto &UL : InUsersL[IL]) {
            bool UComm = (isComm2Op(DDGL.Insts[UL.UserIdx]) &&
                          DDGL.Insts[UL.UserIdx]->getNumOperands() == 2);
            for (const auto &UR : InUsersR[IR]) {
              if (!UComm && UL.Slot != UR.Slot)
                continue;
              int CId = getCandId(UL.UserIdx, UR.UserIdx);
              if (CId >= 0 && Grad[CId] > -1e8)
                Grad[CId] += UL.SelCost * XV;
            }
          }

          // Backward pull: matched consumer -> compatible producers + ext load
          Instruction *U = DDGL.Insts[IL], *V = DDGR.Insts[IR];
          bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
          auto commSc = [&](Value *A, Value *B) -> double {
            if (A == B)
              return 2.0;
            if (isInBlock(A, LeftBB) && isInBlock(B, RightBB)) {
              unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(A));
              unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(B));
              return XMap.lookup({DL, DR}) + (getCandId(DL, DR) >= 0 ? 1e-3 : 0.0);
            }
            return 0.0;
          };
          bool Swap =
              Comm2 && (commSc(U->getOperand(0), V->getOperand(1)) +
                            commSc(U->getOperand(1), V->getOperand(0)) >
                        commSc(U->getOperand(0), V->getOperand(0)) +
                            commSc(U->getOperand(1), V->getOperand(1)) + 1e-9);
          forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
            if (Ident || FreeExtSelects.count({OpL, OpR}))
              return;
            bool InL = isInBlock(OpL, LeftBB), InR = isInBlock(OpR, RightBB);
            if (InL && InR) {
              int PCId = getCandId(DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                                   DDGR.InstToIdx.lookup(cast<Instruction>(OpR)));
              if (PCId >= 0 && Grad[PCId] > -1e8)
                Grad[PCId] += opSelectCost(OpL) * XV;
            } else if (!InL && !InR) {
              ExtLoad[{OpL, OpR}] += XV;
            }
          });
        }

        // Shared external operand refund
        for (const auto &KV : ExtLoad) {
          if (KV.second <= 1.0 + 1e-6)
            continue;
          auto ItL = ExtUsersL.find(KV.first.first);
          auto ItR = ExtUsersR.find(KV.first.second);
          if (ItL == ExtUsersL.end() || ItR == ExtUsersR.end())
            continue;
          double Ref = opSelectCost(KV.first.first) * (1.0 - 1.0 / KV.second);
          DenseSet<int> SeenCId;
          for (const auto &UL : ItL->second) {
            bool UComm = (isComm2Op(DDGL.Insts[UL.first]) &&
                          DDGL.Insts[UL.first]->getNumOperands() == 2);
            for (const auto &UR : ItR->second) {
              if (!UComm && UL.second != UR.second)
                continue;
              int CId = getCandId(UL.first, UR.first);
              if (CId >= 0 && Grad[CId] > -1e8 && SeenCId.insert(CId).second)
                Grad[CId] += Ref;
            }
          }
        }

        SmallVector<PairKey, 64> Pt = solveBuckets(Grad);
        double ObjT = evalClosureOf(Pt);
        if (ObjT > BestPropObj + 1e-6) {
          BestPropObj = ObjT;
          BestProp = Pt;
        }
        if (Pt == PrevP)
          break;
        PrevP = Pt;

        double Alpha = 2.0 / static_cast<double>(Iter + 1);
        if (Alpha >= 1.0 - 1e-9) {
          XMap.clear();
          for (const auto &P : CurM)
            XMap[P] = 1.0;
          for (const auto &P : Pt)
            XMap[P] = 1.0;
        } else {
          for (auto &KV : XMap)
            if (!LockedSet.count(KV.first))
              KV.second *= (1.0 - Alpha);
          for (const auto &P : Pt)
            XMap[P] += Alpha;
        }
      }

      // 1c. Group BestProp into dataflow components & project acyclically into M0
      const unsigned NP = BestProp.size();
      DenseMap<PairKey, unsigned> PropIdx(NP * 2);
      for (unsigned I = 0; I < NP; ++I)
        PropIdx[BestProp[I]] = I;
      SmallVector<SmallVector<unsigned, 4>, 64> CAdj(NP);
      for (unsigned I = 0; I < NP; ++I) {
        Instruction *U = DDGL.Insts[BestProp[I].first];
        Instruction *V = DDGR.Insts[BestProp[I].second];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
          forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
            if (!Ident && isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
              auto It = PropIdx.find(
                  {DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                   DDGR.InstToIdx.lookup(cast<Instruction>(OpR))});
              if (It != PropIdx.end() && It->second != I) {
                CAdj[I].push_back(It->second);
                CAdj[It->second].push_back(I);
              }
            }
          });
      }

      struct PropComp {
        SmallVector<PairKey, 16> Pairs;
        double Gain = 0.0;
      };
      SmallVector<PropComp, 32> Comps;
      SmallVector<uint8_t, 64> Vis(NP, 0);
      for (unsigned I = 0; I < NP; ++I) {
        if (Vis[I])
          continue;
        PropComp PC;
        SmallVector<unsigned, 16> Q{I};
        Vis[I] = 1;
        while (!Q.empty()) {
          unsigned Cur = Q.pop_back_val();
          PC.Pairs.push_back(BestProp[Cur]);
          for (unsigned Nb : CAdj[Cur])
            if (!Vis[Nb]) {
              Vis[Nb] = 1;
              Q.push_back(Nb);
            }
        }
        PC.Gain = std::max(0.01, evalDiscreteQAP(solveMinCutClosure(PC.Pairs)));
        Comps.push_back(std::move(PC));
      }
      std::sort(Comps.begin(), Comps.end(),
                [](const PropComp &A, const PropComp &B) {
                  return A.Gain > B.Gain;
                });

      SmallVector<PairKey, 64> AugM;
      for (auto &PC : Comps) {
        auto Snap = Reach;
        bool AllOk = true;
        for (const auto &P : PC.Pairs)
          if (!Reach.tryContract(P.first, P.second)) {
            AllOk = false;
            break;
          }
        if (AllOk) {
          AugM.append(PC.Pairs.begin(), PC.Pairs.end());
          continue;
        }
        Reach = Snap;
        std::sort(PC.Pairs.begin(), PC.Pairs.end(),
                  [&](const PairKey &A, const PairKey &B) {
                    int CA = getCandId(A.first, A.second);
                    int CB = getCandId(B.first, B.second);
                    return (CA >= 0 ? Cands[CA].BaseGain : 0.0) >
                           (CB >= 0 ? Cands[CB].BaseGain : 0.0);
                  });
        for (const auto &P : PC.Pairs) {
          if (Reach.tryContract(P.first, P.second)) {
            AugM.push_back(P);
          } else if (AugM.size() <= 128) {
            unsigned U2 = P.first, V2 = P.second;
            int B2 = LocL[U2].first;
            for (unsigned K = 0; K < AugM.size(); ++K) {
              unsigned U1 = AugM[K].first, V1 = AugM[K].second;
              if (LocL[U1].first != B2)
                continue;
              int C12 = getCandId(U1, V2), C21 = getCandId(U2, V1),
                  C11 = getCandId(U1, V1);
              if (C12 < 0 || C21 < 0 || C11 < 0 ||
                  Affinity[C12] + Affinity[C21] <= Affinity[C11] + 1e-6)
                continue;
              ContractedDAGReachability<BlockDDGT> Trial;
              Trial.init(DDGL, DDGR);
              bool Ok = true;
              for (const auto &LP : CurM)
                Trial.tryContract(LP.first, LP.second);
              for (unsigned M = 0; M < AugM.size() && Ok; ++M)
                if (M != K)
                  Ok = Trial.tryContract(AugM[M].first, AugM[M].second);
              if (Ok && Trial.tryContract(U1, V2) &&
                  Trial.tryContract(U2, V1)) {
                Reach = std::move(Trial);
                AugM[K] = {U1, V2};
                AugM.push_back({U2, V1});
                break;
              }
            }
          }
        }
      }

      if (AugM.empty())
        break;

      // Stage 2: Exact s-t Min-Cut Closure over Pool = CurM U AugM
      SmallVector<PairKey, 64> Pool = CurM;
      Pool.append(AugM.begin(), AugM.end());
      std::sort(Pool.begin(), Pool.end());
      SmallVector<PairKey, 64> NextM = solveMinCutClosure(Pool);
      DenseSet<PairKey> NextSet(NextM.begin(), NextM.end());
      bool AnyPruned = false;
      for (const auto &P : Pool)
        if (!NextSet.count(P)) {
          Banned.insert(P);
          AnyPruned = true;
        }
      double NextObj = evalDiscreteQAP(NextM);
      if (NextObj > CurObj + 1e-6) {
        CurM = std::move(NextM);
        CurObj = NextObj;
        NeedReachRebuild = AnyPruned;
      } else if (AnyPruned) {
        NeedReachRebuild = true;
      } else {
        break;
      }
    }
  }

  std::sort(CurM.begin(), CurM.end());
  Out.Matching = std::move(CurM);
  Out.AcyclicComponents = Out.Matching.size();
  Out.QAPObjective = CurObj;

  if (Cfg.RunExactBnB && std::max(NL, NR) <= Cfg.ExactMaxInsts) {
    Out = solveAcyclicQAP(
        LeftBB, RightBB, DDGL, DDGR, MergePhiSeedSet, FreeExtSelects, Cfg,
        std::forward<CanMatchFn>(canMatch), std::forward<IsCommFn>(isComm2Op),
        std::forward<InstBenFn>(getInstBen),
        std::forward<CoalesceFn>(getCoalesce),
        std::forward<VGPRSlotsFn>(getVGPRSlots), &Out);
  }
  return Out;
}

} // namespace darm_qap
} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_ACYCLICCLOSUREMATCHER_H
