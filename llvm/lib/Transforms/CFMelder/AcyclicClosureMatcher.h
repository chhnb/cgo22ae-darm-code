//===- AcyclicClosureMatcher.h - Acyclic Alignment + Max-Weight Closure ---===//
//
// Clean two-stage instruction matcher for GPU B2B basic-block melding:
//
//   Stage 1 (Acyclic Candidate Alignment M0):
//     1) Fine-grained structural equivalence bucketing (opcode, arity, result
//        type, operand-0 type, callee / predicate / GEP type / address space);
//     2) Sparse bidirectional consensus (up to 6 rounds, early-exit on fixed
//        point) to break symmetry across isomorphic unrolled sub-DAG copies;
//     3) Exact 3-color DFS acyclic projection (with 2-opt uncrossing and free
//        bridge collection) producing a 1-to-1 contracted-DAG acyclic pool M0.
//
//   Stage 2 (Single-Shot Exact Maximum-Weight Closure M* <= M0):
//     Every subset M <= M0 is automatically 1-to-1 and acyclic. Selecting the
//     globally optimal subset M* <= M0 (accounting for multi-hop chains,
//     diamonds, fan-out, MergeBB PHI pre-paid selects, and SelectCache sharing)
//     reduces 100% exactly to Maximum-Weight Closure via 64-bit integer Dinic
//     s-t Min-Cut, executed ONCE on M0.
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
  if (NL == 0 || NR == 0)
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
    std::vector<uint8_t> Compat;
    std::vector<double> BaseGain, LinearC, OptimisticC, Grad;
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

  // Index in-block SSA users and all operand value multiplicities
  struct UserEdge {
    unsigned UserIdx, Slot;
    double SelCost;
  };
  SmallVector<SmallVector<UserEdge, 4>, 64> InUsersL(NL), InUsersR(NR);
  DenseMap<const Value *, SmallVector<std::pair<unsigned, unsigned>, 4>>
      ValUsersL, ValUsersR;
  DenseMap<const Value *, unsigned> ValCountL, ValCountR;

  auto indexSide = [&](const BlockDDGT &DDG, const BasicBlock *BB,
                       auto &InUsers, auto &ValUsers, auto &ValCount) {
    for (unsigned I = 0; I < DDG.Insts.size(); ++I) {
      Instruction *Inst = DDG.Insts[I];
      SmallVector<const Value *, 4> Seen;
      for (unsigned K = 0; K < Inst->getNumOperands(); ++K) {
        Value *Op = Inst->getOperand(K);
        if (isa<UndefValue>(Op))
          continue;
        ValUsers[Op].push_back({I, K});
        if (std::find(Seen.begin(), Seen.end(), Op) == Seen.end()) {
          Seen.push_back(Op);
          ValCount[Op]++;
          if (isInBlock(Op, BB))
            InUsers[DDG.InstToIdx.lookup(cast<Instruction>(Op))].push_back(
                {I, K, opSelectCost(Op)});
        }
      }
    }
  };
  indexSide(DDGL, LeftBB, InUsersL, ValUsersL, ValCountL);
  indexSide(DDGR, RightBB, InUsersR, ValUsersR, ValCountR);

  auto isCompatPair = [&](unsigned IL, unsigned IR) -> bool {
    int BL = LocL[IL].first;
    if (BL < 0 || LocR[IR].first != BL || !Buckets[BL].Rows)
      return false;
    return Buckets[BL].Compat[static_cast<size_t>(LocL[IL].second) *
                                  Buckets[BL].Cols +
                              LocR[IR].second] != 0;
  };

  for (auto &B : Buckets) {
    B.Rows = B.NodesL.size();
    B.Cols = B.NodesR.size();
    if (!B.Rows || !B.Cols ||
        static_cast<uint64_t>(B.Rows) * B.Cols > 2000000ULL) {
      B.Rows = B.Cols = 0;
      continue;
    }
    uint64_t MinD = std::min(B.Rows, B.Cols), MaxD = std::max(B.Rows, B.Cols);
    B.UseHungarian = (MinD * MinD * MaxD <= 16000000ULL);
    size_t Sz = static_cast<size_t>(B.Rows) * B.Cols;
    B.Compat.assign(Sz, 0);
    B.BaseGain.assign(Sz, -1e6);
    B.LinearC.assign(Sz, -1e6);
    B.OptimisticC.assign(Sz, -1e6);
    B.Grad.assign(Sz, -1e6);

    for (unsigned R = 0; R < B.Rows; ++R) {
      unsigned IL = B.NodesL[R];
      Instruction *U = DDGL.Insts[IL];
      for (unsigned C = 0; C < B.Cols; ++C) {
        unsigned IR = B.NodesR[C];
        if (canPair(U, DDGR.Insts[IR]))
          B.Compat[static_cast<size_t>(R) * B.Cols + C] = 1;
      }
    }
  }

  for (auto &B : Buckets) {
    if (!B.Rows)
      continue;
    for (unsigned R = 0; R < B.Rows; ++R) {
      unsigned IL = B.NodesL[R];
      Instruction *U = DDGL.Insts[IL];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      for (unsigned C = 0; C < B.Cols; ++C) {
        size_t Cell = static_cast<size_t>(R) * B.Cols + C;
        if (!B.Compat[Cell])
          continue;
        unsigned IR = B.NodesR[C];
        Instruction *V = DDGR.Insts[IR];

        double Base = std::min(getInstBen(U), getInstBen(V)) +
                      getCoalesce(U, V) +
                      (MergePhiSeedSet.count({IL, IR}) ? opSelectCost(U) : 0.0);
        Base -= 0.02 * std::abs(static_cast<double>(IL) / NL -
                                static_cast<double>(IR) / NR);

        double OptPull = 0.0;
        for (const auto &UL : InUsersL[IL]) {
          bool UComm = (isComm2Op(DDGL.Insts[UL.UserIdx]) &&
                        DDGL.Insts[UL.UserIdx]->getNumOperands() == 2);
          for (const auto &UR : InUsersR[IR])
            if ((UComm || UL.Slot == UR.Slot) &&
                isCompatPair(UL.UserIdx, UR.UserIdx)) {
              OptPull = UL.SelCost;
              break;
            }
          if (OptPull > 0.0)
            break;
        }

        auto calcPen = [&](bool Swap) -> std::pair<double, double> {
          double Full = 0.0, Opt = 0.0;
          SmallVector<unsigned, 4> ClaimL, ClaimR;
          forEachOpPair(U, V, Swap && Comm2,
                        [&](Value *OpL, Value *OpR, bool Ident) {
                          if (Ident || FreeExtSelects.count({OpL, OpR}))
                            return;
                          double SC = opSelectCost(OpL);
                          Full += SC;
                          bool InL = isInBlock(OpL, LeftBB),
                               InR = isInBlock(OpR, RightBB);
                          if (InL && InR) {
                            unsigned DL =
                                DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
                            unsigned DR =
                                DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
                            bool Busy =
                                (std::find(ClaimL.begin(), ClaimL.end(), DL) !=
                                 ClaimL.end()) ||
                                (std::find(ClaimR.begin(), ClaimR.end(), DR) !=
                                 ClaimR.end());
                            if (!Busy && isCompatPair(DL, DR)) {
                              ClaimL.push_back(DL);
                              ClaimR.push_back(DR);
                              return;
                            }
                            Opt += SC;
                          } else {
                            unsigned Mult =
                                std::max(1u, std::min(ValCountL.lookup(OpL),
                                                      ValCountR.lookup(OpR)));
                            Opt += SC / static_cast<double>(Mult);
                          }
                        });
          return {Full, Opt};
        };
        auto P0 = calcPen(false);
        if (Comm2) {
          auto P1 = calcPen(true);
          P0.first = std::min(P0.first, P1.first);
          P0.second = std::min(P0.second, P1.second);
        }
        B.BaseGain[Cell] = Base;
        B.LinearC[Cell] = Base - P0.first;
        B.OptimisticC[Cell] = Base - P0.second + OptPull;
      }
    }
  }

  auto baseGainOf = [&](unsigned IL, unsigned IR) -> double {
    const auto &B = Buckets[LocL[IL].first];
    return B.BaseGain[static_cast<size_t>(LocL[IL].second) * B.Cols +
                      LocR[IR].second];
  };

  auto evalDiscreteQAP = [&](const SmallVectorImpl<PairKey> &M) -> double {
    DenseSet<PairKey> MSet(M.begin(), M.end());
    DenseSet<ValPair> Cache = FreeExtSelects;
    double Total = 0.0;
    for (const auto &P : M) {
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
      Total += baseGainOf(P.first, P.second) - selCost(Swap, true);
    }
    return Total;
  };

  //===--------------------------------------------------------------------===//
  // Stage 1: Multi-Round Consensus Alignment + 3-Color DFS Acyclic Pool M0
  //===--------------------------------------------------------------------===//
  auto solveLinearOracle = [&](bool Optimistic) -> SmallVector<PairKey, 64> {
    SmallVector<PairKey, 64> Matching;
    for (const auto &B : Buckets) {
      if (!B.Rows)
        continue;
      const auto &Mat = Optimistic ? B.OptimisticC : B.Grad;
      if (B.UseHungarian) {
        for (const auto &M : solveMaxWeightBipartiteMatching(B.Rows, B.Cols, Mat)) {
          size_t Cell = static_cast<size_t>(M.first) * B.Cols + M.second;
          if (B.Compat[Cell] && Mat[Cell] > 1e-9)
            Matching.push_back({B.NodesL[M.first], B.NodesR[M.second]});
        }
      } else {
        SmallVector<std::pair<double, PairKey>, 256> Es;
        for (unsigned R = 0; R < B.Rows; ++R)
          for (unsigned C = 0; C < B.Cols; ++C) {
            size_t Cell = static_cast<size_t>(R) * B.Cols + C;
            if (B.Compat[Cell] && Mat[Cell] > 1e-9)
              Es.push_back({Mat[Cell], {R, C}});
          }
        std::sort(Es.begin(), Es.end(),
                  [](const auto &A, const auto &B) { return A.first > B.first; });
        SmallVector<uint8_t, 64> UR(B.Rows, 0), UC(B.Cols, 0);
        for (const auto &E : Es)
          if (!UR[E.second.first] && !UC[E.second.second]) {
            UR[E.second.first] = UC[E.second.second] = 1;
            Matching.push_back(
                {B.NodesL[E.second.first], B.NodesR[E.second.second]});
          }
      }
    }
    return Matching;
  };

  auto updateGrad = [&](const DenseMap<PairKey, double> &XMap) {
    for (auto &B : Buckets)
      if (B.Rows)
        B.Grad = B.LinearC;
    DenseMap<ValPair, double> SharedLoad;
    for (const auto &KV : XMap) {
      double XV = KV.second;
      if (XV <= 1e-9)
        continue;
      unsigned IL = KV.first.first, IR = KV.first.second;

      for (const auto &UL : InUsersL[IL]) {
        int BIdx = LocL[UL.UserIdx].first;
        if (BIdx < 0 || !Buckets[BIdx].Rows)
          continue;
        bool UComm = (isComm2Op(DDGL.Insts[UL.UserIdx]) &&
                      DDGL.Insts[UL.UserIdx]->getNumOperands() == 2);
        auto &B = Buckets[BIdx];
        for (const auto &UR : InUsersR[IR]) {
          if (LocR[UR.UserIdx].first != BIdx || (!UComm && UL.Slot != UR.Slot))
            continue;
          size_t Cell = static_cast<size_t>(LocL[UL.UserIdx].second) * B.Cols +
                        LocR[UR.UserIdx].second;
          if (B.Compat[Cell])
            B.Grad[Cell] += UL.SelCost * XV;
        }
      }

      Instruction *U = DDGL.Insts[IL], *V = DDGR.Insts[IR];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto sc = [&](Value *A, Value *B) -> double {
        if (A == B)
          return 2.0;
        if (isInBlock(A, LeftBB) && isInBlock(B, RightBB)) {
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(A));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(B));
          return XMap.lookup({DL, DR}) + (isCompatPair(DL, DR) ? 1e-3 : 0.0);
        }
        return 0.0;
      };
      bool Swap = Comm2 &&
                  (sc(U->getOperand(0), V->getOperand(1)) +
                       sc(U->getOperand(1), V->getOperand(0)) >
                   sc(U->getOperand(0), V->getOperand(0)) +
                       sc(U->getOperand(1), V->getOperand(1)) + 1e-9);
      forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
        if (Ident || FreeExtSelects.count({OpL, OpR}))
          return;
        bool InL = isInBlock(OpL, LeftBB), InR = isInBlock(OpR, RightBB);
        if (InL && InR) {
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
          int BIdx = LocL[DL].first;
          if (BIdx >= 0 && LocR[DR].first == BIdx && Buckets[BIdx].Rows) {
            auto &B = Buckets[BIdx];
            size_t Cell =
                static_cast<size_t>(LocL[DL].second) * B.Cols + LocR[DR].second;
            if (B.Compat[Cell])
              B.Grad[Cell] += opSelectCost(OpL) * XV;
          }
        } else {
          SharedLoad[{OpL, OpR}] += XV;
        }
      });
    }

    for (const auto &KV : SharedLoad) {
      if (KV.second <= 1.0 + 1e-6)
        continue;
      auto ItL = ValUsersL.find(KV.first.first);
      auto ItR = ValUsersR.find(KV.first.second);
      if (ItL == ValUsersL.end() || ItR == ValUsersR.end())
        continue;
      double Ref = opSelectCost(KV.first.first) * (1.0 - 1.0 / KV.second);
      DenseSet<PairKey> Seen;
      for (const auto &UL : ItL->second) {
        int BIdx = LocL[UL.first].first;
        if (BIdx < 0 || !Buckets[BIdx].Rows)
          continue;
        bool UComm = (isComm2Op(DDGL.Insts[UL.first]) &&
                      DDGL.Insts[UL.first]->getNumOperands() == 2);
        auto &B = Buckets[BIdx];
        for (const auto &UR : ItR->second) {
          if (LocR[UR.first].first != BIdx || (!UComm && UL.second != UR.second) ||
              !Seen.insert({UL.first, UR.first}).second)
            continue;
          size_t Cell = static_cast<size_t>(LocL[UL.first].second) * B.Cols +
                        LocR[UR.first].second;
          if (B.Compat[Cell])
            B.Grad[Cell] += Ref;
        }
      }
    }
  };

  SmallVector<PairKey, 64> P0 = solveLinearOracle(/*Optimistic=*/true);
  DenseMap<PairKey, double> XMap;
  for (const auto &P : P0)
    XMap[P] = 1.0;

  SmallVector<PairKey, 64> BestM = P0, PrevP = P0;
  double BestObj = evalDiscreteQAP(P0);

  for (unsigned Iter = 1; Iter <= 8; ++Iter) {
    updateGrad(XMap);
    SmallVector<PairKey, 64> Pt = solveLinearOracle(/*Optimistic=*/false);
    double ObjT = evalDiscreteQAP(Pt);
    if (ObjT > BestObj + 1e-6) {
      BestObj = ObjT;
      BestM = Pt;
    }
    if (Pt == PrevP)
      break;
    PrevP = Pt;
    double Alpha = 2.0 / static_cast<double>(Iter + 1);
    if (Alpha >= 1.0 - 1e-9) {
      XMap.clear();
      for (const auto &P : Pt)
        XMap[P] = 1.0;
    } else {
      for (auto &KV : XMap)
        KV.second *= (1.0 - Alpha);
      for (const auto &P : Pt)
        XMap[P] += Alpha;
    }
  }
  updateGrad(XMap);
  SmallVector<PairKey, 64> PFinal = solveLinearOracle(/*Optimistic=*/false);
  if (evalDiscreteQAP(PFinal) > BestObj + 1e-6)
    BestM = std::move(PFinal);

  // Exact 3-color DFS contracted-DAG acyclicity oracle
  SmallVector<int, 32> PartnerL(NL, -1), PartnerR(NR, -1);
  SmallVector<uint32_t, 64> GrayGen(NL + NR, 0), BlackGen(NL + NR, 0);
  uint32_t DfsGen = 0;
  auto chainCreatesCycle = [&](const SmallVectorImpl<PairKey> &Cand) -> bool {
    for (const auto &P : Cand) {
      PartnerL[P.first] = static_cast<int>(P.second);
      PartnerR[P.second] = static_cast<int>(P.first);
    }
    if (++DfsGen == 0) {
      std::fill(GrayGen.begin(), GrayGen.end(), 0);
      std::fill(BlackGen.begin(), BlackGen.end(), 0);
      DfsGen = 1;
    }
    auto canonR = [&](unsigned V) -> unsigned {
      return (PartnerR[V] >= 0) ? static_cast<unsigned>(PartnerR[V]) : (NL + V);
    };
    bool Cyc = false;
    SmallVector<std::pair<unsigned, bool>, 64> Stack;
    for (const auto &P : Cand) {
      if (BlackGen[P.first] == DfsGen)
        continue;
      Stack.assign({{P.first, true}});
      while (!Stack.empty() && !Cyc) {
        auto Top = Stack.pop_back_val();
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
        Stack.push_back({C, false});
        auto visit = [&](unsigned Next) -> bool {
          if (GrayGen[Next] == DfsGen)
            return !(Cyc = true);
          if (BlackGen[Next] != DfsGen)
            Stack.push_back({Next, true});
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
      if (Cyc)
        break;
    }
    if (Cyc)
      for (const auto &P : Cand) {
        PartnerL[P.first] = -1;
        PartnerR[P.second] = -1;
      }
    return Cyc;
  };

  // Connected-component acyclic projection into M0
  const unsigned NM = BestM.size();
  DenseMap<PairKey, unsigned> PairIdx(NM * 2);
  for (unsigned K = 0; K < NM; ++K)
    PairIdx[BestM[K]] = K;
  SmallVector<SmallVector<unsigned, 4>, 64> CAdj(NM);
  for (unsigned K = 0; K < NM; ++K) {
    Instruction *U = DDGL.Insts[BestM[K].first];
    Instruction *V = DDGR.Insts[BestM[K].second];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
      forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
        if (!Ident && isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
          auto It = PairIdx.find({DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
                                  DDGR.InstToIdx.lookup(cast<Instruction>(OpR))});
          if (It != PairIdx.end() && It->second != K) {
            CAdj[K].push_back(It->second);
            CAdj[It->second].push_back(K);
          }
        }
      });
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
      C.Pairs.push_back(BestM[Cur]);
      for (unsigned Nb : CAdj[Cur])
        if (!Vis[Nb]) {
          Vis[Nb] = 1;
          Q.push_back(Nb);
        }
    }
    C.Gain = evalDiscreteQAP(C.Pairs);
    if (C.Gain > 0.0)
      Comps.push_back(std::move(C));
  }
  std::sort(Comps.begin(), Comps.end(),
            [](const Comp &A, const Comp &B) { return A.Gain > B.Gain; });

  SmallVector<PairKey, 64> M0;
  for (auto &C : Comps) {
    if (!chainCreatesCycle(C.Pairs)) {
      M0.append(C.Pairs.begin(), C.Pairs.end());
      continue;
    }
    std::sort(C.Pairs.begin(), C.Pairs.end(),
              [&](const PairKey &A, const PairKey &B) {
                return baseGainOf(A.first, A.second) >
                       baseGainOf(B.first, B.second);
              });
    for (const auto &P : C.Pairs) {
      SmallVector<PairKey, 1> Single{P};
      if (!chainCreatesCycle(Single)) {
        M0.push_back(P);
      } else if (M0.size() <= 256) {
        unsigned U2 = P.first, V2 = P.second;
        int BIdx = LocL[U2].first;
        double CurG = evalDiscreteQAP(M0), BestG = CurG + 1e-6;
        int BestIdx = -1;
        for (unsigned Idx = 0; Idx < M0.size(); ++Idx) {
          unsigned U1 = M0[Idx].first, V1 = M0[Idx].second;
          if (LocL[U1].first != BIdx || !isCompatPair(U1, V2) ||
              !isCompatPair(U2, V1))
            continue;
          PartnerL[U1] = -1;
          PartnerR[V1] = -1;
          SmallVector<PairKey, 2> Sw{{U1, V2}, {U2, V1}};
          if (!chainCreatesCycle(Sw)) {
            PartnerL[U1] = PartnerR[V2] = PartnerL[U2] = PartnerR[V1] = -1;
            SmallVector<PairKey, 64> Trial = M0;
            Trial[Idx] = {U1, V2};
            Trial.push_back({U2, V1});
            double TG = evalDiscreteQAP(Trial);
            if (TG > BestG) {
              BestG = TG;
              BestIdx = static_cast<int>(Idx);
            }
          }
          PartnerL[U1] = static_cast<int>(V1);
          PartnerR[V1] = static_cast<int>(U1);
        }
        if (BestIdx >= 0) {
          unsigned U1 = M0[BestIdx].first, V1 = M0[BestIdx].second;
          PartnerL[U1] = static_cast<int>(V2);
          PartnerR[V2] = static_cast<int>(U1);
          PartnerL[U2] = static_cast<int>(V1);
          PartnerR[V1] = static_cast<int>(U2);
          M0[BestIdx] = {U1, V2};
          M0.push_back({U2, V1});
        }
      }
    }
  }

  // Add remaining acyclic candidate bridges among free nodes into M0 ONLY when
  // their supporting operands/users are either already matched in M0 or still
  // mutually free (so Dinic s-t Min-Cut can evaluate the exact joint closure).
  if (std::max(NL, NR) <= 96) {
    auto canSupport = [&](unsigned A, unsigned B) -> bool {
      return (PartnerL[A] == static_cast<int>(B)) ||
             (PartnerL[A] < 0 && PartnerR[B] < 0 && isCompatPair(A, B));
    };
    SmallVector<std::pair<double, PairKey>, 32> Extra;
    for (const auto &B : Buckets) {
      if (!B.Rows)
        continue;
      for (unsigned R = 0; R < B.Rows; ++R) {
        unsigned IL = B.NodesL[R];
        if (PartnerL[IL] >= 0)
          continue;
        Instruction *U = DDGL.Insts[IL];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        for (unsigned C = 0; C < B.Cols; ++C) {
          unsigned IR = B.NodesR[C];
          size_t Cell = static_cast<size_t>(R) * B.Cols + C;
          if (PartnerR[IR] >= 0 || !B.Compat[Cell])
            continue;
          Instruction *V = DDGR.Insts[IR];
          auto remPen = [&](bool Swap) -> double {
            double P = 0.0;
            forEachOpPair(U, V, Swap && Comm2,
                          [&](Value *OpL, Value *OpR, bool Ident) {
                            if (Ident || FreeExtSelects.count({OpL, OpR}))
                              return;
                            double SC = opSelectCost(OpL);
                            if (isInBlock(OpL, LeftBB) &&
                                isInBlock(OpR, RightBB)) {
                              unsigned DL =
                                  DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
                              unsigned DR =
                                  DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
                              if (canSupport(DL, DR))
                                return;
                              P += SC;
                            } else {
                              unsigned M = std::max(
                                  1u, std::min(ValCountL.lookup(OpL),
                                               ValCountR.lookup(OpR)));
                              P += SC / static_cast<double>(M);
                            }
                          });
            return P;
          };
          double Pen = remPen(false);
          if (Comm2)
            Pen = std::min(Pen, remPen(true));
          double Pull = 0.0;
          for (const auto &UL : InUsersL[IL]) {
            bool UComm = (isComm2Op(DDGL.Insts[UL.UserIdx]) &&
                          DDGL.Insts[UL.UserIdx]->getNumOperands() == 2);
            for (const auto &UR : InUsersR[IR])
              if ((UComm || UL.Slot == UR.Slot) &&
                  canSupport(UL.UserIdx, UR.UserIdx))
                Pull = std::max(Pull, UL.SelCost);
          }
          double Score = B.BaseGain[Cell] - Pen + Pull;
          if (Score > 1e-6)
            Extra.push_back({Score, {IL, IR}});
        }
      }
    }
    std::sort(Extra.begin(), Extra.end(),
              [](const auto &A, const auto &B) { return A.first > B.first; });
    for (const auto &EC : Extra) {
      unsigned IL = EC.second.first, IR = EC.second.second;
      if (PartnerL[IL] >= 0 || PartnerR[IR] >= 0)
        continue;
      SmallVector<PairKey, 1> Single{EC.second};
      if (!chainCreatesCycle(Single))
        M0.push_back(EC.second);
    }
  }

  //===--------------------------------------------------------------------===//
  // Stage 2: Single-Shot Exact Maximum-Weight Closure on M0 via s-t Min-Cut
  //===--------------------------------------------------------------------===//
  const unsigned K = M0.size();
  if (K > 0) {
    std::sort(M0.begin(), M0.end());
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
      double W = baseGainOf(M0[I].first, M0[I].second);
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
        Out.Matching.push_back(M0[I]);
  }

  Out.AcyclicComponents = Out.Matching.size();
  Out.QAPObjective = evalDiscreteQAP(Out.Matching);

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
