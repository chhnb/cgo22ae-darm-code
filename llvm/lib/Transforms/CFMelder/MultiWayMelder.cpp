#include "MultiWayMelder.h"
#include "CFMelderUtils.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Analysis/DivergenceAnalysis.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/Format.h"
#include <algorithm>
#include <cmath>
#include <limits>

#define DEBUG_TYPE "cfmelder"

namespace llvm {

cl::opt<MultiWayOrderMode> MultiWayMode(
    "cfmelder-multiway-mode",
    cl::init(MultiWayOrderMode::Auto),
    cl::desc("Multi-way (N>=3) branch melding order strategy in DDG mode"),
    cl::values(
        clEnumValN(MultiWayOrderMode::Off, "off",
                   "Disable multi-way melding (2-way CFMelder only)"),
        clEnumValN(MultiWayOrderMode::Chain, "chain",
                   "Bottom-up sequential right-to-left chain merge"),
        clEnumValN(MultiWayOrderMode::Balanced, "balanced",
                   "Level-by-level balanced binary tree merge"),
        clEnumValN(MultiWayOrderMode::Auto, "auto",
                   "Cost-guided round-by-round Max-Weight Matching + Early Stop")));

static cl::opt<unsigned> MultiWayMaxArms(
    "darm-multiway-max-arms", cl::init(32), cl::Hidden,
    cl::desc("Maximum number of arms in a single multi-way branch pattern"));

namespace {

struct MultiWayArm {
  BasicBlock *LeafBB = nullptr;          // Dedicated leaf BB (or nullptr if direct edge)
  BasicBlock *ParentDispatchBB = nullptr; // Dispatch BB that jumps to this arm
  SmallVector<ConstantInt *, 4> SwitchCases;
  bool IsSwitchDefault = false;
};

struct MultiWayPattern {
  bool IsSwitch = false;
  bool IsMonotonicLadder = false;
  BasicBlock *EntryBB = nullptr;
  BasicBlock *JoinBB = nullptr;
  Value *SwitchKey = nullptr;

  // For ladders: DispatchBBs[0] == EntryBB, total N-1 dispatch blocks.
  // TakeLeftRawCond[i] is the raw branch cond of DispatchBBs[i];
  // TakeLeftOnTrue[i] == true means True branch goes to Arm[i].
  SmallVector<BasicBlock *, 16> DispatchBBs;
  SmallVector<Value *, 16> TakeLeftRawCond;
  SmallVector<bool, 16> TakeLeftOnTrue;

  SmallVector<MultiWayArm, 16> Arms;
};

struct Cluster {
  BasicBlock *EntryBB = nullptr;
  BasicBlock *ExitBB = nullptr;
  bool IsSingleBB = true;
  bool IsStub = false;
  SmallVector<unsigned, 16> ArmIndices; // Sorted original arm indices
  unsigned MinArmIdx = 0;
  unsigned MaxArmIdx = 0;
  bool IsContiguous = true;
  Value *Pred = nullptr; // Exact disjoint i1 predicate (populated on demand)
  SmallVector<ConstantInt *, 8> SwitchCases;
  bool HasSwitchDefault = false;
};

/// Check if an intermediate dispatch block contains only pure, safe-to-hoist
/// instructions (so all dispatch comparisons can be hoisted into EntryBB
/// without violating short-circuit semantics).
static bool isPureDispatchBlock(BasicBlock *BB) {
  if (!BB || BB->hasAddressTaken())
    return false;
  for (Instruction &I : *BB) {
    if (isa<PHINode>(&I))
      return false;
    if (I.isTerminator())
      continue;
    if (I.getType()->isTokenTy())
      return false;
    if (auto *CB = dyn_cast<CallBase>(&I)) {
      if (CB->isConvergent())
        return false;
    }
    if (I.mayReadOrWriteMemory() || I.mayHaveSideEffects() || I.mayThrow())
      return false;
    if (!isSafeToSpeculativelyExecute(&I))
      return false;
  }
  return true;
}

/// Check if Cand is a valid single-predecessor leaf block jumping directly
/// to JoinBB, with no PHIs and no SSA uses outside Cand and JoinBB's PHIs.
static bool isValidLeafArm(BasicBlock *Cand, BasicBlock *ExpectedPred,
                           BasicBlock *JoinBB,
                           bool AllowMultipleEdgesFromPred = false) {
  if (!Cand || Cand == JoinBB || Cand->hasAddressTaken())
    return false;
  if (AllowMultipleEdgesFromPred) {
    if (Cand->getUniquePredecessor() != ExpectedPred)
      return false;
  } else {
    if (Cand->getSinglePredecessor() != ExpectedPred)
      return false;
  }
  auto *BI = dyn_cast<BranchInst>(Cand->getTerminator());
  if (!BI || !BI->isUnconditional() || BI->getSuccessor(0) != JoinBB)
    return false;
  if (isa<PHINode>(Cand->begin()))
    return false;
  for (Instruction &I : *Cand) {
    if (I.isTerminator())
      continue;
    if (I.getType()->isTokenTy())
      return false;
    for (User *U : I.users()) {
      auto *UI = dyn_cast<Instruction>(U);
      if (!UI)
        return false;
      if (UI->getParent() == Cand)
        continue;
      if (UI->getParent() == JoinBB && isa<PHINode>(UI))
        continue;
      return false;
    }
  }
  return true;
}

/// Certify whether a recognized ladder tests the exact same Key value against
/// monotonic thresholds such that TakeLeft_0 => TakeLeft_1 => ... => TakeLeft_{N-2}
/// holds for ALL inputs (including +/-inf and NaN!).
static bool certifyMonotonicLadder(const MultiWayPattern &Pat) {
  unsigned NumConds = Pat.TakeLeftRawCond.size();
  if (NumConds < 2)
    return false;

  Value *CommonKey = nullptr;
  bool IsFP = false;

  struct NormCmp {
    CmpInst::Predicate Pred;
    const ConstantFP *FPConst = nullptr;
    const ConstantInt *IntConst = nullptr;
  };
  SmallVector<NormCmp, 16> Cmps;

  for (unsigned I = 0; I < NumConds; ++I) {
    auto *CI = dyn_cast<CmpInst>(Pat.TakeLeftRawCond[I]);
    if (!CI)
      return false;
    CmpInst::Predicate P =
        Pat.TakeLeftOnTrue[I] ? CI->getPredicate() : CI->getInversePredicate();

    Value *LHS = CI->getOperand(0);
    Value *RHS = CI->getOperand(1);

    if (isa<FCmpInst>(CI)) {
      if (I == 0)
        IsFP = true;
      else if (!IsFP)
        return false;
      const ConstantFP *C = dyn_cast<ConstantFP>(RHS);
      Value *Key = LHS;
      if (!C) {
        C = dyn_cast<ConstantFP>(LHS);
        Key = RHS;
        P = CmpInst::getSwappedPredicate(P);
      }
      if (!C || C->getValueAPF().isNaN() || isa<UndefValue>(Key))
        return false;
      if (!CommonKey)
        CommonKey = Key;
      else if (CommonKey != Key)
        return false;
      Cmps.push_back({P, C, nullptr});
    } else if (isa<ICmpInst>(CI)) {
      if (I == 0)
        IsFP = false;
      else if (IsFP)
        return false;
      const ConstantInt *C = dyn_cast<ConstantInt>(RHS);
      Value *Key = LHS;
      if (!C) {
        C = dyn_cast<ConstantInt>(LHS);
        Key = RHS;
        P = CmpInst::getSwappedPredicate(P);
      }
      if (!C || isa<UndefValue>(Key))
        return false;
      if (!CommonKey)
        CommonKey = Key;
      else if (CommonKey != Key)
        return false;
      Cmps.push_back({P, nullptr, C});
    } else {
      return false;
    }
  }

  if (IsFP) {
    // Check ascending ordered (OLT / OLE: both FALSE on NaN!)
    bool AscOrdered = true;
    for (unsigned I = 0; I < NumConds; ++I) {
      if (Cmps[I].Pred != CmpInst::FCMP_OLT &&
          Cmps[I].Pred != CmpInst::FCMP_OLE) {
        AscOrdered = false;
        break;
      }
      if (I > 0) {
        APFloat::cmpResult R =
            Cmps[I - 1].FPConst->getValueAPF().compare(
                Cmps[I].FPConst->getValueAPF());
        if (R == APFloat::cmpGreaterThan || R == APFloat::cmpUnordered) {
          AscOrdered = false;
          break;
        }
        if (R == APFloat::cmpEqual &&
            Cmps[I - 1].Pred == CmpInst::FCMP_OLE &&
            Cmps[I].Pred == CmpInst::FCMP_OLT) {
          AscOrdered = false;
          break;
        }
      }
    }
    if (AscOrdered)
      return true;

    // Check descending ordered (OGT / OGE: both FALSE on NaN!)
    bool DescOrdered = true;
    for (unsigned I = 0; I < NumConds; ++I) {
      if (Cmps[I].Pred != CmpInst::FCMP_OGT &&
          Cmps[I].Pred != CmpInst::FCMP_OGE) {
        DescOrdered = false;
        break;
      }
      if (I > 0) {
        APFloat::cmpResult R =
            Cmps[I - 1].FPConst->getValueAPF().compare(
                Cmps[I].FPConst->getValueAPF());
        if (R == APFloat::cmpLessThan || R == APFloat::cmpUnordered) {
          DescOrdered = false;
          break;
        }
        if (R == APFloat::cmpEqual &&
            Cmps[I - 1].Pred == CmpInst::FCMP_OGE &&
            Cmps[I].Pred == CmpInst::FCMP_OGT) {
          DescOrdered = false;
          break;
        }
      }
    }
    return DescOrdered;
  } else {
    auto checkIntFamily = [&](CmpInst::Predicate StrictP,
                              CmpInst::Predicate NonStrictP,
                              bool Ascending, bool Signed) -> bool {
      for (unsigned I = 0; I < NumConds; ++I) {
        if (Cmps[I].Pred != StrictP && Cmps[I].Pred != NonStrictP)
          return false;
        if (I > 0) {
          const APInt &Prev = Cmps[I - 1].IntConst->getValue();
          const APInt &Cur = Cmps[I].IntConst->getValue();
          bool Violates =
              Ascending ? (Signed ? Prev.sgt(Cur) : Prev.ugt(Cur))
                        : (Signed ? Prev.slt(Cur) : Prev.ult(Cur));
          if (Violates)
            return false;
          if (Prev == Cur && Cmps[I - 1].Pred == NonStrictP &&
              Cmps[I].Pred == StrictP)
            return false;
        }
      }
      return true;
    };
    return checkIntFamily(CmpInst::ICMP_SLT, CmpInst::ICMP_SLE, true, true) ||
           checkIntFamily(CmpInst::ICMP_ULT, CmpInst::ICMP_ULE, true, false) ||
           checkIntFamily(CmpInst::ICMP_SGT, CmpInst::ICMP_SGE, false, true) ||
           checkIntFamily(CmpInst::ICMP_UGT, CmpInst::ICMP_UGE, false, false);
  }
}

/// Recognize an N-way (N >= 3) `if - else if - else` ladder rooted at EntryBB.
static bool recognizeLadder(BasicBlock *EntryBB, PostDominatorTree &PDT,
                            MultiWayPattern &Out) {
  auto *BI = dyn_cast<BranchInst>(EntryBB->getTerminator());
  if (!BI || !BI->isConditional())
    return false;
  DomTreeNode *PDNode = PDT.getNode(EntryBB);
  if (!PDNode || !PDNode->getIDom())
    return false;
  BasicBlock *JoinBB = PDNode->getIDom()->getBlock();
  if (!JoinBB || JoinBB == EntryBB)
    return false;

  // Ensure EntryBB is the TOP of a maximal ladder (not an interior dispatch
  // block whose unique predecessor is already part of a larger ladder to the
  // same JoinBB).
  if (BasicBlock *SinglePred = EntryBB->getSinglePredecessor()) {
    if (auto *PredBI = dyn_cast<BranchInst>(SinglePred->getTerminator())) {
      if (PredBI->isConditional() && isPureDispatchBlock(EntryBB)) {
        DomTreeNode *PredPD = PDT.getNode(SinglePred);
        if (PredPD && PredPD->getIDom() &&
            PredPD->getIDom()->getBlock() == JoinBB) {
          BasicBlock *OtherSucc =
              (PredBI->getSuccessor(0) == EntryBB) ? PredBI->getSuccessor(1)
                                                   : PredBI->getSuccessor(0);
          if (OtherSucc == JoinBB ||
              isValidLeafArm(OtherSucc, SinglePred, JoinBB))
            return false;
        }
      }
    }
  }

  Out = MultiWayPattern();
  Out.IsSwitch = false;
  Out.EntryBB = EntryBB;
  Out.JoinBB = JoinBB;

  BasicBlock *CurBB = EntryBB;
  SmallPtrSet<BasicBlock *, 16> SeenDispatch;

  while (CurBB && Out.Arms.size() < MultiWayMaxArms) {
    if (!SeenDispatch.insert(CurBB).second)
      return false;
    auto *CurBI = dyn_cast<BranchInst>(CurBB->getTerminator());
    if (!CurBI || !CurBI->isConditional())
      return false;
    if (CurBB != EntryBB && !isPureDispatchBlock(CurBB))
      return false;

    BasicBlock *S0 = CurBI->getSuccessor(0);
    BasicBlock *S1 = CurBI->getSuccessor(1);
    if (S0 == S1)
      return false;

    bool S0IsArm = (S0 == JoinBB) || isValidLeafArm(S0, CurBB, JoinBB);
    bool S1IsArm = (S1 == JoinBB) || isValidLeafArm(S1, CurBB, JoinBB);

    if (S0IsArm && S1IsArm) {
      // Bottom of the ladder!
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(true);

      MultiWayArm A0, A1;
      A0.LeafBB = (S0 == JoinBB) ? nullptr : S0;
      A0.ParentDispatchBB = CurBB;
      A1.LeafBB = (S1 == JoinBB) ? nullptr : S1;
      A1.ParentDispatchBB = CurBB;
      Out.Arms.push_back(std::move(A0));
      Out.Arms.push_back(std::move(A1));
      break;
    }

    // One side must be an arm, the other side must be the next pure dispatch BB
    auto isValidNextDispatch = [&](BasicBlock *Next) -> bool {
      if (!Next || Next == JoinBB || SeenDispatch.count(Next))
        return false;
      if (Next->getSinglePredecessor() != CurBB)
        return false;
      if (!isPureDispatchBlock(Next))
        return false;
      auto *NBI = dyn_cast<BranchInst>(Next->getTerminator());
      return NBI && NBI->isConditional();
    };

    if (S0IsArm && isValidNextDispatch(S1)) {
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(true);
      MultiWayArm A;
      A.LeafBB = (S0 == JoinBB) ? nullptr : S0;
      A.ParentDispatchBB = CurBB;
      Out.Arms.push_back(std::move(A));
      CurBB = S1;
    } else if (S1IsArm && isValidNextDispatch(S0)) {
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(false);
      MultiWayArm A;
      A.LeafBB = (S1 == JoinBB) ? nullptr : S1;
      A.ParentDispatchBB = CurBB;
      Out.Arms.push_back(std::move(A));
      CurBB = S0;
    } else {
      return false;
    }
  }

  if (Out.Arms.size() < 3 || Out.Arms.size() > MultiWayMaxArms)
    return false;

  // Ensure no two arms share the same non-null LeafBB, and check that
  // JoinBB does not have multiple direct edges from the SAME dispatch block.
  SmallPtrSet<BasicBlock *, 16> SeenLeaves;
  SmallPtrSet<BasicBlock *, 16> DirectDispatchToJoin;
  for (const auto &A : Out.Arms) {
    if (A.LeafBB) {
      if (!SeenLeaves.insert(A.LeafBB).second)
        return false;
    } else {
      if (!DirectDispatchToJoin.insert(A.ParentDispatchBB).second)
        return false;
    }
  }

  Out.IsMonotonicLadder = certifyMonotonicLadder(Out);
  if (!Out.IsMonotonicLadder && Out.Arms.size() >= 3) {
    // At the bottom dispatch block (where both successors are arms), flipping
    // the last two arms + inverting TakeLeftOnTrue.back() can reveal a
    // monotonic range ladder (e.g., `fcmp ugt x, 5.0` -> `ole x, 5.0`).
    Out.TakeLeftOnTrue.back() = !Out.TakeLeftOnTrue.back();
    std::swap(Out.Arms[Out.Arms.size() - 2], Out.Arms[Out.Arms.size() - 1]);
    if (certifyMonotonicLadder(Out)) {
      Out.IsMonotonicLadder = true;
    } else {
      // Restore original orientation
      Out.TakeLeftOnTrue.back() = !Out.TakeLeftOnTrue.back();
      std::swap(Out.Arms[Out.Arms.size() - 2], Out.Arms[Out.Arms.size() - 1]);
    }
  }
  return true;
}

/// Recognize an N-way (N >= 3) SwitchInst rooted at EntryBB.
static bool recognizeSwitch(BasicBlock *EntryBB, PostDominatorTree &PDT,
                            MultiWayPattern &Out) {
  auto *SI = dyn_cast<SwitchInst>(EntryBB->getTerminator());
  if (!SI || SI->getNumCases() < 2)
    return false;
  DomTreeNode *PDNode = PDT.getNode(EntryBB);
  if (!PDNode || !PDNode->getIDom())
    return false;
  BasicBlock *JoinBB = PDNode->getIDom()->getBlock();
  if (!JoinBB || JoinBB == EntryBB)
    return false;

  Out = MultiWayPattern();
  Out.IsSwitch = true;
  Out.IsMonotonicLadder = false;
  Out.EntryBB = EntryBB;
  Out.JoinBB = JoinBB;
  Out.SwitchKey = SI->getCondition();
  Out.DispatchBBs.push_back(EntryBB);

  // Group switch cases by distinct destination block (preserving deterministic order)
  DenseMap<BasicBlock *, unsigned> DestToArm;
  auto getOrAddArm = [&](BasicBlock *Dest) -> int {
    auto It = DestToArm.find(Dest);
    if (It != DestToArm.end())
      return static_cast<int>(It->second);
    if (Dest != JoinBB &&
        !isValidLeafArm(Dest, EntryBB, JoinBB,
                        /*AllowMultipleEdgesFromPred=*/true))
      return -1;
    unsigned Idx = Out.Arms.size();
    MultiWayArm Arm;
    Arm.LeafBB = (Dest == JoinBB) ? nullptr : Dest;
    Arm.ParentDispatchBB = EntryBB;
    Out.Arms.push_back(std::move(Arm));
    DestToArm[Dest] = Idx;
    return static_cast<int>(Idx);
  };

  for (auto &Case : SI->cases()) {
    int Idx = getOrAddArm(Case.getCaseSuccessor());
    if (Idx < 0)
      return false;
    Out.Arms[Idx].SwitchCases.push_back(Case.getCaseValue());
  }
  int DefIdx = getOrAddArm(SI->getDefaultDest());
  if (DefIdx < 0)
    return false;
  Out.Arms[DefIdx].IsSwitchDefault = true;

  if (Out.Arms.size() < 3 || Out.Arms.size() > MultiWayMaxArms)
    return false;
  return true;
}

/// Recursively emit a balanced binary decision tree over contiguous monotonic
/// clusters [Lo..Hi] using the pre-hoisted TakeLeftConds[Clusters[Mid].MaxArmIdx].
static BasicBlock *emitBalancedMonotonicDispatch(
    const SmallVectorImpl<Cluster> &Clusters,
    const SmallVectorImpl<Value *> &TakeLeftConds, unsigned Lo, unsigned Hi,
    BasicBlock *InsertBefore, Function *F, BasicBlock *RootBB) {
  if (Lo == Hi)
    return Clusters[Lo].EntryBB;

  unsigned Mid = Lo + (Hi - Lo) / 2;
  BasicBlock *NodeBB =
      RootBB ? RootBB
             : BasicBlock::Create(F->getContext(), "mw.disp", F, InsertBefore);
  BasicBlock *LeftTarget = emitBalancedMonotonicDispatch(
      Clusters, TakeLeftConds, Lo, Mid, InsertBefore, F, nullptr);
  BasicBlock *RightTarget = emitBalancedMonotonicDispatch(
      Clusters, TakeLeftConds, Mid + 1, Hi, InsertBefore, F, nullptr);

  Value *PivotCond = TakeLeftConds[Clusters[Mid].MaxArmIdx];
  DDGB2BMelder::createCleanCondBranch(PivotCond, LeftTarget, RightTarget,
                                      NodeBB);
  return NodeBB;
}

/// Process a single recognized MultiWayPattern using the selected ordering mode.
static bool meldMultiWayPattern(MultiWayPattern &Pat,
                                DDGB2BMelder &Melder,
                                const DominatorTree &DT,
                                const LoopInfo &LI,
                                const GPUDivergenceAnalysis *GPUDA,
                                bool ForceMerging,
                                int *CachedHotPeak,
                                SmallPtrSetImpl<BasicBlock *> &ErasedOut) {
  // Skip uniform multi-way branches (no SIMT divergence to save)
  if (!ForceMerging && GPUDA) {
    bool AnyDivergent = false;
    for (BasicBlock *DBB : Pat.DispatchBBs) {
      if (GPUDA->isDivergent(*DBB->getTerminator())) {
        AnyDivergent = true;
        break;
      }
    }
    if (!AnyDivergent)
      return false;
  }

  unsigned N = Pat.Arms.size();
  Function *F = Pat.EntryBB->getParent();
  LLVMContext &Ctx = F->getContext();

  // Protect hot-loop occupancy from cold-prologue multi-way hoisting/merging.
  // Multi-way hoisting extends dispatch conditions and arm live ranges across
  // Pat.EntryBB; skip cold (LoopDepth==0) patterns when that threatens the
  // kernel's hot-loop occupancy tier.
  if (!ForceMerging &&
      DDGB2BMelder::isColdPathInHotLoopKernel(Pat.EntryBB, &LI)) {
    const DataLayout &DL = F->getParent()->getDataLayout();
    int EstExtraVGPR = static_cast<int>(Pat.DispatchBBs.size());
    for (const auto &Arm : Pat.Arms) {
      if (!Arm.LeafBB)
        continue;
      int ArmVGPR = 0;
      for (const Instruction &Inst : *Arm.LeafBB) {
        if (Inst.isTerminator() || Inst.getType()->isVoidTy())
          continue;
        if (GPUDA && GPUDA->isUniform(Inst))
          continue;
        ArmVGPR += DDGB2BMelder::getVGPRSlots(Inst.getType(), DL);
      }
      EstExtraVGPR = std::max(EstExtraVGPR, ArmVGPR);
    }
    if (DDGB2BMelder::shouldProtectColdPathOccupancy(
            Pat.EntryBB, EstExtraVGPR, 0, &DT, &LI, GPUDA, CachedHotPeak)) {
      INFO << "MultiWayMelder: skipping cold-path pattern at %"
           << Pat.EntryBB->getName() << " to protect hot-loop occupancy\n";
      return false;
    }
  }

  // Read-only Plan-then-Commit pre-check: ensure at least ONE pair of arms
  // reachable under the active MultiWayMode is profitable before mutating IR.
  auto dummyCond = ConstantInt::getTrue(Type::getInt1Ty(Ctx));
  MultiWayOrderMode Mode = MultiWayMode.getValue();
  const DataLayout &DL = F->getParent()->getDataLayout();

  auto isPairProfitablePreCheck = [&](unsigned I, unsigned J) -> bool {
    if (Pat.Arms[I].LeafBB && Pat.Arms[J].LeafBB) {
      B2BPlan P = Melder.planBlockPair(Pat.Arms[I].LeafBB, Pat.Arms[J].LeafBB,
                                       Pat.EntryBB, dummyCond, Pat.JoinBB);
      return P.isProfitable();
    }

    // At least one arm is a direct edge to JoinBB (would become an empty stub).
    BasicBlock *PredI = Pat.Arms[I].LeafBB ? Pat.Arms[I].LeafBB
                                           : Pat.Arms[I].ParentDispatchBB;
    BasicBlock *PredJ = Pat.Arms[J].LeafBB ? Pat.Arms[J].LeafBB
                                           : Pat.Arms[J].ParentDispatchBB;
    double PhiSelCost = 0.0;
    for (PHINode &PN : Pat.JoinBB->phis()) {
      if (PN.getType()->isTokenTy())
        return false;
      int IdxI = PN.getBasicBlockIndex(PredI);
      int IdxJ = PN.getBasicBlockIndex(PredJ);
      if (IdxI >= 0 && IdxJ >= 0 &&
          PN.getIncomingValue(IdxI) != PN.getIncomingValue(IdxJ)) {
        int Slots = std::max(1, DDGB2BMelder::getVGPRSlots(PN.getType(), DL));
        PhiSelCost += static_cast<double>(Slots);
      }
    }

    double SpecCost = 0.0;
    BasicBlock *NonEmpty =
        Pat.Arms[I].LeafBB ? Pat.Arms[I].LeafBB : Pat.Arms[J].LeafBB;
    if (NonEmpty) {
      unsigned PureCount = 0;
      for (Instruction &Inst : *NonEmpty) {
        if (Inst.isTerminator())
          continue;
        if (!Melder.shouldSpeculateUnmatched(&Inst))
          return false;
        SpecCost += 0.25 * Melder.getInstructionBenefit(&Inst);
        ++PureCount;
      }
      if (PureCount > 6)
        return false;
    }
    // Eliminating 1 divergent 2-way split saves ~7.0 units; require NetGain >= 1.0
    return (7.0 - PhiSelCost - SpecCost) >= 1.0;
  };

  auto hasAnyProfitablePair = [&]() -> bool {
    if (Mode == MultiWayOrderMode::Chain)
      return N >= 2 && isPairProfitablePreCheck(N - 2, N - 1);
    if (Mode == MultiWayOrderMode::Balanced) {
      for (unsigned I = 0; I + 1 < N; I += 2) {
        if (isPairProfitablePreCheck(I, I + 1))
          return true;
      }
      return false;
    }
    for (unsigned I = 0; I < N; ++I) {
      for (unsigned J = I + 1; J < N; ++J) {
        if (isPairProfitablePreCheck(I, J))
          return true;
      }
    }
    return false;
  };

  if (!hasAnyProfitablePair())
    return false;

  INFO << "MultiWayMelder: transforming " << (Pat.IsSwitch ? "switch" : "ladder")
       << (Pat.IsMonotonicLadder ? " [monotonic]" : " [general]")
       << " at %" << Pat.EntryBB->getName() << " (" << N << " arms -> %"
       << Pat.JoinBB->getName() << ")\n";

  // 1. Hoist all pure non-terminator instructions from intermediate dispatch
  //    blocks (DispatchBBs[1..N-2]) into EntryBB right before its terminator.
  Instruction *EntryTerm = Pat.EntryBB->getTerminator();
  for (unsigned D = 1; D < Pat.DispatchBBs.size(); ++D) {
    BasicBlock *DBB = Pat.DispatchBBs[D];
    SmallVector<Instruction *, 8> ToMove;
    for (Instruction &Inst : *DBB) {
      if (!Inst.isTerminator())
        ToMove.push_back(&Inst);
    }
    for (Instruction *Inst : ToMove) {
      Inst->moveBefore(EntryTerm);
      DDGB2BMelder::sanitizeSpeculatedInst(Inst);
    }
  }
  if (Pat.DispatchBBs.size() > 1)
    Melder.invalidateCaches();

  // Track every predicate instruction we synthesize in EntryBB so any unused
  // ones (e.g., mw.not unwrapped by createCleanSelect/createCleanCondBranch)
  // are cleanly erased at the end.
  SmallVector<Instruction *, 32> SynthesizedPredInsts;
  auto trackPred = [&](Value *V) -> Value * {
    if (auto *I = dyn_cast_or_null<Instruction>(V))
      SynthesizedPredInsts.push_back(I);
    return V;
  };

  // 2. Materialize normalized TakeLeftConds[0..N-2] inside EntryBB for ladders.
  IRBuilder<> EntryBuilder(EntryTerm);
  SmallVector<Value *, 16> TakeLeftConds;
  if (!Pat.IsSwitch) {
    TakeLeftConds.resize(Pat.TakeLeftRawCond.size());
    for (unsigned I = 0; I < Pat.TakeLeftRawCond.size(); ++I) {
      Value *Raw = Pat.TakeLeftRawCond[I];
      if (Pat.TakeLeftOnTrue[I]) {
        TakeLeftConds[I] = Raw;
      } else {
        Value *Unwrapped = Raw;
        if (DDGB2BMelder::stripNotCondition(Unwrapped))
          TakeLeftConds[I] = Unwrapped;
        else
          TakeLeftConds[I] = trackPred(EntryBuilder.CreateNot(Raw, "mw.not"));
      }
    }
  }

  auto setEntryInsertPoint = [&](IRBuilder<> &B) {
    if (Instruction *T = Pat.EntryBB->getTerminator())
      B.SetInsertPoint(T);
    else
      B.SetInsertPoint(Pat.EntryBB);
  };

  // Memoized prefix-OR predicates for ladders:
  //   PrefixOr[k] = c_0 | c_1 | ... | c_k  (exact predicate for arms [0..k])
  // Avoids synthesizing redundant NOT/AND chains for contiguous prefix clusters
  // (e.g., TIGRE's 3-axis prefix {0,1,2} needs only 2 ORs, 0 NOTs, 0 ANDs).
  SmallVector<Value *, 16> PrefixOr;
  auto getPrefixOr = [&](unsigned K) -> Value * {
    assert(!Pat.IsSwitch && K < TakeLeftConds.size());
    if (PrefixOr.empty())
      PrefixOr.assign(TakeLeftConds.size(), nullptr);
    if (PrefixOr[K])
      return PrefixOr[K];
    IRBuilder<> B(Ctx);
    setEntryInsertPoint(B);
    for (unsigned I = 0; I <= K; ++I) {
      if (PrefixOr[I])
        continue;
      if (I == 0) {
        PrefixOr[I] = TakeLeftConds[0];
      } else {
        PrefixOr[I] =
            trackPred(B.CreateOr(PrefixOr[I - 1], TakeLeftConds[I], "mw.pref"));
      }
    }
    return PrefixOr[K];
  };

  // Lazy synthesis of exact disjoint per-arm predicates P_0..P_{N-1} in EntryBB
  // (only emitted if needed for non-prefix / non-contiguous / switch merges).
  SmallVector<Value *, 16> ArmPreds;
  auto ensureArmPreds = [&]() {
    if (!ArmPreds.empty())
      return;
    ArmPreds.resize(N, nullptr);
    IRBuilder<> B(Ctx);
    setEntryInsertPoint(B);
    if (Pat.IsSwitch) {
      Value *AnyNonDefault = nullptr;
      int DefaultArmIdx = -1;
      for (unsigned I = 0; I < N; ++I) {
        if (Pat.Arms[I].IsSwitchDefault) {
          DefaultArmIdx = static_cast<int>(I);
          continue;
        }
        Value *P = nullptr;
        for (ConstantInt *C : Pat.Arms[I].SwitchCases) {
          Value *Eq = trackPred(B.CreateICmpEQ(Pat.SwitchKey, C, "mw.case"));
          P = P ? trackPred(B.CreateOr(P, Eq, "mw.case.or")) : Eq;
        }
        ArmPreds[I] = P;
        AnyNonDefault =
            AnyNonDefault ? trackPred(B.CreateOr(AnyNonDefault, P, "mw.any"))
                          : P;
      }
      if (DefaultArmIdx >= 0) {
        // !AnyNonDefault already covers both the switch default and any
        // explicit cases that share the default destination.
        Value *DefP =
            AnyNonDefault ? trackPred(B.CreateNot(AnyNonDefault, "mw.def"))
                          : ConstantInt::getTrue(Type::getInt1Ty(Ctx));
        ArmPreds[DefaultArmIdx] = DefP;
      }
    } else {
      Value *Fallthrough = ConstantInt::getTrue(Type::getInt1Ty(Ctx));
      for (unsigned I = 0; I < N - 1; ++I) {
        Value *TL = TakeLeftConds[I];
        ArmPreds[I] =
            (I == 0) ? TL : trackPred(B.CreateAnd(Fallthrough, TL, "mw.arm"));
        Value *NotTL = TL;
        if (!DDGB2BMelder::stripNotCondition(NotTL))
          NotTL = trackPred(B.CreateNot(TL, "mw.fall"));
        Fallthrough =
            (I == 0) ? NotTL
                     : trackPred(B.CreateAnd(Fallthrough, NotTL, "mw.ft"));
      }
      ArmPreds[N - 1] = Fallthrough;
    }
  };

  // 3. Materialize initial Cluster list (creating tiny stub BBs for direct
  //    DispatchBB -> JoinBB edges so every arm has a uniform LeafBB).
  SmallVector<Cluster, 16> Clusters;
  SmallVector<BasicBlock *, 16> BlocksToEraseLater;
  for (unsigned I = 0; I < N; ++I) {
    Cluster C;
    if (Pat.Arms[I].LeafBB) {
      C.EntryBB = Pat.Arms[I].LeafBB;
      C.ExitBB = Pat.Arms[I].LeafBB;
      C.IsStub = false;
    } else {
      BasicBlock *Stub =
          BasicBlock::Create(Ctx, "mw.stub", F, Pat.JoinBB);
      BranchInst::Create(Pat.JoinBB, Stub);
      BasicBlock *ParentDisp = Pat.Arms[I].ParentDispatchBB;
      for (PHINode &PN : Pat.JoinBB->phis()) {
        // A SwitchInst with multiple cases (or case + default) targeting JoinBB
        // produces multiple identical incoming entries from ParentDisp; rebind
        // one to Stub and drop the duplicates.
        bool ReboundFirst = false;
        for (int K = static_cast<int>(PN.getNumIncomingValues()) - 1; K >= 0;
             --K) {
          if (PN.getIncomingBlock(K) != ParentDisp)
            continue;
          if (!ReboundFirst) {
            PN.setIncomingBlock(K, Stub);
            ReboundFirst = true;
          } else {
            PN.removeIncomingValue(K, /*DeletePHIIfEmpty=*/false);
          }
        }
      }
      C.EntryBB = Stub;
      C.ExitBB = Stub;
      C.IsStub = true;
    }
    C.IsSingleBB = true;
    C.ArmIndices.push_back(I);
    C.MinArmIdx = I;
    C.MaxArmIdx = I;
    C.IsContiguous = true;
    C.SwitchCases.assign(Pat.Arms[I].SwitchCases.begin(),
                         Pat.Arms[I].SwitchCases.end());
    C.HasSwitchDefault = Pat.Arms[I].IsSwitchDefault;
    Clusters.push_back(std::move(C));
  }

  // Helper to obtain the exact disjoint predicate for a cluster (for general /
  // non-contiguous merges).
  auto getClusterPred = [&](Cluster &C) -> Value * {
    if (C.Pred)
      return C.Pred;
    if (!Pat.IsSwitch && C.IsContiguous && C.MinArmIdx == 0) {
      C.Pred = (C.MaxArmIdx + 1 < N)
                   ? getPrefixOr(C.MaxArmIdx)
                   : ConstantInt::getTrue(Type::getInt1Ty(Ctx));
      return C.Pred;
    }
    ensureArmPreds();
    IRBuilder<> B(Ctx);
    setEntryInsertPoint(B);
    Value *P = nullptr;
    for (unsigned Idx : C.ArmIndices) {
      P = P ? trackPred(B.CreateOr(P, ArmPreds[Idx], "mw.cl.or"))
            : ArmPreds[Idx];
    }
    C.Pred = P;
    return P;
  };

  // Helper to determine the exact branchless select condition for merging
  // cluster A (left/true) and cluster B (right/false).
  // 1. Monotonic contiguous adjacent intervals: TakeLeftConds[pivot] (0 extra ops).
  // 2. General ladder where one side is a prefix [0..k] and all arms of the
  //    other side have index > k: PrefixOr[k] (0 NOTs, 0 ANDs).
  // 3. General case: exact disjoint cluster predicate.
  auto getMergeCondition = [&](Cluster &A, Cluster &B,
                               bool &SwapAB) -> Value * {
    SwapAB = false;
    if (Pat.IsMonotonicLadder && A.IsContiguous && B.IsContiguous) {
      if (A.MaxArmIdx + 1 == B.MinArmIdx)
        return TakeLeftConds[A.MaxArmIdx];
      if (B.MaxArmIdx + 1 == A.MinArmIdx) {
        SwapAB = true;
        return TakeLeftConds[B.MaxArmIdx];
      }
    }
    if (!Pat.IsSwitch) {
      if (A.IsContiguous && A.MinArmIdx == 0 && A.MaxArmIdx < B.MinArmIdx)
        return getPrefixOr(A.MaxArmIdx);
      if (B.IsContiguous && B.MinArmIdx == 0 && B.MaxArmIdx < A.MinArmIdx) {
        SwapAB = true;
        return getPrefixOr(B.MaxArmIdx);
      }
    }
    return getClusterPred(A);
  };

  // Helper to merge two clusters A and B and produce a new merged Cluster.
  auto commitClusterMerge = [&](Cluster &A, Cluster &B,
                                const B2BPlan &Plan, Value *Cond,
                                Cluster &OutC) -> bool {
    BasicBlock *NewEntry = nullptr, *NewExit = nullptr;
    if (!Melder.emitMergedClusterPair(Plan, Cond, Pat.JoinBB, NewEntry,
                                      NewExit))
      return false;
    Melder.markFreshDivergentBlock(NewEntry);
    Melder.markFreshDivergentBlock(NewExit);

    BlocksToEraseLater.push_back(A.EntryBB);
    BlocksToEraseLater.push_back(B.EntryBB);

    OutC = Cluster();
    OutC.EntryBB = NewEntry;
    OutC.ExitBB = NewExit;
    OutC.IsSingleBB = (NewEntry == NewExit);
    OutC.IsStub = false;
    OutC.ArmIndices.append(A.ArmIndices.begin(), A.ArmIndices.end());
    OutC.ArmIndices.append(B.ArmIndices.begin(), B.ArmIndices.end());
    std::sort(OutC.ArmIndices.begin(), OutC.ArmIndices.end());
    OutC.MinArmIdx = OutC.ArmIndices.front();
    OutC.MaxArmIdx = OutC.ArmIndices.back();
    OutC.IsContiguous =
        (OutC.MaxArmIdx - OutC.MinArmIdx + 1 == OutC.ArmIndices.size());
    OutC.SwitchCases.append(A.SwitchCases.begin(), A.SwitchCases.end());
    OutC.SwitchCases.append(B.SwitchCases.begin(), B.SwitchCases.end());
    OutC.HasSwitchDefault = A.HasSwitchDefault || B.HasSwitchDefault;
    if (!Pat.IsSwitch && OutC.IsContiguous && OutC.MinArmIdx == 0) {
      OutC.Pred = (OutC.MaxArmIdx + 1 < N)
                      ? getPrefixOr(OutC.MaxArmIdx)
                      : ConstantInt::getTrue(Type::getInt1Ty(Ctx));
    } else if (A.Pred && B.Pred) {
      IRBuilder<> Bld(Ctx);
      setEntryInsertPoint(Bld);
      OutC.Pred = trackPred(Bld.CreateOr(A.Pred, B.Pred, "mw.cl.or"));
    }
    return true;
  };

  unsigned TotalMerges = 0;

  if (Mode == MultiWayOrderMode::Chain) {
    // Bottom-up sequential right-to-left chain: (N-2, N-1) -> ... -> (0, 1..N-1)
    while (Clusters.size() >= 2) {
      unsigned RIdx = Clusters.size() - 1;
      unsigned LIdx = Clusters.size() - 2;
      if (!Clusters[LIdx].IsSingleBB || !Clusters[RIdx].IsSingleBB)
        break;
      bool SwapAB = false;
      Value *Cond = getMergeCondition(Clusters[LIdx], Clusters[RIdx], SwapAB);
      Cluster &LeftC = SwapAB ? Clusters[RIdx] : Clusters[LIdx];
      Cluster &RightC = SwapAB ? Clusters[LIdx] : Clusters[RIdx];
      B2BPlan Plan = Melder.planBlockPair(LeftC.EntryBB, RightC.EntryBB,
                                          Pat.EntryBB, Cond, Pat.JoinBB);
      if (!Plan.isProfitable())
        break;
      Cluster Merged;
      if (!commitClusterMerge(LeftC, RightC, Plan, Cond, Merged))
        break;
      Clusters.pop_back();
      Clusters.back() = std::move(Merged);
      ++TotalMerges;
    }
  } else if (Mode == MultiWayOrderMode::Balanced) {
    // Level-by-level adjacent balanced binary tree:
    // Round 1: (0,1), (2,3), (4,5), (6,7) -> Round 2: (01,23), (45,67) -> ...
    bool RoundMerged = true;
    while (RoundMerged && Clusters.size() >= 2) {
      RoundMerged = false;
      SmallVector<Cluster, 16> NextClusters;
      unsigned I = 0;
      while (I < Clusters.size()) {
        if (I + 1 < Clusters.size() && Clusters[I].IsSingleBB &&
            Clusters[I + 1].IsSingleBB) {
          bool SwapAB = false;
          Value *Cond = getMergeCondition(Clusters[I], Clusters[I + 1], SwapAB);
          Cluster &LeftC = SwapAB ? Clusters[I + 1] : Clusters[I];
          Cluster &RightC = SwapAB ? Clusters[I] : Clusters[I + 1];
          B2BPlan Plan = Melder.planBlockPair(LeftC.EntryBB, RightC.EntryBB,
                                              Pat.EntryBB, Cond, Pat.JoinBB);
          if (Plan.isProfitable()) {
            Cluster Merged;
            if (commitClusterMerge(LeftC, RightC, Plan, Cond, Merged)) {
              NextClusters.push_back(std::move(Merged));
              RoundMerged = true;
              ++TotalMerges;
              I += 2;
              continue;
            }
          }
        }
        NextClusters.push_back(std::move(Clusters[I]));
        ++I;
      }
      Clusters = std::move(NextClusters);
    }
  } else {
    // Auto: Cost-Guided Round-by-Round Maximum-Weight Matching + Early Stop!
    // - On homogeneous monotonic ladders, the small contiguous tie-breaker
    //   (+0.5) deterministically builds a zero-overhead balanced binary tree.
    // - On heterogeneous multi-way branches (switches / mixed ladders),
    //   high-NetGain semantically similar arms pair across non-adjacent
    //   positions, and merging stops immediately when max NetGain < threshold.
    bool RoundMerged = true;
    while (RoundMerged && Clusters.size() >= 2) {
      RoundMerged = false;
      unsigned K = Clusters.size();

      struct PairCand {
        unsigned A;
        unsigned B;
        double Score;
        B2BPlan Plan;
      };
      SmallVector<PairCand, 32> Cands;

      for (unsigned A = 0; A < K; ++A) {
        if (!Clusters[A].IsSingleBB)
          continue;
        for (unsigned B = A + 1; B < K; ++B) {
          if (!Clusters[B].IsSingleBB)
            continue;
          B2BPlan P = Melder.planBlockPair(Clusters[A].EntryBB,
                                           Clusters[B].EntryBB, Pat.EntryBB,
                                           dummyCond, Pat.JoinBB);
          if (!P.isProfitable())
            continue;
          double Score = P.Cost.getNetGain();
          // Prefer contiguous monotonic pairs on ties (saves predicate synthesis
          // and naturally forms balanced binary trees on homogeneous ladders).
          if (Pat.IsMonotonicLadder && Clusters[A].IsContiguous &&
              Clusters[B].IsContiguous &&
              (Clusters[A].MaxArmIdx + 1 == Clusters[B].MinArmIdx ||
               Clusters[B].MaxArmIdx + 1 == Clusters[A].MinArmIdx)) {
            Score += 0.5;
          }
          Cands.push_back({A, B, Score, std::move(P)});
        }
      }

      if (Cands.empty())
        break; // Early Stop: no profitable pair remains!

      std::stable_sort(Cands.begin(), Cands.end(),
                       [](const PairCand &X, const PairCand &Y) {
                         if (std::abs(X.Score - Y.Score) > 1e-6)
                           return X.Score > Y.Score;
                         // Deterministic balanced pairing tie-breaker: prefer
                         // even-aligned adjacent pairs (0,1), (2,3), ...
                         bool XEvenAdj = (X.A % 2 == 0 && X.B == X.A + 1);
                         bool YEvenAdj = (Y.A % 2 == 0 && Y.B == Y.A + 1);
                         if (XEvenAdj != YEvenAdj)
                           return XEvenAdj;
                         return X.A < Y.A;
                       });

      SmallVector<bool, 16> Matched(K, false);
      SmallVector<Cluster, 16> NextClusters;

      for (auto &Cand : Cands) {
        if (Matched[Cand.A] || Matched[Cand.B])
          continue;
        bool SwapAB = false;
        Value *Cond =
            getMergeCondition(Clusters[Cand.A], Clusters[Cand.B], SwapAB);
        Cluster &LeftC = SwapAB ? Clusters[Cand.B] : Clusters[Cand.A];
        Cluster &RightC = SwapAB ? Clusters[Cand.A] : Clusters[Cand.B];

        // If SwapAB, re-plan with (LeftC, RightC) so MapL/MapR match Cond polarity
        B2BPlan FinalPlan =
            SwapAB ? Melder.planBlockPair(LeftC.EntryBB, RightC.EntryBB,
                                          Pat.EntryBB, Cond, Pat.JoinBB)
                   : std::move(Cand.Plan);

        Cluster Merged;
        if (commitClusterMerge(LeftC, RightC, FinalPlan, Cond, Merged)) {
          Matched[Cand.A] = true;
          Matched[Cand.B] = true;
          NextClusters.push_back(std::move(Merged));
          RoundMerged = true;
          ++TotalMerges;
        }
      }

      if (!RoundMerged)
        break;

      for (unsigned I = 0; I < K; ++I) {
        if (!Matched[I])
          NextClusters.push_back(std::move(Clusters[I]));
      }
      // Keep clusters ordered by MinArmIdx for clean contiguous monotonic checks
      std::sort(NextClusters.begin(), NextClusters.end(),
                [](const Cluster &X, const Cluster &Y) {
                  return X.MinArmIdx < Y.MinArmIdx;
                });
      Clusters = std::move(NextClusters);
    }
  }

  // 4. Rebuild optimal dispatch CFG from EntryBB to surviving Clusters[0..K-1].
  // First detach EntryBB's old terminator and old intermediate dispatch blocks.
  Pat.EntryBB->getTerminator()->eraseFromParent();
  for (unsigned D = 1; D < Pat.DispatchBBs.size(); ++D) {
    Pat.DispatchBBs[D]->getTerminator()->eraseFromParent();
    BlocksToEraseLater.push_back(Pat.DispatchBBs[D]);
  }

  unsigned K = Clusters.size();
  if (K == 1) {
    // Fully merged into a single branchless cluster!
    BranchInst::Create(Clusters[0].EntryBB, Pat.EntryBB);
  } else {
    // Check if surviving clusters form a contiguous partition of a monotonic ladder
    bool AllContiguousMonotonic = Pat.IsMonotonicLadder;
    if (AllContiguousMonotonic) {
      unsigned ExpectedMin = 0;
      for (const auto &C : Clusters) {
        if (!C.IsContiguous || C.MinArmIdx != ExpectedMin) {
          AllContiguousMonotonic = false;
          break;
        }
        ExpectedMin = C.MaxArmIdx + 1;
      }
      if (ExpectedMin != N)
        AllContiguousMonotonic = false;
    }

    if (AllContiguousMonotonic) {
      // Emit a balanced binary decision tree of depth ceil(log2 K) using the
      // exact pre-hoisted monotonic pivot predicates!
      emitBalancedMonotonicDispatch(Clusters, TakeLeftConds, 0, K - 1,
                                    Pat.JoinBB, F, Pat.EntryBB);
    } else if (Pat.IsSwitch) {
      // Emit a clean compacted SwitchInst mapping each case to its cluster!
      unsigned DefCluster = K - 1;
      for (unsigned M = 0; M < K; ++M) {
        if (Clusters[M].HasSwitchDefault) {
          DefCluster = M;
          break;
        }
      }
      unsigned TotalCases = 0;
      for (unsigned M = 0; M < K; ++M)
        if (M != DefCluster)
          TotalCases += Clusters[M].SwitchCases.size();
      SwitchInst *NewSI = SwitchInst::Create(
          Pat.SwitchKey, Clusters[DefCluster].EntryBB, TotalCases, Pat.EntryBB);
      for (unsigned M = 0; M < K; ++M) {
        if (M == DefCluster)
          continue;
        for (ConstantInt *CaseVal : Clusters[M].SwitchCases)
          NewSI->addCase(CaseVal, Clusters[M].EntryBB);
      }
    } else {
      // General non-contiguous ladder clusters: sort largest cluster first and
      // dispatch using exact disjoint cluster predicates.
      std::stable_sort(Clusters.begin(), Clusters.end(),
                       [](const Cluster &X, const Cluster &Y) {
                         return X.ArmIndices.size() > Y.ArmIndices.size();
                       });
      BasicBlock *CurDisp = Pat.EntryBB;
      for (unsigned M = 0; M + 1 < K; ++M) {
        Value *Pred = getClusterPred(Clusters[M]);
        BasicBlock *NextDisp =
            (M + 2 == K)
                ? Clusters[M + 1].EntryBB
                : BasicBlock::Create(Ctx, "mw.disp", F, Pat.JoinBB);
        DDGB2BMelder::createCleanCondBranch(Pred, Clusters[M].EntryBB, NextDisp,
                                            CurDisp);
        CurDisp = NextDisp;
      }
    }
  }

  // Fold any trivial 1-incoming PHIs in JoinBB
  SmallVector<PHINode *, 8> SinglePhis;
  for (PHINode &PN : Pat.JoinBB->phis()) {
    if (PN.getNumIncomingValues() == 1)
      SinglePhis.push_back(&PN);
  }
  for (PHINode *PN : SinglePhis) {
    PN->replaceAllUsesWith(PN->getIncomingValue(0));
    PN->eraseFromParent();
  }

  // Erase dead merged leaf blocks and old intermediate dispatch blocks
  SmallPtrSet<BasicBlock *, 32> Erased;
  for (BasicBlock *DeadBB : BlocksToEraseLater) {
    if (!Erased.insert(DeadBB).second)
      continue;
    ErasedOut.insert(DeadBB);
    if (DeadBB->getTerminator())
      DeadBB->getTerminator()->eraseFromParent();
    // Drop remaining instructions in reverse order
    while (!DeadBB->empty()) {
      Instruction &I = DeadBB->back();
      if (!I.use_empty())
        I.replaceAllUsesWith(UndefValue::get(I.getType()));
      I.eraseFromParent();
    }
    DeadBB->eraseFromParent();
  }

  // Dead-predicate DCE: erase any synthesized EntryBB predicate instructions
  // (e.g., mw.not / mw.fall / mw.ft) whose uses were unwrapped or eliminated.
  bool ErasedPred = true;
  while (ErasedPred) {
    ErasedPred = false;
    for (int I = static_cast<int>(SynthesizedPredInsts.size()) - 1; I >= 0;
         --I) {
      Instruction *PI = SynthesizedPredInsts[I];
      if (!PI || !PI->getParent())
        continue;
      if (PI->use_empty()) {
        PI->eraseFromParent();
        SynthesizedPredInsts[I] = nullptr;
        ErasedPred = true;
      }
    }
  }

  INFO << "MultiWayMelder: completed " << TotalMerges << " merges (" << N
       << " arms -> " << K << " clusters)\n";

  // IR was mutated (dispatch hoisting / stub creation / CFG rebuild), so always
  // report true so the caller recalculates DT/PDT/LI/GPUDA and re-snapshots BBs.
  return true;
}

} // end anonymous namespace

bool MultiWayMelder::run(Function &F, DominatorTree &DT, PostDominatorTree &PDT,
                         LoopInfo &LI, const TargetTransformInfo &TTI,
                         AAResults *AA, bool ForceMerging) {
  if (MultiWayMode == MultiWayOrderMode::Off)
    return false;

  bool AnyChanged = false;
  bool LocalChanged = true;
  SmallPtrSet<BasicBlock *, 32> VisitedEntries;

  while (LocalChanged) {
    LocalChanged = false;

    std::unique_ptr<GPUDivergenceAnalysis> GPUDA;
    if (TTI.hasBranchDivergence())
      GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);

    DDGB2BMelder Melder(&TTI, GPUDA.get(), AA, &DT, &LI);
    int RoundHotPeak = -1;

    // Collect post-order snapshot so inner multi-way patterns fold before outer.
    // Batch all mutually-disjoint patterns within a single wave before
    // recalculating DT/PDT/LI/GPUDA (avoids O(K * B^2) rebuild explosion on
    // large kernels with hundreds of independent ladders).
    SmallVector<BasicBlock *, 64> WorkBBs;
    for (BasicBlock *BB : post_order(&F))
      WorkBBs.push_back(BB);

    SmallPtrSet<BasicBlock *, 32> WaveTouchedBBs;

    for (BasicBlock *BB : WorkBBs) {
      if (VisitedEntries.count(BB) || WaveTouchedBBs.count(BB))
        continue;
      MultiWayPattern Pat;
      bool Found = recognizeSwitch(BB, PDT, Pat) ||
                   recognizeLadder(BB, PDT, Pat);
      if (!Found)
        continue;

      // Ensure this pattern's footprint is strictly disjoint from all patterns
      // already mutated in the current wave so DT/PDT/LI/GPUDA queries remain
      // sound until the end-of-wave recalculation.
      bool OverlapsWave = WaveTouchedBBs.count(Pat.EntryBB) ||
                          WaveTouchedBBs.count(Pat.JoinBB);
      if (!OverlapsWave) {
        for (BasicBlock *DB : Pat.DispatchBBs) {
          if (WaveTouchedBBs.count(DB)) {
            OverlapsWave = true;
            break;
          }
        }
      }
      if (!OverlapsWave) {
        for (const auto &Arm : Pat.Arms) {
          if (Arm.LeafBB && WaveTouchedBBs.count(Arm.LeafBB)) {
            OverlapsWave = true;
            break;
          }
        }
      }
      if (OverlapsWave)
        continue;

      SmallVector<BasicBlock *, 16> PatFootprint;
      PatFootprint.push_back(Pat.EntryBB);
      PatFootprint.push_back(Pat.JoinBB);
      for (BasicBlock *DB : Pat.DispatchBBs)
        PatFootprint.push_back(DB);
      for (const auto &Arm : Pat.Arms)
        if (Arm.LeafBB)
          PatFootprint.push_back(Arm.LeafBB);

      VisitedEntries.insert(BB);
      SmallPtrSet<BasicBlock *, 32> ErasedBBs;
      if (meldMultiWayPattern(Pat, Melder, DT, LI, GPUDA.get(), ForceMerging,
                              &RoundHotPeak, ErasedBBs)) {
        for (BasicBlock *TB : PatFootprint)
          WaveTouchedBBs.insert(TB);
        for (BasicBlock *Dead : ErasedBBs) {
          VisitedEntries.erase(Dead);
          WaveTouchedBBs.insert(Dead);
        }
        AnyChanged = true;
        LocalChanged = true;
      }
    }

    if (LocalChanged) {
      DT.recalculate(F);
      PDT.recalculate(F);
      LI.releaseMemory();
      LI.analyze(DT);
      assert(!verifyFunction(F, &errs()) &&
             "MultiWayMelder generated invalid LLVM IR!");
    }
  }

  return AnyChanged;
}

} // namespace llvm
