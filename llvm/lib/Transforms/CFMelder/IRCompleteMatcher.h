//===- IRCompleteMatcher.h - LLVM-IR-Informed Complete Acyclic Matcher ----===//
//
// Builds a complete, optimality-certified instruction matcher on top of LLVM IR
// static semantics and Skew-Symmetric QPBO Network Flow:
//
//   1. LLVM IR Exact Static Cost & Congruence Model:
//      - Exact AMDGPU literal-constant v_cndmask materialization cost;
//      - Zero-select SSA Common-Subexpression (GVN twin) hoisting bonus;
//      - Non-speculatable side-effect Barrier-Epoch alignment.
//
//   2. Sound Optimistic Domain Filtering & Multi-Channel Alignment Windows:
//      - Retains 100% of candidates with OptUB(u, v) > 0 on blocks <= 128;
//      - Uses 3-band (Head + Tail + Proportional) windows on giant unrolled IR.
//
//   3. Exact Dual-Orientation Commutative Nodes in G_{2V}:
//      - Splits non-trivial 2-operand commutative pairs into mutually-exclusive
//        (Swap=false, Swap=true) nodes with exact quadratic relay capacities.
//
//   4. Roof-Duality Certificate + Topological MRV Conflict-Pruned Branch&Cut:
//      - Certifies global optimality in 0 B&B nodes whenever QPBO closes the
//        Roof-Duality gap on the complete candidate set;
//      - Otherwise resolves remaining undecided/cyclic micro-kernels via
//        producer-first MRV Branch-and-Cut with fractional cost-splitting UBs
//        and 64-bit 2-cycle conflict bitsets.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_IRCOMPLETEMATCHER_H
#define LLVM_TRANSFORMS_CFMELDER_IRCOMPLETEMATCHER_H

#include "QPBOMatcher.h"
#include "llvm/ADT/APFloat.h"
#include <chrono>
#include <functional>

namespace llvm {
namespace darm_qap {

struct IRCompleteConfig {
  double CostSelectUnit = 1.0;
  double CostSpecFactor = 0.25;
  bool EnableIRCost = true;
  bool IsNVPTX = false;
  unsigned CompleteMaxInsts = 128;
  unsigned CompleteNodeBudget = 80000;
  bool RunExactBnB = false;
  unsigned ExactMaxInsts = 64;
  unsigned ExactNodeBudget = 100000;
  bool AuditExact = false;
};

struct IRCompleteStats {
  unsigned TotalPairs = 0;
  unsigned CertifiedRoof = 0;
  unsigned CertifiedBnB = 0;
  unsigned HeuristicLarge = 0;
  unsigned BnBImproved = 0;
  uint64_t TotalBnBNodes = 0;
};

inline bool isAMDGPUInlineConstVal(const Value *V) {
  if (auto *CI = dyn_cast<ConstantInt>(V)) {
    if (CI->getBitWidth() <= 64) {
      int64_t SVal = CI->getSExtValue();
      return SVal >= -16 && SVal <= 64;
    }
    return false;
  }
  if (auto *CFP = dyn_cast<ConstantFP>(V)) {
    if (CFP->isZero())
      return true;
    const APFloat &APF = CFP->getValueAPF();
    if (APF.isNaN() || APF.isInfinity())
      return false;
    double D = 0.0;
    if (CFP->getType()->isFloatTy())
      D = static_cast<double>(APF.convertToFloat());
    else if (CFP->getType()->isDoubleTy())
      D = APF.convertToDouble();
    else
      return false;
    double A = std::abs(D);
    return A == 0.5 || A == 1.0 || A == 2.0 || A == 4.0;
  }
  return isa<ConstantPointerNull>(V);
}

template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename VGPRSlotsFn,
          typename CanSpecFn>
AcyclicQAPResult solveIRCompleteMatching(
    const BasicBlock *LeftBB, const BasicBlock *RightBB, const BlockDDGT &DDGL,
    const BlockDDGT &DDGR, const DenseSet<PairKey> &MergePhiSeedSet,
    const DenseSet<ValPair> &FreeExtSelects, const IRCompleteConfig &Cfg,
    CanMatchFn &&canMatch, IsCommFn &&isComm2Op, InstBenFn &&getInstBen,
    CoalesceFn &&getCoalesce, VGPRSlotsFn &&getVGPRSlots,
    CanSpecFn &&canSpeculate, IRCompleteStats *OutStats = nullptr) {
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
    if (Cfg.EnableIRCost && !Cfg.IsNVPTX) {
      bool CL = isa<Constant>(OpL), CR = isa<Constant>(OpR);
      if (CL && CR && !isAMDGPUInlineConstVal(OpL) &&
          !isAMDGPUInlineConstVal(OpR))
        Unit += 0.75 * Cfg.CostSelectUnit;
    }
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

  auto isExactSSATwin = [&](const Instruction *U,
                            const Instruction *V) -> bool {
    unsigned NumOps = U->getNumOperands();
    if (NumOps == 0 || !canSpeculate(U) || !canSpeculate(V))
      return false;
    auto eqAt = [&](bool Swap) -> bool {
      for (unsigned K = 0; K < NumOps; ++K)
        if (U->getOperand(K) != V->getOperand(Swap ? (1 - K) : K))
          return false;
      return true;
    };
    if (eqAt(false))
      return true;
    return (isComm2Op(U) && NumOps == 2) ? eqAt(true) : false;
  };

  auto baseGainOfPair = [&](unsigned IL, unsigned IR) -> double {
    Instruction *U = DDGL.Insts[IL], *V = DDGR.Insts[IR];
    double InstB = std::min(getInstBen(U), getInstBen(V));
    double Base = InstB + getCoalesce(U, V) +
                  (MergePhiSeedSet.count({IL, IR}) ? baseSelectCost(U) : 0.0);
    Base -= 0.02 * std::abs(static_cast<double>(IL) / NL -
                            static_cast<double>(IR) / NR);
    if (Cfg.EnableIRCost && isExactSSATwin(U, V))
      Base += Cfg.CostSpecFactor * InstB;
    return Base;
  };

  auto evalLegacyQAP = [&](const SmallVectorImpl<PairKey> &Mat) -> double {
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
                        C += baseSelectCost(OpL);
                      });
        return C;
      };
      bool Swap = Comm2 && (selCost(true, false) + 1e-9 < selCost(false, false));
      double LegBase =
          std::min(getInstBen(U), getInstBen(V)) + getCoalesce(U, V) +
          (MergePhiSeedSet.count(P) ? baseSelectCost(U) : 0.0) -
          0.02 * std::abs(static_cast<double>(P.first) / NL -
                          static_cast<double>(P.second) / NR);
      Total += LegBase - selCost(Swap, true);
    }
    return Total;
  };

  auto evalModelQAP = [&](const SmallVectorImpl<PairKey> &Mat) -> double {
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
                        C += pairSelectCost(OpL, OpR);
                      });
        return C;
      };
      bool Swap = Comm2 && (selCost(true, false) + 1e-9 < selCost(false, false));
      Total += baseGainOfPair(P.first, P.second) - selCost(Swap, true);
    }
    return Total;
  };

  auto finishWithOracle = [&]() -> AcyclicQAPResult {
    Out.AcyclicComponents = Out.Matching.size();
    Out.QAPObjective = evalLegacyQAP(Out.Matching);
    if (Cfg.RunExactBnB && std::max(NL, NR) <= Cfg.ExactMaxInsts) {
      AcyclicQAPConfig LegacyCfg;
      LegacyCfg.CostSelectUnit = Cfg.CostSelectUnit;
      LegacyCfg.RunExactBnB = true;
      LegacyCfg.ExactMaxInsts = Cfg.ExactMaxInsts;
      LegacyCfg.ExactNodeBudget = Cfg.ExactNodeBudget;
      LegacyCfg.AuditExact = Cfg.AuditExact;
      Out = solveAcyclicQAP(
          LeftBB, RightBB, DDGL, DDGR, MergePhiSeedSet, FreeExtSelects,
          LegacyCfg, std::forward<CanMatchFn>(canMatch),
          std::forward<IsCommFn>(isComm2Op),
          std::forward<InstBenFn>(getInstBen),
          std::forward<CoalesceFn>(getCoalesce),
          std::forward<VGPRSlotsFn>(getVGPRSlots), &Out);
    }
    return Out;
  };

  //===--------------------------------------------------------------------===//
  // 1. Exact Equivalence Buckets + Complete / 3-Band Candidate Generation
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

  DenseMap<const Value *, unsigned> ExtCountL, ExtCountR, AllUseL, AllUseR;
  auto countOps = [&](const BlockDDGT &DDG, const BasicBlock *BB, auto &ExtCnt,
                      auto &AllCnt) {
    for (Instruction *Inst : DDG.Insts) {
      SmallVector<const Value *, 4> Seen;
      for (Value *Op : Inst->operands())
        if (!isa<UndefValue>(Op) &&
            std::find(Seen.begin(), Seen.end(), Op) == Seen.end()) {
          Seen.push_back(Op);
          AllCnt[Op]++;
          if (!isInBlock(Op, BB))
            ExtCnt[Op]++;
        }
    }
  };
  countOps(DDGL, LeftBB, ExtCountL, AllUseL);
  countOps(DDGR, RightBB, ExtCountR, AllUseR);

  struct RawCand {
    unsigned IL, IR, BIdx, Row, Col;
    double BaseGain;
  };
  std::vector<RawCand> RawCands;
  DenseMap<PairKey, int> LargeCandMap;
  const bool IsCompleteRegime = (std::max(NL, NR) <= Cfg.CompleteMaxInsts);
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
    const bool UseDense =
        IsCompleteRegime || (static_cast<uint64_t>(B.Rows) * B.Cols <= 2048ULL);
    if (UseDense)
      B.DenseIdx.assign(static_cast<size_t>(B.Rows) * B.Cols, -1);

    for (unsigned R = 0; R < B.Rows; ++R) {
      unsigned IL = B.NodesL[R];
      Instruction *U = DDGL.Insts[IL];
      for (unsigned C = 0; C < B.Cols; ++C) {
        unsigned IR = B.NodesR[C];
        if (!UseDense) {
          int64_t PropDiff = std::abs(static_cast<int64_t>(R) * B.Cols -
                                      static_cast<int64_t>(C) * B.Rows);
          int64_t HeadDiff =
              std::abs(static_cast<int64_t>(R) - static_cast<int64_t>(C));
          int64_t TailDiff = std::abs(
              (static_cast<int64_t>(B.Rows) - 1 - static_cast<int64_t>(R)) -
              (static_cast<int64_t>(B.Cols) - 1 - static_cast<int64_t>(C)));
          bool InBand = (PropDiff <= DiagWin * std::max(B.Rows, B.Cols)) ||
                        (HeadDiff <= DiagWin) || (TailDiff <= DiagWin);
          if (!InBand && !MergePhiSeedSet.count({IL, IR}))
            continue;
        }
        if (!canPair(U, DDGR.Insts[IR]))
          continue;
        RawCands.push_back({IL, IR, BIdx, R, C, baseGainOfPair(IL, IR)});
      }
    }
  }

  if (RawCands.empty()) {
    if (OutStats)
      OutStats->CertifiedRoof++;
    return finishWithOracle();
  }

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

  //===--------------------------------------------------------------------===//
  // 2. Sound Optimistic Domain Filter OptUB(u, v) (Zero False Pruning!)
  //===--------------------------------------------------------------------===//
  const unsigned NumRaw = RawCands.size();
  DenseMap<ValPair, unsigned> RawOpFreq;
  DenseSet<PairKey> HasCompatConsumer;
  for (unsigned Id = 0; Id < NumRaw; ++Id) {
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    DenseSet<ValPair> PairSeen;
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
      forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
        if (Ident)
          return;
        if (PairSeen.insert({OpL, OpR}).second)
          RawOpFreq[{OpL, OpR}]++;
        if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
          if (getRawId(DL, DR) >= 0)
            HasCompatConsumer.insert({DL, DR});
        }
      });
  }

  std::vector<double> OptUB(NumRaw, -1e9);
  SmallVector<unsigned, 128> SoundIds;
  SmallVector<unsigned, 64> SoundDegL(NL, 0), SoundDegR(NR, 0);
  unsigned MaxSoundDeg = 0;

  for (unsigned Id = 0; Id < NumRaw; ++Id) {
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    double MinUnavoidable = 1e18;
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
      double Unav = 0.0;
      forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
        if (Ident || FreeExtSelects.count({OpL, OpR}))
          return;
        if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
          if (getRawId(DL, DR) >= 0)
            return;
        }
        if (RawOpFreq.lookup({OpL, OpR}) <= 1)
          Unav += pairSelectCost(OpL, OpR);
      });
      MinUnavoidable = std::min(MinUnavoidable, Unav);
    }
    double MaxDown =
        HasCompatConsumer.count({RC.IL, RC.IR}) ? baseSelectCost(U) : 0.0;
    OptUB[Id] = RC.BaseGain + MaxDown - MinUnavoidable;
    if (OptUB[Id] > 1e-9) {
      SoundIds.push_back(Id);
      MaxSoundDeg =
          std::max({MaxSoundDeg, ++SoundDegL[RC.IL], ++SoundDegR[RC.IR]});
    }
  }

  if (SoundIds.empty()) {
    if (OutStats)
      OutStats->CertifiedRoof++;
    return finishWithOracle();
  }

  //===--------------------------------------------------------------------===//
  // 3. Product-DAG Walk + Two-Flow Sparsification + Dual-Orientation QPBO
  //===--------------------------------------------------------------------===//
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
      double SC = pairSelectCost(OpL, OpR);
      double BaseSC = baseSelectCost(OpL);
      if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR)) {
        Bonus += isa<Constant>(OpL) ? 0.15 * BaseSC : 0.45 * BaseSC;
        continue;
      }
      if (std::find(Seen.begin(), Seen.end(), ValPair{OpL, OpR}) !=
          Seen.end()) {
        Bonus += 0.20 * BaseSC;
        continue;
      }
      Seen.push_back({OpL, OpR});
      if (FreeExtSelects.count({OpL, OpR})) {
        Bonus += 0.30 * BaseSC;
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
          if (PId >= 0 && OptUB[PId] > 1e-9 && FwdVal[PId] > -1e8) {
            ClaimL.push_back(DL);
            ClaimR.push_back(DR);
            double Up = std::min(SC, std::max(0.0, FwdVal[PId] + SC));
            Pen += (SC - Up);
            const double PropW = 0.45 / std::max(1u, NumOps);
            Bonus +=
                PropW * (std::max(0.0, FwdVal[PId] + SC) + UpTreeBonus[PId]);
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

  for (unsigned Id : SoundIds) {
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL];
    double B0 = 0.0, BestPen = evalRawOrient(RC, false, B0, nullptr), BestB = B0;
    if (isComm2Op(U) && U->getNumOperands() == 2) {
      double B1 = 0.0, P1 = evalRawOrient(RC, true, B1, nullptr);
      if (P1 < BestPen - 1e-9 ||
          (std::abs(P1 - BestPen) <= 1e-9 && B1 > BestB)) {
        BestPen = P1;
        BestB = B1;
      }
    }
    FwdVal[Id] = RC.BaseGain - BestPen;
    UpTreeBonus[Id] =
        BestB + (MergePhiSeedSet.count({RC.IL, RC.IR}) ? 1.5 : 0.0);
  }

  for (int SIdx = static_cast<int>(SoundIds.size()) - 1; SIdx >= 0; --SIdx) {
    unsigned Id = SoundIds[SIdx];
    const auto &RC = RawCands[Id];
    Instruction *U = DDGL.Insts[RC.IL];
    double Down = std::min(baseSelectCost(U), MaxDownVal[Id]);
    double Viability = FwdVal[Id] + Down;
    if (Viability > -0.05)
      RankScore[Id] = Viability + UpTreeBonus[Id] + DownTreeBonus[Id];
    bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
    for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
      double DummyB = 0.0;
      SmallVector<ProdRef, 4> Prods;
      double G =
          (RC.BaseGain - evalRawOrient(RC, O == 1, DummyB, &Prods)) + Down;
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
          int To, Rev, Cap;
          int64_t Cost;
          int RawId;
        };
        const int Src0 = 0, Snk0 = static_cast<int>(1 + NL0 + NR0);
        const int VTot = Snk0 + 1;
        std::vector<SmallVector<MCEdge, 8>> G(VTot);
        auto addMC = [&](int U, int V, int Cap, int64_t Cost, int RId) {
          G[U].push_back({V, static_cast<int>(G[V].size()), Cap, Cost, RId});
          G[V].push_back({U, static_cast<int>(G[U].size()) - 1, 0, -Cost, -1});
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
              0,
              Shift - static_cast<int64_t>(std::llround(A.Weight * 10000.0)));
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
          Dist[Src0] = 0;
          Touched.push_back(Src0);
          PQ.push({0, Src0});
          while (!PQ.empty()) {
            auto Top = PQ.top();
            PQ.pop();
            int64_t D = Top.first;
            int U = Top.second;
            if (D != Dist[U])
              continue;
            if (U == Snk0)
              break;
            Settled.push_back(U);
            for (int EI = 0; EI < static_cast<int>(G[U].size()); ++EI) {
              const MCEdge &E = G[U][EI];
              if (E.Cap <= 0)
                continue;
              int64_t ND = D + E.Cost + Pot[U] - Pot[E.To];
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
          if (Dist[Snk0] >= INF64) {
            for (int U : Touched)
              Dist[U] = INF64;
            break;
          }
          int64_t DStar = Dist[Snk0];
          if (DStar + Pot[Snk0] - Pot[Src0] >= Shift) {
            for (int U : Touched)
              Dist[U] = INF64;
            break;
          }
          for (int U : Settled)
            Pot[U] += Dist[U] - DStar;
          for (int V = Snk0; V != Src0; V = PrevU[V]) {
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
              OutRawIds.push_back(static_cast<unsigned>(E.RawId));
      };

  // Precompute 64-bit DDG reachability bitsets when NL, NR <= 1024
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

  const bool UseCompleteSoundInQPBO =
      IsCompleteRegime && (MaxSoundDeg <= 2) && (SoundIds.size() <= 128);

  SmallVector<unsigned, 128> ChosenRawIds;
  if (UseCompleteSoundInQPBO) {
    ChosenRawIds.assign(SoundIds.begin(), SoundIds.end());
  } else {
    SmallVector<SmallVector<unsigned, 32>, 24> BucketSound(Buckets.size());
    for (unsigned Id : SoundIds)
      BucketSound[RawCands[Id].BIdx].push_back(Id);

    SmallVector<unsigned, 128> M1Ids;
    for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
      const auto &B = Buckets[BIdx];
      if (!B.Rows || !B.Cols || BucketSound[BIdx].empty())
        continue;
      SmallVector<SparseWeightedArc, 64> Arcs;
      for (unsigned Id : BucketSound[BIdx]) {
        const auto &RC = RawCands[Id];
        double W = RankScore[Id];
        if (W > 1e-4)
          Arcs.push_back({RC.Row, RC.Col, Id, W});
      }
      solveSparseMinCostMatching(B.Rows, B.Cols, Arcs, M1Ids);
    }

    // Damped multi-hop sparse matching propagation: on asymmetric/unrolled
    // blocks (e.g. 365x37), 6 passes with Iter-1 full reset (Alpha=1.0) and
    // uncapped multi-user backward pull snap entire multi-hop subtrees into a
    // single unrolled iteration.
    const bool MultiHopRefine =
        (std::min(NL, NR) <= 128) &&
        (SoundIds.size() > 64 || std::max(NL, NR) > 2 * std::min(NL, NR));
    const unsigned NumRefinePasses = MultiHopRefine ? 6u : 1u;

    DenseMap<PairKey, double> XWeight;
    for (unsigned Id : M1Ids)
      XWeight[{RawCands[Id].IL, RawCands[Id].IR}] = 1.0;

    std::vector<double> FlowRefined(NumRaw, -1e9);
    SmallVector<unsigned, 128> M1StarIds, MPrevIds;
    double BestPassQAP = -1e18;
    SmallVector<unsigned, 128> BestPassIds;

    for (unsigned Pass = 0; Pass < NumRefinePasses; ++Pass) {
      DenseMap<ValPair, double> ExtLoad;
      DenseMap<PairKey, double> DownSav;
      for (const auto &KV : XWeight) {
        double XVal = KV.second;
        if (XVal <= 1e-4)
          continue;
        unsigned UL = KV.first.first, VR = KV.first.second;
        Instruction *U = DDGL.Insts[UL], *V = DDGR.Insts[VR];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        auto orientScore = [&](bool Swap) -> double {
          double S = 0.0;
          forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
            if (Ident) {
              S += 2.0;
              return;
            }
            if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
              unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
              unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
              S += XWeight.lookup({DL, DR});
            }
          });
          return S;
        };
        bool BestSwap =
            Comm2 && (orientScore(true) > orientScore(false) + 1e-6);
        unsigned NumO = (!MultiHopRefine && Comm2) ? 2u : 1u;
        for (unsigned O = 0; O < NumO; ++O) {
          bool Sw = (!MultiHopRefine && Comm2) ? (O == 1) : BestSwap;
          forEachOpPair(U, V, Sw, [&](Value *OpL, Value *OpR, bool Ident) {
            if (Ident)
              return;
            if (!isInBlock(OpL, LeftBB) && !isInBlock(OpR, RightBB))
              ExtLoad[{OpL, OpR}] += XVal;
            if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
              unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
              unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
              DownSav[{DL, DR}] += baseSelectCost(OpL) * XVal;
            }
          });
        }
      }

      for (unsigned Id : SoundIds) {
        const auto &RC = RawCands[Id];
        Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        double BestPen = 1e18;
        for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
          double P = 0.0;
          forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
            if (Ident || FreeExtSelects.count({OpL, OpR}))
              return;
            double SC = pairSelectCost(OpL, OpR);
            bool InL = isInBlock(OpL, LeftBB), InR = isInBlock(OpR, RightBB);
            if (InL && InR) {
              unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
              unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
              double XPar = std::min(1.0, XWeight.lookup({DL, DR}));
              P += SC * (1.0 - XPar);
            } else if (!InL && !InR) {
              double Mult = std::max(1.0, ExtLoad.lookup({OpL, OpR}));
              P += SC / Mult;
            } else {
              P += SC;
            }
          });
          BestPen = std::min(BestPen, P);
        }
        // Uncapped multi-user pull during intermediate tree-alignment passes so
        // shared roots (e.g. 3 consumers in one unrolled iteration) dominate!
        double RawDS = DownSav.lookup({RC.IL, RC.IR});
        double DS = (MultiHopRefine && Pass + 1 < NumRefinePasses)
                        ? RawDS
                        : std::min(baseSelectCost(U), RawDS);
        FlowRefined[Id] = RC.BaseGain + DS - BestPen;
      }

      double RankW = MultiHopRefine ? 0.0 : 0.35;
      SmallVector<unsigned, 128> CurIds;
      for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
        const auto &B = Buckets[BIdx];
        if (!B.Rows || !B.Cols || BucketSound[BIdx].empty())
          continue;
        SmallVector<SparseWeightedArc, 64> Arcs1;
        for (unsigned Id : BucketSound[BIdx]) {
          const auto &RC = RawCands[Id];
          double W = FlowRefined[Id] + RankW * std::max(0.0, RankScore[Id]);
          if (W > 1e-4)
            Arcs1.push_back({RC.Row, RC.Col, Id, W});
        }
        solveSparseMinCostMatching(B.Rows, B.Cols, Arcs1, CurIds);
      }

      if (MultiHopRefine && !CurIds.empty()) {
        SmallVector<PairKey, 64> CandPairs;
        for (unsigned Id : CurIds)
          CandPairs.push_back({RawCands[Id].IL, RawCands[Id].IR});
        std::sort(CandPairs.begin(), CandPairs.end());
        double Q = evalModelQAP(CandPairs);
        if (Q > BestPassQAP + 1e-6) {
          BestPassQAP = Q;
          MPrevIds = BestPassIds;
          BestPassIds = CurIds;
        }
      }

      if (Pass + 1 < NumRefinePasses) {
        double Alpha = 2.0 / static_cast<double>(Pass + 2);
        if (Alpha >= 1.0 - 1e-9) {
          XWeight.clear();
          for (unsigned Id : CurIds)
            XWeight[{RawCands[Id].IL, RawCands[Id].IR}] = 1.0;
        } else {
          for (auto &KV : XWeight)
            KV.second *= (1.0 - Alpha);
          for (unsigned Id : CurIds)
            XWeight[{RawCands[Id].IL, RawCands[Id].IR}] += Alpha;
        }
      } else {
        M1StarIds = (MultiHopRefine && !BestPassIds.empty())
                        ? std::move(BestPassIds)
                        : std::move(CurIds);
      }
    }

    SmallVector<unsigned, 128> M2Ids;
    std::vector<uint8_t> InM1Star(NumRaw, 0);
    for (unsigned Id : M1StarIds)
      InM1Star[Id] = 1;
    const bool RunDisjointM2 = (std::min(NL, NR) <= 256);
    if (RunDisjointM2) {
      for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
        const auto &B = Buckets[BIdx];
        if (!B.Rows || !B.Cols || BucketSound[BIdx].empty())
          continue;
        SmallVector<SparseWeightedArc, 64> Arcs2;
        for (unsigned Id : BucketSound[BIdx]) {
          if (InM1Star[Id] || (RankScore[Id] <= 0.0 && FlowRefined[Id] <= 0.0))
            continue;
          const auto &RC = RawCands[Id];
          double W = MultiHopRefine
                         ? (0.75 * std::max(0.0, FlowRefined[Id]) +
                            0.25 * std::max(0.0, RankScore[Id]))
                         : (0.50 * std::max(0.0, FlowRefined[Id]) +
                            0.50 * std::max(0.0, RankScore[Id]));
          if (W > 1e-4)
            Arcs2.push_back({RC.Row, RC.Col, Id, W});
        }
        solveSparseMinCostMatching(B.Rows, B.Cols, Arcs2, M2Ids);
      }
    }

    DenseSet<unsigned> AddedRaw;
    SmallVector<unsigned, 64> PairDegL(NL, 0), PairDegR(NR, 0);
    auto tryPushRaw = [&](unsigned Id, bool EnforceDeg2) {
      const auto &RC = RawCands[Id];
      if (AddedRaw.count(Id))
        return;
      if (EnforceDeg2 && (PairDegL[RC.IL] >= 2 || PairDegR[RC.IR] >= 2))
        return;
      AddedRaw.insert(Id);
      ChosenRawIds.push_back(Id);
      PairDegL[RC.IL]++;
      PairDegR[RC.IR]++;
    };
    for (unsigned Id : M1StarIds)
      tryPushRaw(Id, false);
    for (unsigned Id : M2Ids)
      tryPushRaw(Id, false);
    for (unsigned Id : MPrevIds)
      tryPushRaw(Id, true);
    if (!MultiHopRefine)
      for (unsigned Id : M1Ids)
        tryPushRaw(Id, true);
    for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx)
      if (Buckets[BIdx].Rows <= 2 && Buckets[BIdx].Cols <= 2)
        for (unsigned Id : BucketSound[BIdx])
          tryPushRaw(Id, true);
    for (unsigned I = 0; I < ChosenRawIds.size(); ++I) {
      const auto &RC = RawCands[ChosenRawIds[I]];
      Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O)
        forEachOpPair(U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
          if (Ident || !isInBlock(OpL, LeftBB) || !isInBlock(OpR, RightBB))
            return;
          unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
          unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
          int PId = getRawId(DL, DR);
          if (PId >= 0 && OptUB[PId] > 1e-9)
            tryPushRaw(static_cast<unsigned>(PId), true);
        });
    }
  }

  // Phase 3 Primal: K_3-free Degree-<=2 QPBO for near-100% 1st-flow integrality
  struct PrimalCand {
    unsigned IL, IR;
    double BaseGain, Rank;
  };
  SmallVector<PrimalCand, 128> PCands;
  DenseMap<PairKey, unsigned> PCandIdx;
  for (unsigned RawId : ChosenRawIds) {
    const auto &RC = RawCands[RawId];
    if (PCandIdx.count({RC.IL, RC.IR}))
      continue;
    double R = std::max(OptUB[RawId], RankScore[RawId]);
    PCandIdx[{RC.IL, RC.IR}] = PCands.size();
    PCands.push_back({RC.IL, RC.IR, RC.BaseGain, R});
  }

  const unsigned K = PCands.size();
  if (K > 0) {
    constexpr double HALF_SCALE = 100000.0;
    constexpr int64_t INF_CAP = 100000000000LL;
    auto toHalfCap = [](double W) -> int64_t {
      return static_cast<int64_t>(std::llround(W * HALF_SCALE));
    };
    auto posN = [](unsigned I) -> int { return 2 + static_cast<int>(2 * I); };
    auto negN = [](unsigned I) -> int { return 3 + static_cast<int>(2 * I); };

    QPBODinicFlow Flow(K);
    const int Src = 0, Snk = 1;

    SmallVector<SmallVector<unsigned, 6>, 64> ByL(NL), ByR(NR);
    for (unsigned I = 0; I < K; ++I) {
      ByL[PCands[I].IL].push_back(I);
      ByR[PCands[I].IR].push_back(I);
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

    if (HasReachBits && K <= 600) {
      for (unsigned I = 0; I < K; ++I) {
        unsigned UI = PCands[I].IL, VI = PCands[I].IR;
        for (unsigned J = I + 1; J < K; ++J) {
          unsigned UJ = PCands[J].IL, VJ = PCands[J].IR;
          if (UI == UJ || VI == VJ)
            continue;
          if (pairs2Cycle(UI, VI, UJ, VJ))
            addConflict(I, J);
        }
      }
    }

    DenseMap<ValPair, unsigned> CandOpFreq;
    for (unsigned I = 0; I < K; ++I) {
      Instruction *U = DDGL.Insts[PCands[I].IL], *V = DDGR.Insts[PCands[I].IR];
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
      double W = PCands[I].BaseGain;
      int64_t HCap = toHalfCap(std::abs(W));
      if (W >= 0.0)
        Flow.addSymEdge(Src, posN(I), HCap);
      else
        Flow.addSymEdge(posN(I), Snk, HCap);

      Instruction *U = DDGL.Insts[PCands[I].IL], *V = DDGR.Insts[PCands[I].IR];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto orientScore = [&](bool Swap) -> double {
        double S = 0.0;
        SmallVector<unsigned, 4> CL, CR;
        forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
          double SC = pairSelectCost(OpL, OpR);
          double BaseSC = baseSelectCost(OpL);
          if (Ident || FreeExtSelects.count({OpL, OpR})) {
            S += BaseSC;
            return;
          }
          if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
            unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
            unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
            auto It = PCandIdx.find({DL, DR});
            if (It != PCandIdx.end() &&
                std::find(CL.begin(), CL.end(), DL) == CL.end() &&
                std::find(CR.begin(), CR.end(), DR) == CR.end()) {
              CL.push_back(DL);
              CR.push_back(DR);
              double PosR = std::max(0.0, PCands[It->second].Rank);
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
          ValMap[{OpL, OpR}] = {pairSelectCost(OpL, OpR), {I}};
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
        auto It =
            PCandIdx.find({DDGL.InstToIdx.lookup(cast<Instruction>(VP.first)),
                           DDGR.InstToIdx.lookup(cast<Instruction>(VP.second))});
        if (It != PCandIdx.end())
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

    Flow.maxFlow(Src, Snk);
    Flow.symmetrizeResidual();
    SmallVector<int8_t, 128> Val;
    Flow.extractQPBOPersistencies(Src, Snk, K, Val);

    auto hasConflictPair = [&](unsigned A, unsigned B) -> bool {
      if (A == B || PCands[A].IL == PCands[B].IL ||
          PCands[A].IR == PCands[B].IR)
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
          if (Val[I] == -1 && PCands[I].Rank > BestR) {
            BestR = PCands[I].Rank;
            Pivot = static_cast<int>(I);
          }
        if (Pivot < 0)
          break;
        int64_t ProbeInf = INF_CAP << (ProbeStep + 1);
        QPBODinicFlow Probe1 = Flow;
        Probe1.addSymEdge(Src, posN(Pivot), ProbeInf);
        int64_t Delta1 = Probe1.maxFlow(Src, Snk);

        QPBODinicFlow Probe0 = Flow;
        Probe0.addSymEdge(posN(Pivot), Snk, ProbeInf);
        int64_t Delta0 = Probe0.maxFlow(Src, Snk);

        bool PickOne =
            (Delta1 < Delta0) || (Delta1 == Delta0 && PCands[Pivot].Rank > 0.0);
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
        return (std::abs(PCands[A].Rank - PCands[B].Rank) > 1e-9)
                   ? (PCands[A].Rank > PCands[B].Rank)
                   : (A < B);
      });
      for (unsigned Idx : Undec) {
        if (PCands[Idx].Rank <= 0.0) {
          Val[Idx] = 0;
          continue;
        }
        bool Clash = false;
        for (unsigned J : ByL[PCands[Idx].IL])
          if (Val[J] == 1)
            Clash = true;
        for (unsigned J : ByR[PCands[Idx].IR])
          if (Val[J] == 1)
            Clash = true;
        if (!Clash)
          for (unsigned J = 0; J < K && !Clash; ++J)
            if (Val[J] == 1 && hasConflictPair(Idx, J))
              Clash = true;
        Val[Idx] = Clash ? 0 : 1;
      }
    }

    SmallVector<unsigned, 64> SelIdx;
    for (unsigned I = 0; I < K; ++I)
      if (Val[I] == 1)
        SelIdx.push_back(I);
    std::sort(SelIdx.begin(), SelIdx.end(), [&](unsigned A, unsigned B) {
      return PCands[A].Rank > PCands[B].Rank;
    });

    SmallVector<int, 32> PartnerL(NL, -1), PartnerR(NR, -1);
    SmallVector<uint32_t, 64> GrayGen(NL + NR, 0), BlackGen(NL + NR, 0);
    uint32_t DfsGen = 0;
    auto isContractedAcyclic = [&]() -> bool {
      if (++DfsGen == 0) {
        std::fill(GrayGen.begin(), GrayGen.end(), 0);
        std::fill(BlackGen.begin(), BlackGen.end(), 0);
        DfsGen = 1;
      }
      auto canonR = [&](unsigned V) -> unsigned {
        return (PartnerR[V] >= 0) ? static_cast<unsigned>(PartnerR[V])
                                  : (NL + V);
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

    auto createsCycle = [&](unsigned UL, unsigned VR) -> bool {
      if (PartnerL[UL] >= 0 || PartnerR[VR] >= 0)
        return true;
      PartnerL[UL] = static_cast<int>(VR);
      PartnerR[VR] = static_cast<int>(UL);
      bool Ok = isContractedAcyclic();
      if (!Ok) {
        PartnerL[UL] = -1;
        PartnerR[VR] = -1;
      }
      return !Ok;
    };

    SmallVector<PairKey, 64> M0, UniqueSel;
    for (unsigned Idx : SelIdx) {
      unsigned UL = PCands[Idx].IL, VR = PCands[Idx].IR;
      if (PartnerL[UL] < 0 && PartnerR[VR] < 0) {
        PartnerL[UL] = static_cast<int>(VR);
        PartnerR[VR] = static_cast<int>(UL);
        UniqueSel.push_back({UL, VR});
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

    // Topological recovery of free candidates unlocked by commutative swap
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
            P += pairSelectCost(OpL, OpR);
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
          unsigned VR = PCands[CIdx].IR;
          if (PartnerR[VR] >= 0)
            continue;
          Instruction *U = DDGL.Insts[UL], *V = DDGR.Insts[VR];
          bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
          double BestPen = 1e18;
          for (unsigned O = 0; O < (Comm2 ? 2u : 1u); ++O) {
            double P = 0.0;
            forEachOpPair(
                U, V, O == 1, [&](Value *OpL, Value *OpR, bool Ident) {
                  if (Ident || NeededByM0.count({OpL, OpR}))
                    return;
                  if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB)) {
                    unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
                    unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
                    if (PartnerL[DL] == static_cast<int>(DR))
                      return;
                  }
                  P += pairSelectCost(OpL, OpR);
                });
            BestPen = std::min(BestPen, P);
          }
          double DownSav = NeededByM0.count({U, V}) ? baseSelectCost(U) : 0.0;
          double Net = PCands[CIdx].BaseGain + DownSav - BestPen;
          if (Net > BestGain + 1e-9 ||
              (std::abs(Net - BestGain) <= 1e-9 && BestCand >= 0 &&
               PCands[CIdx].Rank > PCands[BestCand].Rank)) {
            BestGain = Net;
            BestCand = static_cast<int>(CIdx);
          }
        }
        if (BestCand >= 0) {
          unsigned VR = PCands[BestCand].IR;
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
            double SC = pairSelectCost(OpL, OpR);
            if (Ident || FreeExtSelects.count({OpL, OpR}))
              S += SC;
            else if (isInBlock(OpL, LeftBB) && isInBlock(OpR, RightBB) &&
                     MIdx.count(
                         {DDGL.InstToIdx.lookup(cast<Instruction>(OpL)),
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
            PValMap[{OpL, OpR}] = {pairSelectCost(OpL, OpR), {I}};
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
          auto It =
              MIdx.find({DDGL.InstToIdx.lookup(cast<Instruction>(VP.first)),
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
  }

  double BestModelObj = std::max(0.0, evalModelQAP(Out.Matching));
  if (BestModelObj <= 0.0)
    Out.Matching.clear();

  //===--------------------------------------------------------------------===//
  // 4. Complete Dual-Orientation Roof-Duality Certificate + Zero-Alloc BnB
  //===--------------------------------------------------------------------===//
  if (!IsCompleteRegime || Cfg.CompleteNodeBudget == 0) {
    if (OutStats)
      OutStats->HeuristicLarge++;
    return finishWithOracle();
  }

  // Exact global Roof-Duality UB over ALL SoundIds with Dual-Orientation Nodes:
  // In doubled G_{2V}, each symmetric edge pair contributes 2*HC when cut, so
  // FullRoofUB = (2*FPos - 2*FOff - FCut) / (2.0 * HSCALE).
  if (SoundIds.size() <= 300) {
    struct DualCandNode {
      unsigned IL, IR;
      bool Swap;
      double BaseGain, Rank;
    };
    SmallVector<DualCandNode, 128> FCands;
    DenseMap<PairKey, SmallVector<unsigned, 2>> FProd;
    for (unsigned RawId : SoundIds) {
      const auto &RC = RawCands[RawId];
      Instruction *U = DDGL.Insts[RC.IL], *V = DDGR.Insts[RC.IR];
      bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
      auto sc = [&](bool Swap) -> double {
        double C = 0.0;
        forEachOpPair(U, V, Swap, [&](Value *OpL, Value *OpR, bool Ident) {
          if (!Ident && !FreeExtSelects.count({OpL, OpR}))
            C += pairSelectCost(OpL, OpR);
        });
        return C;
      };
      if (!Comm2 || U->getOperand(0) == U->getOperand(1) ||
          V->getOperand(0) == V->getOperand(1) || sc(false) <= 1e-9) {
        FProd[{RC.IL, RC.IR}].push_back(FCands.size());
        FCands.push_back({RC.IL, RC.IR, false, RC.BaseGain, 0.0});
      } else if (sc(true) <= 1e-9) {
        FProd[{RC.IL, RC.IR}].push_back(FCands.size());
        FCands.push_back({RC.IL, RC.IR, true, RC.BaseGain, 0.0});
      } else {
        FProd[{RC.IL, RC.IR}].push_back(FCands.size());
        FCands.push_back({RC.IL, RC.IR, false, RC.BaseGain, 0.0});
        FProd[{RC.IL, RC.IR}].push_back(FCands.size());
        FCands.push_back({RC.IL, RC.IR, true, RC.BaseGain, 0.0});
      }
    }
    const unsigned FK = FCands.size();
    if (FK <= 500) {
      constexpr double HSCALE = 1000000.0;
      constexpr int64_t ICAP = 1000000000000LL;
      auto toCeilHC = [](double W) {
        return static_cast<int64_t>(std::ceil(W * HSCALE));
      };
      auto toFloorHC = [](double W) {
        return static_cast<int64_t>(std::floor(W * HSCALE));
      };
      auto pN = [](unsigned I) { return 2 + static_cast<int>(2 * I); };
      auto nN = [](unsigned I) { return 3 + static_cast<int>(2 * I); };
      QPBODinicFlow FFlow(FK);
      int64_t FPos = 0;
      SmallVector<SmallVector<unsigned, 6>, 64> FByL(NL), FByR(NR);
      for (unsigned I = 0; I < FK; ++I) {
        FByL[FCands[I].IL].push_back(I);
        FByR[FCands[I].IR].push_back(I);
      }
      DenseSet<PairKey> FConf;
      auto addFC = [&](unsigned A, unsigned B) {
        if (A == B)
          return;
        if (A > B)
          std::swap(A, B);
        if (FConf.insert({A, B}).second)
          FFlow.addSymEdge(pN(A), nN(B), ICAP);
      };
      for (unsigned IL = 0; IL < NL; ++IL)
        for (unsigned A = 0; A < FByL[IL].size(); ++A)
          for (unsigned B = A + 1; B < FByL[IL].size(); ++B)
            addFC(FByL[IL][A], FByL[IL][B]);
      for (unsigned IR = 0; IR < NR; ++IR)
        for (unsigned A = 0; A < FByR[IR].size(); ++A)
          for (unsigned B = A + 1; B < FByR[IR].size(); ++B)
            addFC(FByR[IR][A], FByR[IR][B]);
      if (HasReachBits)
        for (unsigned I = 0; I < FK; ++I)
          for (unsigned J = I + 1; J < FK; ++J)
            if (FCands[I].IL != FCands[J].IL && FCands[I].IR != FCands[J].IR &&
                pairs2Cycle(FCands[I].IL, FCands[I].IR, FCands[J].IL,
                            FCands[J].IR))
              addFC(I, J);
      struct FVG {
        double Cost = 0.0;
        SmallVector<unsigned, 4> Users;
      };
      DenseMap<ValPair, FVG> FVMap;
      SmallVector<ValPair, 128> FVOrd;
      for (unsigned I = 0; I < FK; ++I) {
        if (FCands[I].BaseGain >= 0.0) {
          int64_t HC = toCeilHC(FCands[I].BaseGain);
          FFlow.addSymEdge(0, pN(I), HC);
          FPos += HC;
        } else {
          int64_t HC = toFloorHC(-FCands[I].BaseGain);
          FFlow.addSymEdge(pN(I), 1, HC);
        }
        forEachOpPair(DDGL.Insts[FCands[I].IL], DDGR.Insts[FCands[I].IR],
                      FCands[I].Swap, [&](Value *OpL, Value *OpR, bool Ident) {
                        if (Ident || FreeExtSelects.count({OpL, OpR}))
                          return;
                        auto It = FVMap.find({OpL, OpR});
                        if (It == FVMap.end()) {
                          FVOrd.push_back({OpL, OpR});
                          FVMap[{OpL, OpR}] = {pairSelectCost(OpL, OpR), {I}};
                        } else {
                          It->second.Users.push_back(I);
                        }
                      });
      }
      for (const ValPair &VP : FVOrd) {
        const auto &VG = FVMap[VP];
        int64_t HC = toFloorHC(VG.Cost);
        if (HC <= 0)
          continue;
        const SmallVector<unsigned, 2> *Pr = nullptr;
        if (isInBlock(VP.first, LeftBB) && isInBlock(VP.second, RightBB)) {
          auto It =
              FProd.find({DDGL.InstToIdx.lookup(cast<Instruction>(VP.first)),
                          DDGR.InstToIdx.lookup(cast<Instruction>(VP.second))});
          if (It != FProd.end() && !It->second.empty())
            Pr = &It->second;
        }
        if (!Pr) {
          auto Z = FFlow.addDualNodePair();
          FFlow.addSymEdge(Z.first, 1, HC);
          for (unsigned U0 : VG.Users)
            FFlow.addSymEdge(pN(U0), Z.first, ICAP);
        } else if (Pr->size() == 1) {
          unsigned P0 = (*Pr)[0];
          if (VG.Users.size() == 1) {
            if (VG.Users[0] != P0)
              FFlow.addSymEdge(pN(VG.Users[0]), pN(P0), HC);
          } else {
            auto Z = FFlow.addDualNodePair();
            FFlow.addSymEdge(Z.first, pN(P0), HC);
            for (unsigned U0 : VG.Users)
              if (U0 != P0)
                FFlow.addSymEdge(pN(U0), Z.first, ICAP);
          }
        } else {
          unsigned P0 = (*Pr)[0], P1 = (*Pr)[1];
          if (VG.Users.size() == 1) {
            unsigned U0 = VG.Users[0];
            if (U0 != P0 && U0 != P1) {
              FFlow.addSymEdge(0, pN(U0), HC);
              FPos += HC;
              FFlow.addSymEdge(pN(U0), pN(P0), HC);
              FFlow.addSymEdge(pN(U0), pN(P1), HC);
            }
          } else {
            auto Z = FFlow.addDualNodePair();
            FFlow.addSymEdge(0, Z.first, HC);
            FPos += HC;
            FFlow.addSymEdge(Z.first, pN(P0), HC);
            FFlow.addSymEdge(Z.first, pN(P1), HC);
            for (unsigned U0 : VG.Users)
              if (U0 != P0 && U0 != P1)
                FFlow.addSymEdge(pN(U0), Z.first, ICAP);
          }
        }
      }
      int64_t FCut = FFlow.maxFlow(0, 1);
      double FullRoofUB =
          static_cast<double>(2 * FPos - FCut) / (2.0 * HSCALE);
      if (FullRoofUB > BestModelObj + 1e-5) {
        FFlow.symmetrizeResidual();
        SmallVector<int8_t, 128> FVal;
        FFlow.extractQPBOPersistencies(0, 1, FK, FVal);
        SmallVector<unsigned, 64> FSel;
        for (unsigned I = 0; I < FK; ++I)
          if (FVal[I] == 1)
            FSel.push_back(I);
        std::sort(FSel.begin(), FSel.end(), [&](unsigned A, unsigned B) {
          return FCands[A].BaseGain > FCands[B].BaseGain;
        });
        SmallVector<int, 32> FPL(NL, -1), FPR(NR, -1);
        SmallVector<PairKey, 64> FM0;
        for (unsigned I : FSel) {
          unsigned UL = FCands[I].IL, VR = FCands[I].IR;
          if (FPL[UL] < 0 && FPR[VR] < 0) {
            bool Cyc = false;
            if (HasReachBits)
              for (const auto &P : FM0)
                if (pairs2Cycle(UL, VR, P.first, P.second)) {
                  Cyc = true;
                  break;
                }
            if (!Cyc) {
              FPL[UL] = static_cast<int>(VR);
              FPR[VR] = static_cast<int>(UL);
              FM0.push_back({UL, VR});
            }
          }
        }
        if (!FM0.empty()) {
          // Verify whole-DAG acyclicity of FM0
          SmallVector<uint8_t, 64> Col(NL + NR, 0);
          auto canon = [&](unsigned V) -> unsigned {
            return (FPR[V] >= 0) ? static_cast<unsigned>(FPR[V]) : (NL + V);
          };
          std::function<bool(unsigned)> hasCyc = [&](unsigned C) -> bool {
            Col[C] = 1;
            if (C < NL) {
              for (unsigned S : DDGL.Succs[C])
                if (Col[S] == 1 || (Col[S] == 0 && hasCyc(S)))
                  return true;
              if (FPL[C] >= 0)
                for (unsigned S : DDGR.Succs[static_cast<unsigned>(FPL[C])]) {
                  unsigned N = canon(S);
                  if (Col[N] == 1 || (Col[N] == 0 && hasCyc(N)))
                    return true;
                }
            } else {
              for (unsigned S : DDGR.Succs[C - NL]) {
                unsigned N = canon(S);
                if (Col[N] == 1 || (Col[N] == 0 && hasCyc(N)))
                  return true;
              }
            }
            Col[C] = 2;
            return false;
          };
          bool Ok = true;
          for (unsigned R = 0; R < NL + NR && Ok; ++R) {
            if (R >= NL && FPR[R - NL] >= 0)
              continue;
            if (Col[R] == 0 && hasCyc(R))
              Ok = false;
          }
          if (Ok) {
            std::sort(FM0.begin(), FM0.end());
            double FObj = evalModelQAP(FM0);
            if (FObj > BestModelObj + 1e-6) {
              BestModelObj = FObj;
              Out.Matching = std::move(FM0);
            }
          }
        }
      }
      if (FullRoofUB <= BestModelObj + 1e-5) {
        if (OutStats)
          OutStats->CertifiedRoof++;
        return finishWithOracle();
      }
    }
  }

  // Build SoundCands per row/bucket over the COMPLETE OptUB > 0 domain
  SmallVector<SmallVector<unsigned, 8>, 64> SoundByL(NL);
  for (unsigned Id : SoundIds)
    SoundByL[RawCands[Id].IL].push_back(Id);

  SmallVector<uint8_t, 64> DecidedL(NL, 0), UsedR(NR, 0);
  SmallVector<int, 64> CurMatchL(NL, -1), IncumbentL(NL, -1);
  for (const auto &P : Out.Matching)
    IncumbentL[P.first] = static_cast<int>(P.second);
  for (unsigned IL = 0; IL < NL; ++IL)
    if (SoundByL[IL].empty())
      DecidedL[IL] = 1;

  SmallVector<int, 64> AcycPL(NL, -1), AcycPR(NR, -1);
  SmallVector<uint32_t, 128> BGray(NL + NR, 0), BBlack(NL + NR, 0);
  uint32_t BGen = 0;
  auto bnbCreatesCycle = [&](unsigned UL, unsigned VR) -> bool {
    if (AcycPL[UL] >= 0 || AcycPR[VR] >= 0)
      return true;
    AcycPL[UL] = static_cast<int>(VR);
    AcycPR[VR] = static_cast<int>(UL);
    if (++BGen == 0) {
      std::fill(BGray.begin(), BGray.end(), 0);
      std::fill(BBlack.begin(), BBlack.end(), 0);
      BGen = 1;
    }
    auto canonR = [&](unsigned V) -> unsigned {
      return (AcycPR[V] >= 0) ? static_cast<unsigned>(AcycPR[V]) : (NL + V);
    };
    bool Cyc = false;
    SmallVector<std::pair<unsigned, bool>, 64> Stk{{UL, true}};
    while (!Stk.empty() && !Cyc) {
      auto Top = Stk.pop_back_val();
      unsigned C = Top.first;
      if (!Top.second) {
        BGray[C] = 0;
        BBlack[C] = BGen;
        continue;
      }
      if (BBlack[C] == BGen)
        continue;
      if (BGray[C] == BGen) {
        Cyc = true;
        break;
      }
      BGray[C] = BGen;
      Stk.push_back({C, false});
      auto visit = [&](unsigned Next) -> bool {
        if (BGray[Next] == BGen)
          return !(Cyc = true);
        if (BBlack[Next] != BGen)
          Stk.push_back({Next, true});
        return true;
      };
      if (C < NL) {
        for (unsigned S : DDGL.Succs[C])
          if (!visit(S))
            break;
        if (!Cyc && AcycPL[C] >= 0)
          for (unsigned S : DDGR.Succs[static_cast<unsigned>(AcycPL[C])])
            if (!visit(canonR(S)))
              break;
      } else {
        for (unsigned S : DDGR.Succs[C - NL])
          if (!visit(canonR(S)))
            break;
      }
    }
    if (Cyc) {
      AcycPL[UL] = -1;
      AcycPR[VR] = -1;
    }
    return Cyc;
  };

  auto isDefUnmatched = [&](const Value *OpL, const Value *OpR) -> bool {
    if (!isInBlock(OpL, LeftBB) || !isInBlock(OpR, RightBB))
      return true;
    unsigned DL = DDGL.InstToIdx.lookup(cast<Instruction>(OpL));
    unsigned DR = DDGR.InstToIdx.lookup(cast<Instruction>(OpR));
    if (DecidedL[DL])
      return CurMatchL[DL] != static_cast<int>(DR);
    if (UsedR[DR])
      return true;
    int RId = getRawId(DL, DR);
    return RId < 0 || OptUB[RId] <= 1e-9;
  };

  auto maxPairShare = [&](const Value *OpL, const Value *OpR) -> unsigned {
    return std::max(1u, std::min(AllUseL.lookup(OpL), AllUseR.lookup(OpR)));
  };

  struct BnBNodeInfo {
    double UB = 0.0;
    int BranchL = -1;
    SmallVector<std::pair<double, unsigned>, 12> BranchCands;
  };

  SmallVector<PairKey, 32> ActiveMatched;
  auto evalNodeUB = [&]() -> BnBNodeInfo {
    BnBNodeInfo Res;
    ActiveMatched.clear();
    for (unsigned IL = 0; IL < NL; ++IL)
      if (DecidedL[IL] && CurMatchL[IL] >= 0)
        ActiveMatched.push_back({IL, static_cast<unsigned>(CurMatchL[IL])});

    DenseSet<ValPair> PaidSel = FreeExtSelects;
    double DecidedB = 0.0;
    for (unsigned Pass = 0; Pass < 2; ++Pass) {
      for (const auto &P : ActiveMatched) {
        Instruction *U = DDGL.Insts[P.first], *V = DDGR.Insts[P.second];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        if ((Pass == 0 && Comm2) || (Pass == 1 && !Comm2))
          continue;
        DecidedB += RawCands[getRawId(P.first, P.second)].BaseGain;
        auto evalO = [&](bool Swap, SmallVectorImpl<ValPair> &Defs) -> double {
          double C = 0.0;
          forEachOpPair(U, V, Swap && Comm2,
                        [&](Value *OpL, Value *OpR, bool Ident) {
                          if (Ident)
                            return;
                          if (isDefUnmatched(OpL, OpR)) {
                            Defs.push_back({OpL, OpR});
                            if (!PaidSel.count({OpL, OpR}))
                              C += pairSelectCost(OpL, OpR);
                          }
                        });
          return C;
        };
        SmallVector<ValPair, 2> D0, D1;
        double BestC = evalO(false, D0);
        if (Comm2)
          BestC = std::min(BestC, evalO(true, D1));
        DecidedB -= BestC;
        for (const auto &VP : D0)
          PaidSel.insert(VP);
        for (const auto &VP : D1)
          PaidSel.insert(VP);
      }
    }

    double UndecB = 0.0;
    unsigned BestDeg = std::numeric_limits<unsigned>::max();
    double BestMaxW = -1e18;

    SmallVector<unsigned, 32> URows, FCols;
    SmallVector<int, 64> ColPos(NR, -1);
    std::vector<double> SubMat;

    for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
      const auto &B = Buckets[BIdx];
      if (!B.Rows || !B.Cols)
        continue;
      URows.clear();
      FCols.clear();
      for (unsigned R = 0; R < B.Rows; ++R) {
        unsigned IL = B.NodesL[R];
        if (!DecidedL[IL] && !SoundByL[IL].empty())
          URows.push_back(IL);
      }
      for (unsigned C = 0; C < B.Cols; ++C) {
        unsigned IR = B.NodesR[C];
        if (!UsedR[IR] && SoundDegR[IR] > 0) {
          ColPos[IR] = static_cast<int>(FCols.size());
          FCols.push_back(IR);
        }
      }
      if (URows.empty())
        continue;
      if (FCols.empty()) {
        // Immediate 0-candidate unit propagation on first stranded row!
        if (BestDeg > 0) {
          BestDeg = 0;
          Res.BranchL = static_cast<int>(URows[0]);
          Res.BranchCands.clear();
        }
        continue;
      }

      const unsigned RDim = URows.size(), CDim = FCols.size();
      SubMat.assign(static_cast<size_t>(RDim) * CDim, -1.0);

      for (unsigned II = 0; II < RDim; ++II) {
        unsigned IL = URows[II];
        Instruction *U = DDGL.Insts[IL];
        bool Comm2 = (isComm2Op(U) && U->getNumOperands() == 2);
        double MaxDownU = baseSelectCost(U);

        SmallVector<std::pair<double, unsigned>, 12> ViableRowCands;
        double RowMax = -1e18;

        for (unsigned RawId : SoundByL[IL]) {
          const auto &RC = RawCands[RawId];
          unsigned IR = RC.IR;
          if (UsedR[IR] || ColPos[IR] < 0)
            continue;
          bool Cyc2 = false;
          for (const auto &AM : ActiveMatched)
            if (pairs2Cycle(IL, IR, AM.first, AM.second)) {
              Cyc2 = true;
              break;
            }
          if (Cyc2)
            continue;

          Instruction *V = DDGR.Insts[IR];
          auto gDed = [&](bool Swap) -> double {
            double D = 0.0;
            forEachOpPair(
                U, V, Swap && Comm2, [&](Value *OpL, Value *OpR, bool Ident) {
                  if (Ident || PaidSel.count({OpL, OpR}))
                    return;
                  if (isDefUnmatched(OpL, OpR)) {
                    unsigned Share = maxPairShare(OpL, OpR);
                    D += pairSelectCost(OpL, OpR) / static_cast<double>(Share);
                  }
                });
            return D;
          };
          double Ded = Comm2 ? std::min(gDed(false), gDed(true)) : gDed(false);
          double W = RC.BaseGain - Ded;
          double MaxPotential =
              W + (HasCompatConsumer.count({IL, IR}) ? MaxDownU : 0.0);
          if (MaxPotential <= 1e-9)
            continue;

          ViableRowCands.push_back({W, IR});
          RowMax = std::max(RowMax, W);
          SubMat[static_cast<size_t>(II) * CDim +
                 static_cast<size_t>(ColPos[IR])] = W;
        }

        // 0-candidate unit propagation first; otherwise High-Impact RowMax with
        // MRV tie-breaking (resolves high-weight backbone ops at root!).
        bool Better = false;
        if (ViableRowCands.empty()) {
          Better = (BestDeg > 0);
        } else if (BestDeg == 0) {
          Better = false;
        } else if (std::abs(RowMax - BestMaxW) > 1e-6) {
          Better = (RowMax > BestMaxW);
        } else {
          Better = (ViableRowCands.size() < BestDeg);
        }
        if (Better) {
          BestDeg = ViableRowCands.size();
          BestMaxW = RowMax;
          Res.BranchL = static_cast<int>(IL);
          Res.BranchCands = std::move(ViableRowCands);
        }
      }

      for (unsigned IR : FCols)
        ColPos[IR] = -1;

      for (const auto &M :
           solveMaxWeightBipartiteMatching(RDim, CDim, SubMat)) {
        double W = SubMat[static_cast<size_t>(M.first) * CDim + M.second];
        if (W > 0.0)
          UndecB += W;
      }
    }

    Res.UB = DecidedB + UndecB;
    return Res;
  };

  uint64_t Nodes = 0;
  bool HitBudget = false;
  bool ImprovedByBnB = false;
  SmallVector<PairKey, 64> BestExM = Out.Matching;
  const double MaxBnBMs =
      (LeftBB->hasName() || RightBB->hasName()) ? 8.0 : 1.5;
  auto TStart = std::chrono::steady_clock::now();

  std::function<void()> dfs = [&]() {
    if (HitBudget)
      return;
    if (++Nodes > Cfg.CompleteNodeBudget) {
      HitBudget = true;
      return;
    }
    if ((Nodes & 127ULL) == 0 &&
        std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - TStart)
                .count() > MaxBnBMs) {
      HitBudget = true;
      return;
    }

    BnBNodeInfo Info = evalNodeUB();
    if (Info.UB <= BestModelObj + 1e-6)
      return;

    if (Info.BranchL < 0) {
      double Obj = evalModelQAP(ActiveMatched);
      if (Obj > BestModelObj + 1e-6) {
        BestModelObj = Obj;
        BestExM.assign(ActiveMatched.begin(), ActiveMatched.end());
        ImprovedByBnB = true;
      }
      return;
    }

    unsigned IL = static_cast<unsigned>(Info.BranchL);
    if (Info.BranchCands.empty()) {
      // Exact unit propagation: zero viable partners for IL
      DecidedL[IL] = 1;
      CurMatchL[IL] = -1;
      dfs();
      DecidedL[IL] = 0;
      return;
    }

    int IncR = IncumbentL[IL];
    std::sort(Info.BranchCands.begin(), Info.BranchCands.end(),
              [&](const std::pair<double, unsigned> &A,
                  const std::pair<double, unsigned> &B) {
                bool AInc = (static_cast<int>(A.second) == IncR);
                bool BInc = (static_cast<int>(B.second) == IncR);
                return (AInc != BInc) ? AInc : (A.first > B.first);
              });

    DecidedL[IL] = 1;
    for (const auto &Cand : Info.BranchCands) {
      if (HitBudget)
        break;
      unsigned IR = Cand.second;
      if (bnbCreatesCycle(IL, IR))
        continue;
      CurMatchL[IL] = static_cast<int>(IR);
      UsedR[IR] = 1;
      dfs();
      UsedR[IR] = 0;
      AcycPL[IL] = -1;
      AcycPR[IR] = -1;
      if (Info.UB <= BestModelObj + 1e-6)
        break;
    }
    if (!HitBudget && Info.UB > BestModelObj + 1e-6) {
      CurMatchL[IL] = -1;
      dfs();
    }
    DecidedL[IL] = 0;
    CurMatchL[IL] = -1;
  };

  dfs();
  Out.Matching = std::move(BestExM);
  if (OutStats) {
    OutStats->TotalBnBNodes += Nodes;
    if (ImprovedByBnB)
      OutStats->BnBImproved++;
    if (!HitBudget)
      OutStats->CertifiedBnB++;
    else
      OutStats->HeuristicLarge++;
  }
  return finishWithOracle();
}

} // namespace darm_qap
} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_IRCOMPLETEMATCHER_H
