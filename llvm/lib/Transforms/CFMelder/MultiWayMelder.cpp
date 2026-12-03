#include "MultiWayMelder.h"
#include "CFMelderUtils.h"
#include "DARMCostModel.h"
#include "DARMProfile.h"
#include "RegionAnalyzer.h"
#include "RegionMelder.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Triple.h"
#include "llvm/Analysis/AssumptionCache.h"
#include "llvm/Analysis/BasicAliasAnalysis.h"
#include "llvm/Analysis/DivergenceAnalysis.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/Format.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include <algorithm>
#include <cmath>
#include <functional>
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

static cl::opt<unsigned> IntervalDPMaxArms(
    "darm-interval-dp-max-arms", cl::init(16), cl::Hidden,
    cl::desc("Maximum arm count n for exact RegionGroupingDP interval DP "
             "(n > limit falls back to greedy trajectory search)"));

static cl::opt<unsigned> MultiWayMaxRegionArmBlocks(
    "darm-multiway-max-region-arm-blocks", cl::init(8), cl::Hidden,
    cl::desc("Maximum basic blocks in an acyclic SESE region arm for "
             "isomorphic multi-way merging"));

namespace {

struct Cluster {
  BasicBlock *EntryBB = nullptr;
  BasicBlock *ExitBB = nullptr;
  SmallVector<BasicBlock *, 8> RegionBlocks; // Clean topological blocks when CanMerge
  bool CanMerge = true;
  bool IsStub = false;
  SmallVector<unsigned, 16> ArmIndices; // Sorted original arm indices
  unsigned MinArmIdx = 0;
  unsigned MaxArmIdx = 0;
  bool IsContiguous = true;
  Value *Pred = nullptr; // Exact disjoint i1 predicate (populated on demand)
  SmallVector<ConstantInt *, 8> SwitchCases;
  bool HasSwitchDefault = false;

  bool isSingleBB() const { return CanMerge && RegionBlocks.size() == 1; }
  bool isMultiBlockRegion() const { return CanMerge && RegionBlocks.size() >= 2; }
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

/// Extract a valid acyclic single-entry SESE arm region rooted at Cand whose
/// only external exit is JoinBB (with at most MultiWayMaxRegionArmBlocks
/// blocks). A 1-block result is identical to isValidLeafArm.
static bool extractValidArmRegion(BasicBlock *Cand, BasicBlock *ExpectedPred,
                                  BasicBlock *JoinBB,
                                  SmallVectorImpl<BasicBlock *> &OutBlocks,
                                  bool AllowMultipleEdgesFromPred = false) {
  OutBlocks.clear();
  if (!Cand || Cand == JoinBB || Cand->hasAddressTaken())
    return false;
  if (AllowMultipleEdgesFromPred) {
    if (Cand->getUniquePredecessor() != ExpectedPred)
      return false;
  } else {
    if (Cand->getSinglePredecessor() != ExpectedPred)
      return false;
  }
  if (isa<PHINode>(Cand->begin()))
    return false;

  // Fast path: single leaf BB jumping directly to JoinBB.
  if (auto *BI = dyn_cast<BranchInst>(Cand->getTerminator())) {
    if (BI->isUnconditional() && BI->getSuccessor(0) == JoinBB) {
      if (!isValidLeafArm(Cand, ExpectedPred, JoinBB,
                          AllowMultipleEdgesFromPred))
        return false;
      OutBlocks.push_back(Cand);
      return true;
    }
  }

  unsigned MaxBlocks = MultiWayMaxRegionArmBlocks.getValue();
  if (MaxBlocks < 2)
    return false;

  SmallPtrSet<BasicBlock *, 16> RegionSet;
  SmallVector<BasicBlock *, 16> BFS;
  RegionSet.insert(Cand);
  BFS.push_back(Cand);

  for (unsigned Idx = 0; Idx < BFS.size(); ++Idx) {
    BasicBlock *BB = BFS[Idx];
    if (BB->hasAddressTaken())
      return false;
    auto *BI = dyn_cast<BranchInst>(BB->getTerminator());
    if (!BI)
      return false;
    if (BI->isConditional() && BI->getSuccessor(0) == BI->getSuccessor(1))
      return false;
    for (unsigned S = 0; S < BI->getNumSuccessors(); ++S) {
      BasicBlock *Succ = BI->getSuccessor(S);
      if (Succ == JoinBB)
        continue;
      if (Succ == Cand)
        return false; // Backedge to entry -> cyclic
      if (RegionSet.insert(Succ).second) {
        if (RegionSet.size() > MaxBlocks)
          return false;
        BFS.push_back(Succ);
      }
    }
  }

  // Verify closed predecessors and compute topological order via Kahn's algorithm.
  DenseMap<BasicBlock *, unsigned> InDeg;
  for (BasicBlock *BB : BFS) {
    if (BB == Cand) {
      for (BasicBlock *Pred : predecessors(BB)) {
        if (RegionSet.count(Pred))
          return false;
      }
      InDeg[BB] = 0;
      continue;
    }
    unsigned Deg = 0;
    for (BasicBlock *Pred : predecessors(BB)) {
      if (!RegionSet.count(Pred))
        return false; // External entry into interior block
      ++Deg;
    }
    if (Deg == 0)
      return false;
    InDeg[BB] = Deg;
  }

  SmallVector<BasicBlock *, 16> Topo;
  Topo.push_back(Cand);
  for (unsigned Idx = 0; Idx < Topo.size(); ++Idx) {
    BasicBlock *BB = Topo[Idx];
    auto *BI = cast<BranchInst>(BB->getTerminator());
    for (unsigned S = 0; S < BI->getNumSuccessors(); ++S) {
      BasicBlock *Succ = BI->getSuccessor(S);
      if (Succ == JoinBB)
        continue;
      auto It = InDeg.find(Succ);
      if (It != InDeg.end() && It->second > 0) {
        if (--It->second == 0)
          Topo.push_back(Succ);
      }
    }
  }
  if (Topo.size() != BFS.size())
    return false; // Contains an internal cycle

  // Verify no token types and no SSA uses escaping outside RegionSet except
  // PHINodes in JoinBB.
  for (BasicBlock *BB : Topo) {
    for (Instruction &I : *BB) {
      if (I.isTerminator())
        continue;
      if (I.getType()->isTokenTy())
        return false;
      for (User *U : I.users()) {
        auto *UI = dyn_cast<Instruction>(U);
        if (!UI)
          return false;
        if (RegionSet.count(UI->getParent()))
          continue;
        if (UI->getParent() == JoinBB && isa<PHINode>(UI))
          continue;
        return false;
      }
    }
  }

  OutBlocks.assign(Topo.begin(), Topo.end());
  return true;
}

/// Check if two multi-block acyclic SESE region arms (in topological order)
/// are structurally isomorphic (allowing conditional branch polarity flips).
/// Populates MatchedB[i] (the block in B corresponding to BlocksA[i]) and
/// FlipB[i] (whether B's conditional branch at i is polarity-flipped vs A).
static bool matchIsomorphicRegions(const SmallVectorImpl<BasicBlock *> &BlocksA,
                                   const SmallVectorImpl<BasicBlock *> &BlocksB,
                                   BasicBlock *JoinBB,
                                   SmallVectorImpl<BasicBlock *> &MatchedB,
                                   SmallVectorImpl<bool> &FlipB) {
  unsigned M = BlocksA.size();
  if (M < 2 || M != BlocksB.size())
    return false;

  DenseMap<BasicBlock *, unsigned> IdxA;
  for (unsigned I = 0; I < M; ++I)
    IdxA[BlocksA[I]] = I;

  SmallVector<BasicBlock *, 8> CurMapB(M, nullptr);
  SmallVector<bool, 8> CurFlip(M, false);
  SmallPtrSet<BasicBlock *, 16> UsedB;
  unsigned Budget = 32;

  std::function<bool(unsigned)> dfs = [&](unsigned I) -> bool {
    if (I == M)
      return true;
    if (Budget == 0)
      return false;
    BasicBlock *BA = BlocksA[I];
    BasicBlock *BB = CurMapB[I];
    if (!BB)
      return false;
    auto *TermA = dyn_cast<BranchInst>(BA->getTerminator());
    auto *TermB = dyn_cast<BranchInst>(BB->getTerminator());
    if (!TermA || !TermB ||
        TermA->getNumSuccessors() != TermB->getNumSuccessors())
      return false;

    auto tryAssign = [&](BasicBlock *SA, BasicBlock *SB,
                         SmallVectorImpl<unsigned> &Added) -> bool {
      if (SA == JoinBB || SB == JoinBB)
        return SA == JoinBB && SB == JoinBB;
      auto It = IdxA.find(SA);
      if (It == IdxA.end())
        return false;
      unsigned TargetIdx = It->second;
      if (CurMapB[TargetIdx] != nullptr)
        return CurMapB[TargetIdx] == SB;
      if (UsedB.count(SB))
        return false;
      CurMapB[TargetIdx] = SB;
      UsedB.insert(SB);
      Added.push_back(TargetIdx);
      return true;
    };

    auto rollback = [&](const SmallVectorImpl<unsigned> &Added) {
      for (unsigned K : Added) {
        UsedB.erase(CurMapB[K]);
        CurMapB[K] = nullptr;
      }
    };

    if (TermA->isUnconditional()) {
      SmallVector<unsigned, 2> Added;
      if (!tryAssign(TermA->getSuccessor(0), TermB->getSuccessor(0), Added)) {
        rollback(Added);
        return false;
      }
      CurFlip[I] = false;
      if (dfs(I + 1))
        return true;
      rollback(Added);
      return false;
    }

    // Conditional branch: try unflipped first, then flipped.
    for (int FlipMode = 0; FlipMode < 2; ++FlipMode) {
      if (Budget == 0)
        return false;
      --Budget;
      bool DoFlip = (FlipMode == 1);
      BasicBlock *SB0 = TermB->getSuccessor(DoFlip ? 1 : 0);
      BasicBlock *SB1 = TermB->getSuccessor(DoFlip ? 0 : 1);
      SmallVector<unsigned, 2> Added;
      if (tryAssign(TermA->getSuccessor(0), SB0, Added) &&
          tryAssign(TermA->getSuccessor(1), SB1, Added)) {
        CurFlip[I] = DoFlip;
        if (dfs(I + 1))
          return true;
      }
      rollback(Added);
    }
    return false;
  };

  CurMapB[0] = BlocksB[0];
  UsedB.insert(BlocksB[0]);
  if (!dfs(0))
    return false;

  for (unsigned I = 0; I < M; ++I)
    if (!CurMapB[I])
      return false;

  MatchedB.assign(CurMapB.begin(), CurMapB.end());
  FlipB.assign(CurFlip.begin(), CurFlip.end());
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
          SmallVector<BasicBlock *, 8> TmpBlocks;
          if (OtherSucc == JoinBB ||
              extractValidArmRegion(OtherSucc, SinglePred, JoinBB, TmpBlocks))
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

  auto isValidNextDispatch = [&](BasicBlock *Next, BasicBlock *Pred) -> bool {
    if (!Next || Next == JoinBB || SeenDispatch.count(Next))
      return false;
    if (Next->getSinglePredecessor() != Pred)
      return false;
    if (!isPureDispatchBlock(Next))
      return false;
    auto *NBI = dyn_cast<BranchInst>(Next->getTerminator());
    return NBI && NBI->isConditional();
  };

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

    bool S0IsLeaf = (S0 == JoinBB) || isValidLeafArm(S0, CurBB, JoinBB);
    bool S1IsLeaf = (S1 == JoinBB) || isValidLeafArm(S1, CurBB, JoinBB);

    auto makeArm = [&](BasicBlock *Entry,
                       const SmallVectorImpl<BasicBlock *> &RegBlocks) {
      MultiWayArm A;
      A.LeafBB = (Entry == JoinBB) ? nullptr : Entry;
      A.ParentDispatchBB = CurBB;
      if (Entry != JoinBB) {
        if (!RegBlocks.empty())
          A.RegionBlocks.assign(RegBlocks.begin(), RegBlocks.end());
        else
          A.RegionBlocks.push_back(Entry);
      }
      return A;
    };

    SmallVector<BasicBlock *, 8> EmptyReg;
    if (S0IsLeaf && S1IsLeaf) {
      // Bottom of the ladder!
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(true);
      Out.Arms.push_back(makeArm(S0, EmptyReg));
      Out.Arms.push_back(makeArm(S1, EmptyReg));
      break;
    }

    bool S0IsDisp = isValidNextDispatch(S0, CurBB);
    bool S1IsDisp = isValidNextDispatch(S1, CurBB);

    if (S0IsLeaf && S1IsDisp) {
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(true);
      Out.Arms.push_back(makeArm(S0, EmptyReg));
      CurBB = S1;
      continue;
    }
    if (S1IsLeaf && S0IsDisp) {
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(false);
      Out.Arms.push_back(makeArm(S1, EmptyReg));
      CurBB = S0;
      continue;
    }

    // Check multi-block acyclic SESE region arms (preferring pure dispatch
    // descent whenever one side is a pure dispatch block).
    SmallVector<BasicBlock *, 8> Reg0, Reg1;
    bool S0IsReg = !S0IsLeaf && !S0IsDisp &&
                   extractValidArmRegion(S0, CurBB, JoinBB, Reg0);
    bool S1IsReg = !S1IsLeaf && !S1IsDisp &&
                   extractValidArmRegion(S1, CurBB, JoinBB, Reg1);

    if (S0IsReg && S1IsDisp) {
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(true);
      Out.Arms.push_back(makeArm(S0, Reg0));
      CurBB = S1;
    } else if (S1IsReg && S0IsDisp) {
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(false);
      Out.Arms.push_back(makeArm(S1, Reg1));
      CurBB = S0;
    } else if ((S0IsLeaf || S0IsReg) && (S1IsLeaf || S1IsReg)) {
      Out.DispatchBBs.push_back(CurBB);
      Out.TakeLeftRawCond.push_back(CurBI->getCondition());
      Out.TakeLeftOnTrue.push_back(true);
      Out.Arms.push_back(makeArm(S0, Reg0));
      Out.Arms.push_back(makeArm(S1, Reg1));
      break;
    } else {
      return false;
    }
  }

  if (Out.Arms.size() < 3 || Out.Arms.size() > MultiWayMaxArms)
    return false;
  Out.ExceededMaxArms = (Out.Arms.size() > IntervalDPMaxArms);

  // Ensure no two arms share any block, and check that JoinBB does not have
  // multiple direct edges from the SAME dispatch block.
  SmallPtrSet<BasicBlock *, 32> SeenArmBlocks;
  SmallPtrSet<BasicBlock *, 16> DirectDispatchToJoin;
  for (const auto &A : Out.Arms) {
    if (A.LeafBB) {
      for (BasicBlock *BB : A.RegionBlocks) {
        if (!SeenArmBlocks.insert(BB).second)
          return false;
      }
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
  SmallPtrSet<BasicBlock *, 32> SeenArmBlocks;
  auto getOrAddArm = [&](BasicBlock *Dest) -> int {
    auto It = DestToArm.find(Dest);
    if (It != DestToArm.end())
      return static_cast<int>(It->second);
    SmallVector<BasicBlock *, 8> RegBlocks;
    if (Dest != JoinBB) {
      if (!extractValidArmRegion(Dest, EntryBB, JoinBB, RegBlocks,
                                 /*AllowMultipleEdgesFromPred=*/true))
        return -1;
      for (BasicBlock *BB : RegBlocks) {
        if (!SeenArmBlocks.insert(BB).second)
          return -1;
      }
    }
    unsigned Idx = Out.Arms.size();
    MultiWayArm Arm;
    Arm.LeafBB = (Dest == JoinBB) ? nullptr : Dest;
    Arm.ParentDispatchBB = EntryBB;
    Arm.RegionBlocks.assign(RegBlocks.begin(), RegBlocks.end());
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
  Out.ExceededMaxArms = (Out.Arms.size() > IntervalDPMaxArms);
  // Step 5.1: Canonical arm order for switch: non-default arms sorted by
  // ascending minimum signed case value, default arm placed last (index N-1).
  // Note: restricting switch clustering to contiguous intervals in this order
  // is an approximation since arbitrary case subsets can share a cluster.
  std::stable_sort(Out.Arms.begin(), Out.Arms.end(),
                   [](const MultiWayArm &A, const MultiWayArm &B) {
                     if (A.IsSwitchDefault != B.IsSwitchDefault)
                       return !A.IsSwitchDefault;
                     if (A.SwitchCases.empty() || B.SwitchCases.empty())
                       return A.SwitchCases.size() > B.SwitchCases.size();
                     const APInt *MinA = &A.SwitchCases[0]->getValue();
                     for (ConstantInt *C : A.SwitchCases)
                       if (C->getValue().slt(*MinA))
                         MinA = &C->getValue();
                     const APInt *MinB = &B.SwitchCases[0]->getValue();
                     for (ConstantInt *C : B.SwitchCases)
                       if (C->getValue().slt(*MinB))
                         MinB = &C->getValue();
                     return MinA->slt(*MinB);
                   });
  return true;
}

/// Recursively emit a balanced binary decision tree over contiguous monotonic
/// clusters [Lo..Hi] using the pre-hoisted TakeLeftConds[Clusters[Mid].MaxArmIdx].
static BasicBlock *emitBalancedMonotonicDispatch(
    const SmallVectorImpl<Cluster> &Clusters,
    const SmallVectorImpl<Value *> &TakeLeftConds, unsigned Lo, unsigned Hi,
    BasicBlock *InsertBefore, Function *F, BasicBlock *RootBB,
    DARMProfileInfo *Profile,
    const std::function<double(const SmallVectorImpl<unsigned> &)>
        &ComputeArmsWaves) {
  if (Lo == Hi)
    return Clusters[Lo].EntryBB;

  unsigned Mid = Lo + (Hi - Lo) / 2;
  BasicBlock *NodeBB =
      RootBB ? RootBB
             : BasicBlock::Create(F->getContext(), "mw.disp", F, InsertBefore);
  BasicBlock *LeftTarget = emitBalancedMonotonicDispatch(
      Clusters, TakeLeftConds, Lo, Mid, InsertBefore, F, nullptr, Profile,
      ComputeArmsWaves);
  BasicBlock *RightTarget = emitBalancedMonotonicDispatch(
      Clusters, TakeLeftConds, Mid + 1, Hi, InsertBefore, F, nullptr, Profile,
      ComputeArmsWaves);

  if (Profile && Profile->hasProfile()) {
    SmallVector<unsigned, 16> AllA, LeftA, RightA;
    for (unsigned I = Lo; I <= Hi; ++I) {
      for (unsigned A : Clusters[I].ArmIndices) {
        AllA.push_back(A);
        if (I <= Mid)
          LeftA.push_back(A);
        else
          RightA.push_back(A);
      }
    }
    double NAll = ComputeArmsWaves(AllA);
    double NL = ComputeArmsWaves(LeftA);
    double NR = ComputeArmsWaves(RightA);
    double NBoth = std::max(0.0, NL + NR - NAll);
    if (NodeBB != RootBB)
      Profile->setBBCount(NodeBB, NAll);
    Profile->setBranchProf(NodeBB, std::max(0.0, NL - NBoth),
                           std::max(0.0, NR - NBoth), NBoth);
  }

  Value *PivotCond = TakeLeftConds[Clusters[Mid].MaxArmIdx];
  DDGB2BMelder::createCleanCondBranch(PivotCond, LeftTarget, RightTarget,
                                      NodeBB);
  return NodeBB;
}

/// Process a single recognized MultiWayPattern using the selected ordering mode.
static bool meldMultiWayPattern(
    MultiWayPattern &Pat, DDGB2BMelder &Melder, const DominatorTree &DT,
    const LoopInfo &LI, const TargetTransformInfo &TTI,
    const GPUDivergenceAnalysis *GPUDA, bool ForceMerging, int *CachedHotPeak,
    SmallPtrSetImpl<BasicBlock *> &ErasedOut,
    DARMProfileInfo *Profile = nullptr, bool SandboxMode = false,
    const SmallVectorImpl<std::pair<unsigned, unsigned>> *ReplayPairs = nullptr,
    double *OutBestEval = nullptr,
    SmallVectorImpl<std::pair<unsigned, unsigned>> *OutWinningPairs = nullptr,
    bool PlanOnly = false, bool SilentLog = false, StringRef OrigFnName = "") {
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

  // Protect hot-loop occupancy from cold-prologue multi-way dispatch hoisting.
  // Per-pair arm merging is already guarded by DDGB2BMelder::planBlockPair's
  // exact live-range occupancy model (PeakVGPRNew vs PeakVGPROrig). Here we
  // only need to check the non-i1 divergent VGPRs introduced by hoisting
  // multi-block ladder dispatch computations (DispatchBBs[1..]) into EntryBB;
  // a single-block SwitchInst (DispatchBBs.size() == 1) hoists 0 VGPRs.
  if (!ForceMerging && Pat.DispatchBBs.size() > 1 &&
      DDGB2BMelder::isColdPathInHotLoopKernel(Pat.EntryBB, &LI)) {
    const DataLayout &DL = F->getParent()->getDataLayout();
    int EstHoistVGPR = 0;
    for (unsigned D = 1; D < Pat.DispatchBBs.size(); ++D) {
      for (const Instruction &Inst : *Pat.DispatchBBs[D]) {
        if (Inst.isTerminator() || Inst.getType()->isVoidTy())
          continue;
        if (GPUDA && GPUDA->isUniform(Inst))
          continue;
        EstHoistVGPR += DDGB2BMelder::getVGPRSlots(Inst.getType(), DL);
      }
    }
    if (EstHoistVGPR > 0 &&
        DDGB2BMelder::shouldProtectColdPathOccupancy(
            Pat.EntryBB, EstHoistVGPR, 0, &DT, &LI, GPUDA, CachedHotPeak)) {
      INFO << "MultiWayMelder: skipping cold-path pattern at %"
           << Pat.EntryBB->getName() << " to protect hot-loop occupancy\n";
      return false;
    }
  }

  const DARMCostModel &CM = getDARMCostModel();
  const bool IsNVPTX =
      F->getParent() && Triple(F->getParent()->getTargetTriple()).isNVPTX();
  const bool HasProf = (Profile && Profile->hasProfile());
  const double DefaultP = getDARMDefaultDivProb();
  const double EntryWaves =
      HasProf ? Profile->getBBCount(Pat.EntryBB, 0.0) : 1.0;

  if (!ForceMerging && HasProf && EntryWaves <= 0.0)
    return false;

  // Precompute exact per-arm wavefront counts and N x N pairwise joint matrix
  // before any IR mutation so both dispatch-tree evaluation and synthetic
  // mw.stub / mw.disp DARMProfileInfo registration use identical counts.
  SmallVector<double, 16> OrigArmCount(N, 0.0);
  SmallVector<SmallVector<double, 16>, 16> OrigArmJoint(
      N, SmallVector<double, 16>(N, 0.0));
  double SumNonEmptyArmWaves = 0.0;
  for (unsigned I = 0; I < N; ++I) {
    if (!HasProf) {
      OrigArmCount[I] = 0.5 * (1.0 + DefaultP);
      continue;
    }
    if (Pat.Arms[I].LeafBB) {
      OrigArmCount[I] =
          Profile->getBBCount(Pat.Arms[I].RegionBlocks.front(), 0.0);
      SumNonEmptyArmWaves += OrigArmCount[I];
    } else if (!Pat.IsSwitch && Pat.Arms[I].ParentDispatchBB) {
      DARMBranchProf BP;
      if (Profile->getBranchProf(Pat.Arms[I].ParentDispatchBB, BP)) {
        auto *Br = dyn_cast<BranchInst>(
            Pat.Arms[I].ParentDispatchBB->getTerminator());
        if (Br && Br->isConditional()) {
          OrigArmCount[I] =
              (Br->getSuccessor(0) == Pat.JoinBB) ? BP.nL() : BP.nR();
        }
      }
    }
  }
  if (HasProf && Pat.IsSwitch) {
    for (unsigned I = 0; I < N; ++I) {
      if (!Pat.Arms[I].LeafBB)
        OrigArmCount[I] = std::max(0.0, EntryWaves - SumNonEmptyArmWaves);
    }
  }

  double OuterPBoth = DefaultP;
  if (HasProf && EntryWaves > 0.0) {
    DARMBranchProf EntryBP;
    if (Profile->getBranchProf(Pat.EntryBB, EntryBP) && EntryBP.total() > 0.0)
      OuterPBoth = EntryBP.Both / EntryBP.total();
    else
      OuterPBoth = 1.0;
  }

  for (unsigned I = 0; I < N; ++I) {
    OrigArmJoint[I][I] = OrigArmCount[I];
    for (unsigned J = I + 1; J < N; ++J) {
      double JVal = 0.0;
      if (!HasProf) {
        JVal = DefaultP;
      } else {
        bool FoundJ = false;
        if (Pat.Arms[I].LeafBB && Pat.Arms[J].LeafBB) {
          FoundJ = Profile->getJointCount(Pat.Arms[I].RegionBlocks.front(),
                                          Pat.Arms[J].RegionBlocks.front(),
                                          JVal);
        }
        if (!FoundJ && !Pat.IsSwitch && J == I + 1 && J == N - 1 &&
            Pat.Arms[I].ParentDispatchBB) {
          DARMBranchProf BP;
          if (Profile->getBranchProf(Pat.Arms[I].ParentDispatchBB, BP)) {
            JVal = BP.Both;
            FoundJ = true;
          }
        }
        if (!FoundJ) {
          double MinIJ = std::min(OrigArmCount[I], OrigArmCount[J]);
          double Est = std::min(MinIJ, OuterPBoth * MinIJ);
          double FrechetLB =
              std::max(0.0, OrigArmCount[I] + OrigArmCount[J] - EntryWaves);
          JVal = std::max(Est, FrechetLB);
        }
      }
      OrigArmJoint[I][J] = OrigArmJoint[J][I] =
          std::min({JVal, OrigArmCount[I], OrigArmCount[J]});
    }
  }

  // Exact/bounded wavefront union count for any subset of original arms.
  std::function<double(const SmallVectorImpl<unsigned> &)> ComputeArmsWaves =
      [&](const SmallVectorImpl<unsigned> &Arms) -> double {
    if (Arms.empty())
      return 0.0;
    if (!HasProf)
      return 1.0;
    if (Arms.size() >= N)
      return EntryWaves;
    double U = 0.0;
    for (unsigned Idx = 0; Idx < Arms.size(); ++Idx) {
      unsigned A = Arms[Idx];
      double NA = OrigArmCount[A];
      if (Idx == 0) {
        U = NA;
        continue;
      }
      double SumJ = 0.0;
      for (unsigned Prev = 0; Prev < Idx; ++Prev)
        SumJ += OrigArmJoint[A][Arms[Prev]];
      double Overlap = std::min({NA, U, SumJ});
      double FrechetOverlap = std::max(0.0, U + NA - EntryWaves);
      Overlap = std::max(Overlap, FrechetOverlap);
      U = std::min(EntryWaves, std::max(U, U + NA - Overlap));
    }
    return U;
  };

  struct ClusterMeta {
    SmallVector<unsigned, 8> ArmIndices;
    unsigned MinArmIdx = 0;
    unsigned MaxArmIdx = 0;
    bool IsContiguous = true;
    bool IsStub = false;
    bool HasSwitchDefault = false;
  };

  auto computeDispatchAndPredCost =
      [&](const SmallVectorImpl<ClusterMeta> &MCs, double &OutDispCost,
          double &OutPredCost) {
        OutDispCost = 0.0;
        OutPredCost = 0.0;
        unsigned K = MCs.size();

        bool AllContigMono = Pat.IsMonotonicLadder;
        if (AllContigMono) {
          unsigned ExpMin = 0;
          for (const auto &C : MCs) {
            if (!C.IsContiguous || C.MinArmIdx != ExpMin) {
              AllContigMono = false;
              break;
            }
            ExpMin = C.MaxArmIdx + 1;
          }
          if (ExpMin != N)
            AllContigMono = false;
        }

        auto evalDispatchBranchCost = [&](const SmallVectorImpl<unsigned> &LArms,
                                          const SmallVectorImpl<unsigned> &RArms,
                                          bool OneWay) -> double {
          SmallVector<unsigned, 16> AllArms;
          AllArms.append(LArms.begin(), LArms.end());
          AllArms.append(RArms.begin(), RArms.end());
          double NNode = ComputeArmsWaves(AllArms);
          if (OneWay)
            return NNode * CM.CostSplit1Way;
          double NBoth = 0.0;
          if (!HasProf) {
            NBoth = DefaultP;
          } else {
            double NL = ComputeArmsWaves(LArms);
            double NR = ComputeArmsWaves(RArms);
            NBoth = std::min({NL, NR, std::max(0.0, NL + NR - NNode)});
          }
          return NBoth * CM.CostSplit2Way +
                 std::max(0.0, NNode - NBoth) * CM.CostSplit1Way;
        };

        // 1. Residual dispatch-tree branch cost (matches Section 4 emission 1:1)
        if (K >= 2) {
          if (AllContigMono) {
            std::function<double(unsigned, unsigned)> recTree =
                [&](unsigned Lo, unsigned Hi) -> double {
              if (Lo >= Hi)
                return 0.0;
              unsigned Mid = Lo + (Hi - Lo) / 2;
              SmallVector<unsigned, 16> LArms, RArms;
              for (unsigned I = Lo; I <= Mid; ++I)
                LArms.append(MCs[I].ArmIndices.begin(),
                             MCs[I].ArmIndices.end());
              for (unsigned I = Mid + 1; I <= Hi; ++I)
                RArms.append(MCs[I].ArmIndices.begin(),
                             MCs[I].ArmIndices.end());
              bool OneWay = (Lo == Mid && MCs[Lo].IsStub) ||
                            (Mid + 1 == Hi && MCs[Hi].IsStub);
              double Here = evalDispatchBranchCost(LArms, RArms, OneWay);
              return Here + recTree(Lo, Mid) + recTree(Mid + 1, Hi);
            };
            OutDispCost = recTree(0, K - 1);
          } else if (Pat.IsSwitch) {
            // Order non-default clusters first, default cluster last
            SmallVector<unsigned, 16> Order;
            int DefIdx = -1;
            for (unsigned I = 0; I < K; ++I) {
              if (MCs[I].HasSwitchDefault && DefIdx < 0)
                DefIdx = static_cast<int>(I);
              else
                Order.push_back(I);
            }
            if (DefIdx >= 0)
              Order.push_back(static_cast<unsigned>(DefIdx));
            for (unsigned M = 0; M + 1 < K; ++M) {
              SmallVector<unsigned, 16> LArms(MCs[Order[M]].ArmIndices.begin(),
                                              MCs[Order[M]].ArmIndices.end());
              SmallVector<unsigned, 16> RArms;
              for (unsigned J = M + 1; J < K; ++J)
                RArms.append(MCs[Order[J]].ArmIndices.begin(),
                             MCs[Order[J]].ArmIndices.end());
              bool OneWay =
                  MCs[Order[M]].IsStub ||
                  (M + 2 == K && MCs[Order[M + 1]].IsStub);
              OutDispCost += evalDispatchBranchCost(LArms, RArms, OneWay);
            }
          } else {
            // General non-contiguous ladder: sorted largest cluster first
            SmallVector<unsigned, 16> Order;
            for (unsigned I = 0; I < K; ++I)
              Order.push_back(I);
            std::stable_sort(Order.begin(), Order.end(),
                             [&](unsigned A, unsigned B) {
                               return MCs[A].ArmIndices.size() >
                                      MCs[B].ArmIndices.size();
                             });
            for (unsigned M = 0; M + 1 < K; ++M) {
              SmallVector<unsigned, 16> LArms(MCs[Order[M]].ArmIndices.begin(),
                                              MCs[Order[M]].ArmIndices.end());
              SmallVector<unsigned, 16> RArms;
              for (unsigned J = M + 1; J < K; ++J)
                RArms.append(MCs[Order[J]].ArmIndices.begin(),
                             MCs[Order[J]].ArmIndices.end());
              bool OneWay =
                  MCs[Order[M]].IsStub ||
                  (M + 2 == K && MCs[Order[M + 1]].IsStub);
              OutDispCost += evalDispatchBranchCost(LArms, RArms, OneWay);
            }
          }
        }

        // 2. Synthesized EntryBB cluster-predicate cost (mw.cl.or / mw.pref /
        //    mw.arm / mw.ft / mw.def), priced at existing NonFoldableFlipXorCost
        //    (1.0 per 1-bit scalar boolean op) x EntryWaves.
        unsigned ExtraPredOps = 0;
        if (Pat.IsSwitch) {
          for (const auto &C : MCs) {
            if (C.ArmIndices.size() >= 2) {
              ExtraPredOps += (C.ArmIndices.size() - 1); // mw.cl.or
              if (C.HasSwitchDefault)
                ExtraPredOps += 1; // mw.def
            }
          }
        } else if (!AllContigMono) {
          unsigned MaxPrefixK = 0;
          int MaxArmPredIdx = -1;
          // Clusters that require a materialized predicate:
          // - Any merged cluster (|C| >= 2) for internal select / dispatch
          // - Any cluster in the first K-1 sorted slots of general mw.disp
          SmallVector<bool, 16> NeedsPred(K, false);
          for (unsigned I = 0; I < K; ++I)
            if (MCs[I].ArmIndices.size() >= 2)
              NeedsPred[I] = true;
          if (K >= 2) {
            SmallVector<unsigned, 16> Order;
            for (unsigned I = 0; I < K; ++I)
              Order.push_back(I);
            std::stable_sort(Order.begin(), Order.end(),
                             [&](unsigned A, unsigned B) {
                               return MCs[A].ArmIndices.size() >
                                      MCs[B].ArmIndices.size();
                             });
            for (unsigned M = 0; M + 1 < K; ++M)
              NeedsPred[Order[M]] = true;
          }
          for (unsigned I = 0; I < K; ++I) {
            if (!NeedsPred[I])
              continue;
            const auto &C = MCs[I];
            if (C.IsContiguous && C.MinArmIdx == 0) {
              if (C.MaxArmIdx + 1 < N)
                MaxPrefixK = std::max(MaxPrefixK, C.MaxArmIdx);
            } else {
              MaxArmPredIdx =
                  std::max(MaxArmPredIdx, static_cast<int>(C.MaxArmIdx));
              if (C.ArmIndices.size() >= 2)
                ExtraPredOps += (C.ArmIndices.size() - 1); // mw.cl.or
            }
          }
          ExtraPredOps += MaxPrefixK; // mw.pref
          if (MaxArmPredIdx >= 1) {
            unsigned ArmAnds =
                std::min<unsigned>(static_cast<unsigned>(MaxArmPredIdx), N - 2);
            unsigned FtAnds =
                (MaxArmPredIdx >= 2)
                    ? std::min<unsigned>(static_cast<unsigned>(MaxArmPredIdx - 1),
                                         N - 2)
                    : 0;
            ExtraPredOps += ArmAnds + FtAnds; // mw.arm + mw.ft
          }
          // Count synthesized mw.not inversions emitted by Section 2 for any
          // condition referenced by PrefixOr or ArmPreds.
          int MaxUsedCondIdx = std::max(static_cast<int>(MaxPrefixK),
                                        std::min<int>(MaxArmPredIdx,
                                                      static_cast<int>(N) - 2));
          if (MaxPrefixK == 0 && MaxArmPredIdx < 0) {
            // Check if any cluster needs TakeLeftConds[0] directly
            for (unsigned I = 0; I < K; ++I)
              if (NeedsPred[I] && MCs[I].IsContiguous && MCs[I].MinArmIdx == 0 &&
                  MCs[I].MaxArmIdx == 0)
                MaxUsedCondIdx = std::max(MaxUsedCondIdx, 0);
          }
          for (int CI = 0; CI <= MaxUsedCondIdx &&
                           CI < static_cast<int>(Pat.TakeLeftOnTrue.size());
               ++CI) {
            if (!Pat.TakeLeftOnTrue[CI]) {
              Value *TmpRaw = Pat.TakeLeftRawCond[CI];
              if (!DDGB2BMelder::stripNotCondition(TmpRaw))
                ExtraPredOps += 1; // mw.not
            }
          }
        }
        OutPredCost = EntryWaves * CM.NonFoldableFlipXorCost *
                      static_cast<double>(ExtraPredOps);
      };

  // Compute exact original pattern dispatch branch cost and hoisted dispatch
  // speculation cost (before any IR mutation).
  SmallVector<ClusterMeta, 16> InitMeta(N);
  for (unsigned I = 0; I < N; ++I) {
    InitMeta[I].ArmIndices.push_back(I);
    InitMeta[I].MinArmIdx = I;
    InitMeta[I].MaxArmIdx = I;
    InitMeta[I].IsContiguous = true;
    InitMeta[I].IsStub = (Pat.Arms[I].LeafBB == nullptr);
    InitMeta[I].HasSwitchDefault = Pat.Arms[I].IsSwitchDefault;
  }

  double OrigDispatchCost = 0.0;
  double HoistSpecCost = 0.0;
  if (Pat.IsSwitch) {
    double UnusedPred = 0.0;
    computeDispatchAndPredCost(InitMeta, OrigDispatchCost, UnusedPred);
  } else {
    for (unsigned D = 0; D < Pat.DispatchBBs.size(); ++D) {
      std::pair<double, double> BrC =
          HasProf ? Profile->getOuterBranchCounts(Pat.DispatchBBs[D])
                  : std::make_pair(1.0, DefaultP);
      double NBr = BrC.first;
      double NBrBoth = std::min(NBr, BrC.second);
      bool LeftNonEmpty = (Pat.Arms[D].LeafBB != nullptr);
      bool RightNonEmpty =
          (D + 1 < Pat.DispatchBBs.size()) || (Pat.Arms[N - 1].LeafBB != nullptr);
      bool TwoWay = LeftNonEmpty && RightNonEmpty;
      if (TwoWay) {
        OrigDispatchCost += NBrBoth * CM.CostSplit2Way +
                            std::max(0.0, NBr - NBrBoth) * CM.CostSplit1Way;
      } else {
        OrigDispatchCost += NBr * CM.CostSplit1Way;
      }
      if (D >= 1 && HasProf) {
        double ExtraW = std::max(0.0, EntryWaves - NBr);
        if (ExtraW > 0.0) {
          for (const Instruction &Inst : *Pat.DispatchBBs[D]) {
            if (Inst.isTerminator())
              continue;
            HoistSpecCost += ExtraW * Melder.getInstructionBenefit(&Inst);
          }
        }
      }
    }
  }

  MultiWayOrderMode Mode = MultiWayMode.getValue();
  const DataLayout &DL = F->getParent()->getDataLayout();

  // In Auto mode (default), plan the optimal clustering trajectory in a
  // read-only sandbox clone FIRST so that:
  //   1. Residual mw.disp dispatch tree + mw.cl.or predicate costs + hoisted
  //      speculation cost are priced by the unified evaluate() at every step;
  //   2. We never mutate F if no clustering clears MinNetGainThreshold;
  //   3. One-time predicate setup costs (ensureArmPreds) don't prematurely stop
  //      a multi-step trajectory whose global argmax K* is strictly profitable.
  SmallVector<std::pair<unsigned, unsigned>, 16> PlannedWinPairs;
  double PlannedBestEval = 0.0;
  const SmallVectorImpl<std::pair<unsigned, unsigned>> *ActiveReplayPairs =
      ReplayPairs;
  if ((Mode == MultiWayOrderMode::Auto || PlanOnly) && !SandboxMode &&
      !ReplayPairs) {
    ValueToValueMapTy VMap;
    Function *TmpF = CloneFunction(F, VMap);
    DARMProfileInfo TmpProfile;
    if (Profile && Profile->hasProfile())
      TmpProfile = Profile->cloneViaVMap(VMap);

    auto mapBB = [&](BasicBlock *BB) -> BasicBlock * {
      if (!BB)
        return nullptr;
      auto It = VMap.find(BB);
      return (It != VMap.end())
                 ? dyn_cast_or_null<BasicBlock>(static_cast<Value *>(It->second))
                 : nullptr;
    };
    auto mapVal = [&](Value *V) -> Value * {
      if (!V)
        return nullptr;
      auto It = VMap.find(V);
      return (It != VMap.end()) ? static_cast<Value *>(It->second) : V;
    };

    MultiWayPattern TmpPat;
    TmpPat.EntryBB = mapBB(Pat.EntryBB);
    TmpPat.JoinBB = mapBB(Pat.JoinBB);
    TmpPat.IsSwitch = Pat.IsSwitch;
    TmpPat.IsMonotonicLadder = Pat.IsMonotonicLadder;
    TmpPat.SwitchKey = mapVal(Pat.SwitchKey);
    for (BasicBlock *DB : Pat.DispatchBBs)
      TmpPat.DispatchBBs.push_back(mapBB(DB));
    for (Value *C : Pat.TakeLeftRawCond)
      TmpPat.TakeLeftRawCond.push_back(mapVal(C));
    TmpPat.TakeLeftOnTrue = Pat.TakeLeftOnTrue;
    for (const auto &Arm : Pat.Arms) {
      MultiWayArm TA;
      TA.LeafBB = mapBB(Arm.LeafBB);
      for (BasicBlock *RB : Arm.RegionBlocks)
        TA.RegionBlocks.push_back(mapBB(RB));
      TA.ParentDispatchBB = mapBB(Arm.ParentDispatchBB);
      TA.SwitchCases = Arm.SwitchCases;
      TA.IsSwitchDefault = Arm.IsSwitchDefault;
      TmpPat.Arms.push_back(std::move(TA));
    }

    DominatorTree TmpDT(*TmpF);
    LoopInfo TmpLI(TmpDT);
    TargetLibraryInfoImpl TLII(Triple(TmpF->getParent()->getTargetTriple()));
    TargetLibraryInfo TmpTLI(TLII);
    AssumptionCache TmpAC(*TmpF);
    BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF, TmpTLI,
                         TmpAC, &TmpDT);
    AAResults TmpAA(TmpTLI);
    TmpAA.addAAResult(TmpBAA);

    DDGB2BMelder TmpMelder(&TTI, nullptr, &TmpAA, &TmpDT, &TmpLI);
    StringRef HashFn = OrigFnName.empty() ? F->getName() : OrigFnName;
    TmpMelder.setSilentDryRun(true, HashFn);
    if (TmpProfile.hasProfile())
      TmpMelder.setProfile(&TmpProfile);

    SmallPtrSet<BasicBlock *, 32> TmpErased;
    int TmpHotPeak = CachedHotPeak ? *CachedHotPeak : -1;
    meldMultiWayPattern(TmpPat, TmpMelder, TmpDT, TmpLI, TTI, nullptr,
                        ForceMerging, &TmpHotPeak, TmpErased,
                        TmpProfile.hasProfile() ? &TmpProfile : nullptr,
                        /*SandboxMode=*/true, /*ReplayPairs=*/nullptr,
                        &PlannedBestEval, &PlannedWinPairs,
                        /*PlanOnly=*/false, /*SilentLog=*/true, HashFn);
    TmpF->eraseFromParent();

    if (PlannedWinPairs.empty() ||
        (!ForceMerging && !CM.isProfitableGain(PlannedBestEval))) {
      if (OutBestEval)
        *OutBestEval = PlannedBestEval;
      return false;
    }
    if (OutBestEval)
      *OutBestEval = PlannedBestEval;
    if (OutWinningPairs)
      *OutWinningPairs = PlannedWinPairs;
    if (PlanOnly)
      return true;
    ActiveReplayPairs = &PlannedWinPairs;
  }

  auto dummyCond = ConstantInt::getTrue(Type::getInt1Ty(Ctx));

  struct RegionMergePlan {
    bool Valid = false;
    bool HasMatch = false;
    double NetGain = -1e9;
    double SumBlockGain = 0.0;
    double ExtraSelectCost = 0.0;
    SmallVector<BasicBlock *, 8> MatchedB;
    SmallVector<bool, 8> FlipB;
    SmallVector<B2BPlan, 8> BlockPlans;
  };

  auto planRegionArmPair = [&](const SmallVectorImpl<BasicBlock *> &BlocksA,
                               const SmallVectorImpl<BasicBlock *> &BlocksB,
                               Value *CondVal) -> RegionMergePlan {
    RegionMergePlan RP;
    if (BlocksA.size() < 2 || BlocksA.size() != BlocksB.size())
      return RP;
    if (!matchIsomorphicRegions(BlocksA, BlocksB, Pat.JoinBB, RP.MatchedB,
                                RP.FlipB))
      return RP;

    unsigned M = BlocksA.size();
    RP.BlockPlans.reserve(M);
    unsigned TotalMerged = 0;
    double SumBlockGain = 0.0;
    double ExtraSelectCost = 0.0;

    const DARMCostModel &CM = getDARMCostModel();
    const bool IsNVPTX =
        F->getParent() &&
        Triple(F->getParent()->getTargetTriple()).isNVPTX();
    for (unsigned K = 0; K < M; ++K) {
      BasicBlock *BA = BlocksA[K];
      BasicBlock *BB = RP.MatchedB[K];
      B2BPlan BP = Melder.planBlockPair(BA, BB, Pat.EntryBB, CondVal,
                                        /*ExplicitMergeBB=*/nullptr);
      if (BP.Cost.NumBranch1Way + BP.Cost.NumBranch2Way > 1)
        return RP;
      TotalMerged += BP.Cost.NumMerged;
      SumBlockGain += BP.Cost.getNetGain();
      double NM = BP.Cost.NMergedCount;

      // Track merged instruction pairs in this block to avoid overcharging
      // JoinBB PHI selects or branch condition selects on already-unified vals.
      DenseSet<std::pair<const Value *, const Value *>> MergedPairs;
      for (const auto &Seg : BP.Segments) {
        if (Seg.IsBranch)
          continue;
        for (const auto &St : Seg.SharedSteps) {
          if (St.StepKind == B2BStep::MERGE)
            MergedPairs.insert({St.LeftI, St.RightI});
        }
      }

      auto *TermA = cast<BranchInst>(BA->getTerminator());
      auto *TermB = cast<BranchInst>(BB->getTerminator());
      if (TermA->isConditional()) {
        Value *CA = TermA->getCondition();
        Value *CB = TermB->getCondition();
        double BrSel = 0.0, BrFlip = 0.0;
        CM.addR2RBranchCondCost(CA, CB, RP.FlipB[K],
                                MergedPairs.count({CA, CB}) != 0, DL, IsNVPTX,
                                BrSel, BrFlip);
        ExtraSelectCost += NM * (BrSel + BrFlip);
      }

      bool ExitsToJoin = false;
      for (unsigned S = 0; S < TermA->getNumSuccessors(); ++S) {
        if (TermA->getSuccessor(S) == Pat.JoinBB) {
          ExitsToJoin = true;
          break;
        }
      }
      if (ExitsToJoin) {
        for (PHINode &PN : Pat.JoinBB->phis()) {
          if (PN.getType()->isTokenTy())
            return RP;
          int IdxA = PN.getBasicBlockIndex(BA);
          int IdxB = PN.getBasicBlockIndex(BB);
          if (IdxA >= 0 && IdxB >= 0) {
            Value *VA = PN.getIncomingValue(IdxA);
            Value *VB = PN.getIncomingValue(IdxB);
            if (VA != VB && !MergedPairs.count({VA, VB})) {
              ExtraSelectCost +=
                  NM * CM.getSelectCost(VA, VB, DL, IsNVPTX);
            }
          }
        }
      }

      RP.BlockPlans.push_back(std::move(BP));
    }

    if (TotalMerged == 0)
      return RP;
    RP.SumBlockGain = SumBlockGain;
    RP.ExtraSelectCost = ExtraSelectCost;
    RP.HasMatch = true;
    // Credit eliminating one outer 2-way divergent arm weighted by actual
    // wavefront execution counts.
    double OuterCredit = CM.CostSplit2Way;
    if (Profile) {
      DARMPairCounts EC = Profile->getPairCounts(
          Pat.EntryBB, BlocksA[0], RP.MatchedB[0], /*IsB2B=*/false, 0, 0);
      OuterCredit = EC.NBoth * CM.CostSplit2Way +
                    std::max(0.0, EC.NMerged - EC.NBoth) * CM.CostSplit1Way;
    }
    RP.NetGain = SumBlockGain + OuterCredit - ExtraSelectCost;
    RP.Valid = (RP.NetGain >= DDGB2BMelder::getMinNetGainThreshold());
    return RP;
  };

  auto isPairProfitablePreCheck = [&](unsigned I, unsigned J) -> bool {
    unsigned SizeI = Pat.Arms[I].RegionBlocks.size();
    unsigned SizeJ = Pat.Arms[J].RegionBlocks.size();

    if (SizeI >= 2 || SizeJ >= 2) {
      if (SizeI != SizeJ)
        return false;
      RegionMergePlan RP = planRegionArmPair(Pat.Arms[I].RegionBlocks,
                                             Pat.Arms[J].RegionBlocks,
                                             dummyCond);
      return RP.Valid;
    }

    if (Pat.Arms[I].LeafBB && Pat.Arms[J].LeafBB) {
      B2BPlan P = Melder.planBlockPair(Pat.Arms[I].LeafBB, Pat.Arms[J].LeafBB,
                                       Pat.EntryBB, dummyCond, Pat.JoinBB);
      return P.isProfitable();
    }

    // Two empty direct-to-Join edges have zero instructions to merge; turning a
    // short-circuit boolean ladder into eager MultiWay stubs + selects adds
    // dispatch/select overhead without merging any divergent computation.
    if (!Pat.Arms[I].LeafBB && !Pat.Arms[J].LeafBB)
      return false;

    // At least one arm is a direct edge to JoinBB (would become an empty stub).
    BasicBlock *NonEmpty =
        Pat.Arms[I].LeafBB ? Pat.Arms[I].LeafBB : Pat.Arms[J].LeafBB;
    BasicBlock *PredI = Pat.Arms[I].LeafBB ? Pat.Arms[I].LeafBB
                                           : Pat.Arms[I].ParentDispatchBB;
    BasicBlock *PredJ = Pat.Arms[J].LeafBB ? Pat.Arms[J].LeafBB
                                           : Pat.Arms[J].ParentDispatchBB;
    SmallPtrSet<const Value *, 8> NonEmptyUsed;
    if (NonEmpty) {
      for (const Instruction &Inst : *NonEmpty)
        for (const Use &Op : Inst.operands())
          NonEmptyUsed.insert(Op.get());
    }
    SmallPtrSet<const Value *, 8> SeenExtraLive;
    int ExtraStubVGPR = 0;
    double PhiSelCost = 0.0;
    for (PHINode &PN : Pat.JoinBB->phis()) {
      if (PN.getType()->isTokenTy())
        return false;
      int IdxI = PN.getBasicBlockIndex(PredI);
      int IdxJ = PN.getBasicBlockIndex(PredJ);
      if (IdxI >= 0 && IdxJ >= 0 &&
          PN.getIncomingValue(IdxI) != PN.getIncomingValue(IdxJ)) {
        int Slots = std::max(1, DDGB2BMelder::getVGPRSlots(PN.getType(), DL));
        PhiSelCost += DDGB2BMelder::getCostSelectUnit() * Slots;
        int IdxStub = Pat.Arms[I].LeafBB ? IdxJ : IdxI;
        const Value *VStub = PN.getIncomingValue(IdxStub);
        if (VStub && !isa<Constant>(VStub) && !NonEmptyUsed.count(VStub) &&
            (!GPUDA || !GPUDA->isUniform(*VStub)) &&
            SeenExtraLive.insert(VStub).second) {
          ExtraStubVGPR += DDGB2BMelder::getVGPRSlots(VStub->getType(), DL);
        }
      }
    }

    if (!ForceMerging && ExtraStubVGPR > 0) {
      if (DDGB2BMelder::shouldProtectColdPathOccupancy(
              Pat.EntryBB, ExtraStubVGPR, 0, &DT, &LI, GPUDA, CachedHotPeak))
        return false;
      int LiveIn = DDGB2BMelder::estimateLiveAcrossVGPR(
          Pat.EntryBB, NonEmpty, nullptr, &DT, GPUDA, &LI);
      int TotalNew = LiveIn + (ExtraStubVGPR * 3 + 3) / 4;
      if (DDGB2BMelder::estimateWavesPerSIMD(TotalNew, F) <
          DDGB2BMelder::estimateWavesPerSIMD(LiveIn, F))
        return false;
    }

    if (NonEmpty) {
      unsigned PureCount = 0;
      for (Instruction &Inst : *NonEmpty) {
        if (Inst.isTerminator())
          continue;
        if (!Melder.shouldSpeculateUnmatched(&Inst))
          return false;
        ++PureCount;
      }
      if (PureCount > 6)
        return false;
    }
    // Eliminating 1 divergent 2-way split saves CostSplit2Way; require NetGain
    // to clear MinNetGainThreshold (alpha_spec = 0).
    return (DDGB2BMelder::getCostSplit2Way() - PhiSelCost) >=
           DDGB2BMelder::getMinNetGainThreshold();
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

  if (Mode != MultiWayOrderMode::Auto && !hasAnyProfitablePair())
    return false;

  if (!SandboxMode && !SilentLog) {
    INFO << "MultiWayMelder: transforming " << (Pat.IsSwitch ? "switch" : "ladder")
         << (Pat.IsMonotonicLadder ? " [monotonic]" : " [general]")
         << " at %" << Pat.EntryBB->getName() << " (" << N << " arms -> %"
         << Pat.JoinBB->getName() << ")\n";
  }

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
  // (a k-arm prefix needs only k-1 ORs, 0 NOTs, and 0 ANDs).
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
      C.RegionBlocks.assign(Pat.Arms[I].RegionBlocks.begin(),
                            Pat.Arms[I].RegionBlocks.end());
      C.EntryBB = C.RegionBlocks.front();
      C.ExitBB = C.RegionBlocks.back();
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
      C.RegionBlocks.push_back(Stub);
      C.IsStub = true;
      if (HasProf)
        Profile->setBBCount(Stub, OrigArmCount[I]);
    }
    C.CanMerge = true;
    C.ArmIndices.push_back(I);
    C.MinArmIdx = I;
    C.MaxArmIdx = I;
    C.IsContiguous = true;
    C.SwitchCases.assign(Pat.Arms[I].SwitchCases.begin(),
                         Pat.Arms[I].SwitchCases.end());
    C.HasSwitchDefault = Pat.Arms[I].IsSwitchDefault;
    Clusters.push_back(std::move(C));
  }
  // Register pairwise joint wavefront counts for every synthetic mw.stub so
  // B2B / MultiWay pair lookups involving stubs get exact dynamic counts.
  if (HasProf) {
    for (unsigned I = 0; I < N; ++I) {
      if (!Clusters[I].IsStub)
        continue;
      for (unsigned J = 0; J < N; ++J) {
        if (I == J)
          continue;
        Profile->setJointCount(Clusters[I].EntryBB, Clusters[J].EntryBB,
                               OrigArmJoint[I][J]);
      }
    }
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

  auto finalizeClusterMeta = [&](const Cluster &A, const Cluster &B,
                                 Cluster &OutC) {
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
  };

  // Helper to merge two empty stub clusters A and B into a single stub/select
  // block (merging JoinBB PHI incoming values via select if they differ).
  auto commitStubMerge = [&](Cluster &A, Cluster &B, Value *Cond,
                             Cluster &OutC) -> bool {
    BasicBlock *NewStub = BasicBlock::Create(Ctx, "mw.stub", F, Pat.JoinBB);
    IRBuilder<> SB(NewStub);
    DDGB2BMelder::CleanSelectCache SelCache;
    for (PHINode &PN : Pat.JoinBB->phis()) {
      int IA = PN.getBasicBlockIndex(A.EntryBB);
      int IB = PN.getBasicBlockIndex(B.EntryBB);
      if (IA < 0 && IB < 0)
        continue;
      Value *VA = (IA >= 0) ? PN.getIncomingValue(IA)
                            : UndefValue::get(PN.getType());
      Value *VB = (IB >= 0) ? PN.getIncomingValue(IB)
                            : UndefValue::get(PN.getType());
      Value *MV = DDGB2BMelder::createCleanSelect(Cond, VA, VB, SB,
                                                  "mw.stub.sel", &SelCache);
      if (IA >= 0 && IB >= 0) {
        if (IA > IB) {
          PN.removeIncomingValue(IA, /*DeletePHIIfEmpty=*/false);
          PN.removeIncomingValue(IB, /*DeletePHIIfEmpty=*/false);
        } else {
          PN.removeIncomingValue(IB, /*DeletePHIIfEmpty=*/false);
          PN.removeIncomingValue(IA, /*DeletePHIIfEmpty=*/false);
        }
      } else if (IA >= 0) {
        PN.removeIncomingValue(IA, /*DeletePHIIfEmpty=*/false);
      } else {
        PN.removeIncomingValue(IB, /*DeletePHIIfEmpty=*/false);
      }
      PN.addIncoming(MV, NewStub);
    }
    SB.CreateBr(Pat.JoinBB);
    Melder.markFreshDivergentBlock(NewStub);
    if (HasProf) {
      SmallVector<unsigned, 16> MergedArms;
      MergedArms.append(A.ArmIndices.begin(), A.ArmIndices.end());
      MergedArms.append(B.ArmIndices.begin(), B.ArmIndices.end());
      Profile->recordMergedBlock(NewStub, A.EntryBB, B.EntryBB,
                                 ComputeArmsWaves(MergedArms));
    }

    BlocksToEraseLater.push_back(A.EntryBB);
    BlocksToEraseLater.push_back(B.EntryBB);

    OutC = Cluster();
    OutC.EntryBB = NewStub;
    OutC.ExitBB = NewStub;
    OutC.CanMerge = true;
    OutC.RegionBlocks.push_back(NewStub);
    finalizeClusterMeta(A, B, OutC);
    OutC.IsStub = (NewStub->size() == 1);
    return true;
  };

  // Helper to merge two single-BB clusters A and B and produce a new Cluster.
  auto commitClusterMerge = [&](Cluster &A, Cluster &B,
                                const B2BPlan &Plan, Value *Cond,
                                Cluster &OutC) -> bool {
    BasicBlock *NewEntry = nullptr, *NewExit = nullptr;
    if (!Melder.emitMergedClusterPair(Plan, Cond, Pat.JoinBB, NewEntry,
                                      NewExit))
      return false;
    Melder.markFreshDivergentBlock(NewEntry);
    Melder.markFreshDivergentBlock(NewExit);
    if (Profile) {
      Profile->recordMergedBlock(NewEntry, A.EntryBB, B.EntryBB,
                                 Plan.Cost.NMergedCount);
      if (NewExit != NewEntry)
        Profile->recordMergedBlock(NewExit, A.EntryBB, B.EntryBB,
                                   Plan.Cost.NMergedCount);
    }

    BlocksToEraseLater.push_back(A.EntryBB);
    BlocksToEraseLater.push_back(B.EntryBB);

    OutC = Cluster();
    OutC.EntryBB = NewEntry;
    OutC.ExitBB = NewExit;
    OutC.CanMerge = (NewEntry == NewExit);
    if (OutC.CanMerge)
      OutC.RegionBlocks.push_back(NewEntry);
    finalizeClusterMeta(A, B, OutC);
    return true;
  };

  // Helper to merge two isomorphic multi-block SESE region clusters A and B.
  auto commitRegionClusterMerge = [&](Cluster &A, Cluster &B,
                                      const RegionMergePlan &RPlan,
                                      Value *Cond, Cluster &OutC) -> bool {
    unsigned M = A.RegionBlocks.size();
    if (!RPlan.HasMatch || M < 2 || RPlan.MatchedB.size() != M ||
        RPlan.BlockPlans.size() != M)
      return false;

    DenseMap<BasicBlock *, unsigned> IdxA, IdxB;
    for (unsigned K = 0; K < M; ++K) {
      IdxA[A.RegionBlocks[K]] = K;
      IdxB[RPlan.MatchedB[K]] = K;
    }

    SmallVector<BasicBlock *, 8> NewEntries(M, nullptr);
    SmallVector<BasicBlock *, 8> NewExits(M, nullptr);
    for (unsigned K = 0; K < M; ++K) {
      NewEntries[K] = BasicBlock::Create(Ctx, "mw.reg.bb", F, Pat.JoinBB);
      Melder.markFreshDivergentBlock(NewEntries[K]);
    }

    DenseMap<Value *, Value *> MapL, MapR;
    auto resolveVal = [](Value *V,
                         const DenseMap<Value *, Value *> &Map) -> Value * {
      auto It = Map.find(V);
      return (It != Map.end()) ? It->second : V;
    };

    bool AllClean = true;
    for (unsigned K = 0; K < M; ++K) {
      BasicBlock *BA = A.RegionBlocks[K];
      BasicBlock *BB = RPlan.MatchedB[K];
      BasicBlock *InsertBefore = (K + 1 < M) ? NewEntries[K + 1] : Pat.JoinBB;

      // Materialize any internal PHINodes (e.g. diamond merge block) in
      // NewEntries[K] using already-finished topological predecessors < K.
      if (isa<PHINode>(BA->begin()) || isa<PHINode>(BB->begin())) {
        IRBuilder<> PB(NewEntries[K]);
        SmallVector<PHINode *, 4> EmittedAPhis;
        for (PHINode &PN : BA->phis()) {
          PHINode *NewPN = PB.CreatePHI(PN.getType(), PN.getNumIncomingValues(),
                                        PN.getName() + ".mw");
          for (unsigned P = 0; P < PN.getNumIncomingValues(); ++P) {
            unsigned PredIdx = IdxA[PN.getIncomingBlock(P)];
            NewPN->addIncoming(resolveVal(PN.getIncomingValue(P), MapL),
                               NewExits[PredIdx]);
          }
          MapL[&PN] = NewPN;
          EmittedAPhis.push_back(NewPN);
        }
        for (PHINode &PN : BB->phis()) {
          // Reuse an identical already-emitted A-PHI if all incoming values
          // and predecessors match (common when predecessor blocks merged).
          PHINode *Reuse = nullptr;
          for (PHINode *Cand : EmittedAPhis) {
            if (Cand->getType() != PN.getType() ||
                Cand->getNumIncomingValues() != PN.getNumIncomingValues())
              continue;
            bool AllMatch = true;
            for (unsigned P = 0; P < PN.getNumIncomingValues(); ++P) {
              unsigned PredIdx = IdxB[PN.getIncomingBlock(P)];
              Value *RV = resolveVal(PN.getIncomingValue(P), MapR);
              int CIdx = Cand->getBasicBlockIndex(NewExits[PredIdx]);
              if (CIdx < 0 || Cand->getIncomingValue(CIdx) != RV) {
                AllMatch = false;
                break;
              }
            }
            if (AllMatch) {
              Reuse = Cand;
              break;
            }
          }
          if (Reuse) {
            MapR[&PN] = Reuse;
            continue;
          }
          PHINode *NewPN = PB.CreatePHI(PN.getType(), PN.getNumIncomingValues(),
                                        PN.getName() + ".mw");
          for (unsigned P = 0; P < PN.getNumIncomingValues(); ++P) {
            unsigned PredIdx = IdxB[PN.getIncomingBlock(P)];
            NewPN->addIncoming(resolveVal(PN.getIncomingValue(P), MapR),
                               NewExits[PredIdx]);
          }
          MapR[&PN] = NewPN;
        }
      }

      BasicBlock *ExitK = nullptr;
      if (!Melder.emitMergedBlockBody(RPlan.BlockPlans[K], Cond, NewEntries[K],
                                      InsertBefore, MapL, MapR, ExitK))
        return false;
      NewExits[K] = ExitK;
      Melder.markFreshDivergentBlock(ExitK);
      if (Profile) {
        Profile->recordMergedBlock(NewEntries[K], BA, BB,
                                   RPlan.BlockPlans[K].Cost.NMergedCount);
        if (ExitK != NewEntries[K])
          Profile->recordMergedBlock(ExitK, BA, BB,
                                     RPlan.BlockPlans[K].Cost.NMergedCount);
      }
      if (ExitK != NewEntries[K])
        AllClean = false;

      auto *TermA = cast<BranchInst>(BA->getTerminator());
      auto *TermB = cast<BranchInst>(BB->getTerminator());

      // Update JoinBB PHINodes if block K has an outgoing edge to JoinBB
      // (inserting any needed selects at ExitK BEFORE emitting its terminator).
      bool ExitsToJoin = false;
      for (unsigned S = 0; S < TermA->getNumSuccessors(); ++S) {
        if (TermA->getSuccessor(S) == Pat.JoinBB) {
          ExitsToJoin = true;
          break;
        }
      }
      IRBuilder<> EndB(ExitK);
      DDGB2BMelder::CleanSelectCache EndCache;
      if (ExitsToJoin) {
        for (PHINode &PN : Pat.JoinBB->phis()) {
          int IA = PN.getBasicBlockIndex(BA);
          int IB = PN.getBasicBlockIndex(BB);
          if (IA < 0 && IB < 0)
            continue;
          Value *RL = (IA >= 0) ? resolveVal(PN.getIncomingValue(IA), MapL)
                                : UndefValue::get(PN.getType());
          Value *RR = (IB >= 0) ? resolveVal(PN.getIncomingValue(IB), MapR)
                                : UndefValue::get(PN.getType());
          Value *MV = DDGB2BMelder::createCleanSelect(Cond, RL, RR, EndB,
                                                      "mw.phi.sel", &EndCache);
          if (IA >= 0 && IB >= 0) {
            if (IA > IB) {
              PN.removeIncomingValue(IA, false);
              PN.removeIncomingValue(IB, false);
            } else {
              PN.removeIncomingValue(IB, false);
              PN.removeIncomingValue(IA, false);
            }
          } else if (IA >= 0) {
            PN.removeIncomingValue(IA, false);
          } else {
            PN.removeIncomingValue(IB, false);
          }
          PN.addIncoming(MV, ExitK);
        }
      }

      auto mapTarget = [&](BasicBlock *OrigSucc) -> BasicBlock * {
        return (OrigSucc == Pat.JoinBB) ? Pat.JoinBB
                                        : NewEntries[IdxA[OrigSucc]];
      };

      if (TermA->isUnconditional()) {
        EndB.CreateBr(mapTarget(TermA->getSuccessor(0)));
      } else {
        Value *CA = resolveVal(TermA->getCondition(), MapL);
        Value *CB = resolveVal(TermB->getCondition(), MapR);
        if (RPlan.FlipB[K]) {
          Value *Unwrapped = CB;
          if (DDGB2BMelder::stripNotCondition(Unwrapped))
            CB = Unwrapped;
          else
            CB = EndB.CreateNot(CB, "mw.br.not");
        }
        Value *MergedCond = DDGB2BMelder::createCleanSelect(
            Cond, CA, CB, EndB, "mw.br.sel", &EndCache);
        DDGB2BMelder::createCleanCondBranch(
            MergedCond, mapTarget(TermA->getSuccessor(0)),
            mapTarget(TermA->getSuccessor(1)), ExitK);
      }
    }

    for (BasicBlock *OldBB : A.RegionBlocks)
      BlocksToEraseLater.push_back(OldBB);
    for (BasicBlock *OldBB : B.RegionBlocks)
      BlocksToEraseLater.push_back(OldBB);

    Melder.invalidateCaches();

    OutC = Cluster();
    OutC.EntryBB = NewEntries.front();
    OutC.ExitBB = NewExits.back();
    OutC.CanMerge = AllClean;
    if (AllClean)
      OutC.RegionBlocks.assign(NewEntries.begin(), NewEntries.end());
    finalizeClusterMeta(A, B, OutC);
    return true;
  };

  unsigned TotalMerges = 0;

  if (Mode == MultiWayOrderMode::Chain) {
    // Bottom-up sequential right-to-left chain: (N-2, N-1) -> ... -> (0, 1..N-1)
    while (Clusters.size() >= 2) {
      unsigned RIdx = Clusters.size() - 1;
      unsigned LIdx = Clusters.size() - 2;
      bool BothSingle =
          Clusters[LIdx].isSingleBB() && Clusters[RIdx].isSingleBB();
      bool BothRegion = Clusters[LIdx].isMultiBlockRegion() &&
                        Clusters[RIdx].isMultiBlockRegion();
      if (!BothSingle && !BothRegion)
        break;
      bool SwapAB = false;
      Value *Cond = getMergeCondition(Clusters[LIdx], Clusters[RIdx], SwapAB);
      Cluster &LeftC = SwapAB ? Clusters[RIdx] : Clusters[LIdx];
      Cluster &RightC = SwapAB ? Clusters[LIdx] : Clusters[RIdx];
      Cluster Merged;
      if (BothSingle) {
        B2BPlan Plan = Melder.planBlockPair(LeftC.EntryBB, RightC.EntryBB,
                                            Pat.EntryBB, Cond, Pat.JoinBB);
        if (!Plan.isProfitable() ||
            !commitClusterMerge(LeftC, RightC, Plan, Cond, Merged))
          break;
      } else {
        RegionMergePlan RP = planRegionArmPair(LeftC.RegionBlocks,
                                               RightC.RegionBlocks, Cond);
        if (!RP.Valid ||
            !commitRegionClusterMerge(LeftC, RightC, RP, Cond, Merged))
          break;
      }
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
        if (I + 1 < Clusters.size()) {
          bool BothSingle =
              Clusters[I].isSingleBB() && Clusters[I + 1].isSingleBB();
          bool BothRegion = Clusters[I].isMultiBlockRegion() &&
                            Clusters[I + 1].isMultiBlockRegion();
          if (BothSingle || BothRegion) {
            bool SwapAB = false;
            Value *Cond =
                getMergeCondition(Clusters[I], Clusters[I + 1], SwapAB);
            Cluster &LeftC = SwapAB ? Clusters[I + 1] : Clusters[I];
            Cluster &RightC = SwapAB ? Clusters[I] : Clusters[I + 1];
            Cluster Merged;
            bool OK = false;
            if (BothSingle) {
              B2BPlan Plan = Melder.planBlockPair(LeftC.EntryBB, RightC.EntryBB,
                                                  Pat.EntryBB, Cond, Pat.JoinBB);
              if (Plan.isProfitable())
                OK = commitClusterMerge(LeftC, RightC, Plan, Cond, Merged);
            } else {
              RegionMergePlan RP = planRegionArmPair(LeftC.RegionBlocks,
                                                     RightC.RegionBlocks, Cond);
              if (RP.Valid)
                OK = commitRegionClusterMerge(LeftC, RightC, RP, Cond, Merged);
            }
            if (OK) {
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
  } else if (SandboxMode) {
    // U3b Unified Auto Planner (runs on read-only sandbox clone TmpF):
    // Evaluates EVERY clustering step using the complete unified objective:
    //   TotalEval(t) = SumIntrinsicNet(t) - HoistSpecCost
    //                  + OrigDispatchCost - (ResidualDispCost(t) + PredCost(t))
    // where pairwise OuterBranchCredit is stripped so eliminated dispatch
    // branches are counted ONCE globally via (OrigDispatchCost - ResidualDispCost).
    auto buildMetaFromClusters = [&](const SmallVectorImpl<Cluster> &Cls)
        -> SmallVector<ClusterMeta, 16> {
      SmallVector<ClusterMeta, 16> MCs;
      MCs.reserve(Cls.size());
      for (const auto &C : Cls) {
        ClusterMeta M;
        M.ArmIndices.assign(C.ArmIndices.begin(), C.ArmIndices.end());
        M.MinArmIdx = C.MinArmIdx;
        M.MaxArmIdx = C.MaxArmIdx;
        M.IsContiguous = C.IsContiguous;
        M.IsStub = C.IsStub;
        M.HasSwitchDefault = C.HasSwitchDefault;
        MCs.push_back(std::move(M));
      }
      return MCs;
    };

    auto evalStubPairPhiCost = [&](const Cluster &A, const Cluster &B,
                                   bool &OutHasSelect) -> double {
      OutHasSelect = false;
      SmallVector<unsigned, 16> MergedArms;
      MergedArms.append(A.ArmIndices.begin(), A.ArmIndices.end());
      MergedArms.append(B.ArmIndices.begin(), B.ArmIndices.end());
      double NM = ComputeArmsWaves(MergedArms);
      double SelCost = 0.0;
      DenseSet<std::pair<const Value *, const Value *>> Seen;
      for (PHINode &PN : Pat.JoinBB->phis()) {
        if (PN.getType()->isTokenTy())
          return 1e18;
        int IA = PN.getBasicBlockIndex(A.EntryBB);
        int IB = PN.getBasicBlockIndex(B.EntryBB);
        if (IA < 0 || IB < 0)
          continue;
        const Value *VA = PN.getIncomingValue(IA);
        const Value *VB = PN.getIncomingValue(IB);
        if (VA == VB || isa<UndefValue>(VA) || isa<UndefValue>(VB))
          continue;
        OutHasSelect = true;
        if (Seen.insert({VA, VB}).second)
          SelCost += NM * CM.getSelectCost(VA, VB, DL, IsNVPTX);
      }
      return SelCost;
    };

    double SumIntrinsicNet = 0.0;
    double BestEval = 0.0;
    unsigned BestStepCount = 0;
    SmallVector<std::pair<unsigned, unsigned>, 16> Steps;
    // Exact memoization across steps: merging (A*, B*) does not alter any
    // surviving pair (X, Y)'s blocks, profile counts, or JoinBB PHI values.
    DenseMap<std::pair<BasicBlock *, BasicBlock *>,
             std::pair<double, B2BPlan>>
        B2BCache;
    DenseMap<std::pair<BasicBlock *, BasicBlock *>,
             std::pair<double, RegionMergePlan>>
        RegCache;

    while (Clusters.size() >= 2) {
      unsigned K = Clusters.size();
      SmallVector<ClusterMeta, 16> CurMeta = buildMetaFromClusters(Clusters);
      double CurDisp = 0.0, CurPred = 0.0;
      computeDispatchAndPredCost(CurMeta, CurDisp, CurPred);

      // Pre-rank all candidate pairs by exact admissible upper bound on
      // DeltaEval so the best pair is evaluated first and dominated pairs are
      // pruned without calling HiGHS ILP (100% exact branch-and-bound).
      struct RankedPair {
        unsigned A;
        unsigned B;
        bool IsStubPair;
        bool BothRegion;
        bool MergedStaysStub;
        bool MonoAdj;
        double DispDelta;
        double DeltaUB;
        double StubIntrinsic;
      };
      SmallVector<RankedPair, 64> Ranked;
      for (unsigned A = 0; A < K; ++A) {
        if (!Clusters[A].CanMerge)
          continue;
        for (unsigned B = A + 1; B < K; ++B) {
          if (!Clusters[B].CanMerge)
            continue;
          bool IsStubPair = Clusters[A].IsStub && Clusters[B].IsStub;
          if (IsStubPair)
            continue; // Never turn two empty short-circuit edges into eager stub+select
          bool BothSingle = Clusters[A].isSingleBB() && Clusters[B].isSingleBB();
          bool BothRegion = Clusters[A].isMultiBlockRegion() &&
                            Clusters[B].isMultiBlockRegion() &&
                            Clusters[A].RegionBlocks.size() ==
                                Clusters[B].RegionBlocks.size();
          if (!IsStubPair && !BothSingle && !BothRegion)
            continue;

          double StubIntrinsic = 0.0;
          bool MergedStaysStub = false;
          if (IsStubPair) {
            bool HasSel = false;
            double PhiCost =
                evalStubPairPhiCost(Clusters[A], Clusters[B], HasSel);
            if (PhiCost > 1e15)
              continue;
            StubIntrinsic = -PhiCost;
            MergedStaysStub = !HasSel;
          }

          SmallVector<ClusterMeta, 16> NextMeta;
          NextMeta.reserve(K - 1);
          ClusterMeta MergedM;
          MergedM.ArmIndices.append(CurMeta[A].ArmIndices.begin(),
                                    CurMeta[A].ArmIndices.end());
          MergedM.ArmIndices.append(CurMeta[B].ArmIndices.begin(),
                                    CurMeta[B].ArmIndices.end());
          std::sort(MergedM.ArmIndices.begin(), MergedM.ArmIndices.end());
          MergedM.MinArmIdx = MergedM.ArmIndices.front();
          MergedM.MaxArmIdx = MergedM.ArmIndices.back();
          MergedM.IsContiguous =
              (MergedM.MaxArmIdx - MergedM.MinArmIdx + 1 ==
               MergedM.ArmIndices.size());
          MergedM.IsStub = MergedStaysStub;
          MergedM.HasSwitchDefault =
              CurMeta[A].HasSwitchDefault || CurMeta[B].HasSwitchDefault;
          NextMeta.push_back(std::move(MergedM));
          for (unsigned I = 0; I < K; ++I)
            if (I != A && I != B)
              NextMeta.push_back(CurMeta[I]);
          std::sort(NextMeta.begin(), NextMeta.end(),
                    [](const ClusterMeta &X, const ClusterMeta &Y) {
                      return X.MinArmIdx < Y.MinArmIdx;
                    });
          double NextDisp = 0.0, NextPred = 0.0;
          computeDispatchAndPredCost(NextMeta, NextDisp, NextPred);
          double DispDelta = (CurDisp + CurPred) - (NextDisp + NextPred);

          double DeltaUB = 1e18;
          if (IsStubPair) {
            DeltaUB = StubIntrinsic + DispDelta;
          } else if (BothSingle) {
            auto Key = std::make_pair(Clusters[A].EntryBB, Clusters[B].EntryBB);
            auto It = B2BCache.find(Key);
            if (It != B2BCache.end()) {
              DeltaUB = It->second.first + DispDelta;
            } else {
              DARMPairCounts PairC =
                  Profile ? Profile->getPairCounts(
                                Pat.EntryBB, Clusters[A].EntryBB,
                                Clusters[B].EntryBB, /*IsB2B=*/true, 0, 0)
                          : DARMPairCounts::fromDefaultProb(DefaultP);
              double PairUB = Melder.estimateBlockPairNetGainUpperBound(
                  Clusters[A].EntryBB, Clusters[B].EntryBB, PairC,
                  /*IsCanonicalDiamond=*/true, Pat.JoinBB,
                  /*OuterBrCredit=*/0.0);
              DeltaUB = PairUB + DispDelta;
            }
          } else {
            auto Key = std::make_pair(Clusters[A].EntryBB, Clusters[B].EntryBB);
            auto It = RegCache.find(Key);
            if (It != RegCache.end()) {
              if (!It->second.second.HasMatch)
                continue;
              DeltaUB = It->second.first + DispDelta;
            }
          }

          bool MonoAdj = Pat.IsMonotonicLadder && Clusters[A].IsContiguous &&
                         Clusters[B].IsContiguous &&
                         (Clusters[A].MaxArmIdx + 1 == Clusters[B].MinArmIdx ||
                          Clusters[B].MaxArmIdx + 1 == Clusters[A].MinArmIdx);
          Ranked.push_back({A, B, IsStubPair, BothRegion, MergedStaysStub,
                            MonoAdj, DispDelta, DeltaUB, StubIntrinsic});
        }
      }

      std::stable_sort(Ranked.begin(), Ranked.end(),
                       [](const RankedPair &X, const RankedPair &Y) {
                         if (std::abs(X.DeltaUB - Y.DeltaUB) > 1e-6)
                           return X.DeltaUB > Y.DeltaUB;
                         if (X.MonoAdj != Y.MonoAdj)
                           return X.MonoAdj;
                         return X.A < Y.A || (X.A == Y.A && X.B < Y.B);
                       });

      bool FoundBest = false;
      unsigned BestA = 0, BestB = 0;
      bool BestIsStubPair = false;
      bool BestIsRegion = false;
      double BestDeltaEval = -1e18;
      double BestIntrinsicNet = 0.0;
      bool BestMonoAdj = false;

      for (const RankedPair &RP : Ranked) {
        if (FoundBest && RP.DeltaUB < BestDeltaEval - 1e-6)
          break; // Sorted descending by admissible UB: all remaining dominated!
        if (!ForceMerging && RP.DeltaUB < -(CurDisp + CurPred + 1e-6))
          break;

        unsigned A = RP.A;
        unsigned B = RP.B;
        double PairIntrinsicNet = 0.0;
        auto Key = std::make_pair(Clusters[A].EntryBB, Clusters[B].EntryBB);

        if (RP.IsStubPair) {
          PairIntrinsicNet = RP.StubIntrinsic;
        } else if (!RP.BothRegion) {
          auto It = B2BCache.find(Key);
          if (It == B2BCache.end()) {
            B2BPlan CandB2B = Melder.planBlockPair(
                Clusters[A].EntryBB, Clusters[B].EntryBB, Pat.EntryBB,
                dummyCond, Pat.JoinBB, /*NestedDepthL=*/0, /*NestedDepthR=*/0,
                /*AllowUnprofitablePlan=*/true);
            double Net =
                CandB2B.Cost.getNetGain() -
                (CandB2B.IsCanonicalDiamond ? CandB2B.Cost.OuterBranchCredit
                                            : 0.0);
            It = B2BCache.try_emplace(Key, Net, std::move(CandB2B)).first;
          }
          PairIntrinsicNet = It->second.first;
        } else {
          auto It = RegCache.find(Key);
          if (It == RegCache.end()) {
            RegionMergePlan CandRP = planRegionArmPair(
                Clusters[A].RegionBlocks, Clusters[B].RegionBlocks, dummyCond);
            double Net = CandRP.HasMatch
                             ? (CandRP.SumBlockGain - CandRP.ExtraSelectCost)
                             : -1e18;
            It = RegCache.try_emplace(Key, Net, std::move(CandRP)).first;
          }
          if (!It->second.second.HasMatch)
            continue;
          PairIntrinsicNet = It->second.first;
        }

        double DeltaEval = PairIntrinsicNet + RP.DispDelta;
        bool Better = false;
        if (!FoundBest) {
          Better = true;
        } else if (std::abs(DeltaEval - BestDeltaEval) > 1e-6) {
          Better = (DeltaEval > BestDeltaEval);
        } else if (RP.MonoAdj != BestMonoAdj) {
          Better = RP.MonoAdj;
        } else {
          bool CurEven = (A % 2 == 0 && B == A + 1);
          bool BestEven = (BestA % 2 == 0 && BestB == BestA + 1);
          if (CurEven != BestEven)
            Better = CurEven;
          else
            Better = (A < BestA || (A == BestA && B < BestB));
        }

        if (Better) {
          FoundBest = true;
          BestA = A;
          BestB = B;
          BestIsStubPair = RP.IsStubPair;
          BestIsRegion = RP.BothRegion;
          BestDeltaEval = DeltaEval;
          BestIntrinsicNet = PairIntrinsicNet;
          BestMonoAdj = RP.MonoAdj;
        }
      }

      if (!FoundBest)
        break;
      // Stop if even eliminating every remaining dispatch branch could never
      // recover this step's intrinsic deficit.
      if (!ForceMerging && BestDeltaEval < -(CurDisp + CurPred + 1e-6))
        break;

      bool SwapAB = false;
      Value *Cond =
          getMergeCondition(Clusters[BestA], Clusters[BestB], SwapAB);
      Cluster &LeftC = SwapAB ? Clusters[BestB] : Clusters[BestA];
      Cluster &RightC = SwapAB ? Clusters[BestA] : Clusters[BestB];
      auto BestKey =
          std::make_pair(Clusters[BestA].EntryBB, Clusters[BestB].EntryBB);
      Cluster Merged;
      bool OK = false;
      if (BestIsStubPair) {
        OK = commitStubMerge(LeftC, RightC, Cond, Merged);
      } else if (!BestIsRegion) {
        B2BPlan FinalPlan =
            SwapAB ? Melder.planBlockPair(LeftC.EntryBB, RightC.EntryBB,
                                          Pat.EntryBB, Cond, Pat.JoinBB, 0, 0,
                                          /*AllowUnprofitablePlan=*/true)
                   : std::move(B2BCache[BestKey].second);
        OK = commitClusterMerge(LeftC, RightC, FinalPlan, Cond, Merged);
      } else {
        RegionMergePlan FinalRP =
            SwapAB ? planRegionArmPair(LeftC.RegionBlocks, RightC.RegionBlocks,
                                       Cond)
                   : std::move(RegCache[BestKey].second);
        OK = commitRegionClusterMerge(LeftC, RightC, FinalRP, Cond, Merged);
      }
      if (!OK)
        break;

      SmallVector<Cluster, 16> NextClusters;
      NextClusters.reserve(K - 1);
      NextClusters.push_back(std::move(Merged));
      for (unsigned I = 0; I < K; ++I)
        if (I != BestA && I != BestB)
          NextClusters.push_back(std::move(Clusters[I]));
      std::sort(NextClusters.begin(), NextClusters.end(),
                [](const Cluster &X, const Cluster &Y) {
                  return X.MinArmIdx < Y.MinArmIdx;
                });
      Clusters = std::move(NextClusters);
      ++TotalMerges;

      SumIntrinsicNet += BestIntrinsicNet;
      Steps.push_back({BestA, BestB});

      SmallVector<ClusterMeta, 16> PostMeta = buildMetaFromClusters(Clusters);
      double PostDisp = 0.0, PostPred = 0.0;
      computeDispatchAndPredCost(PostMeta, PostDisp, PostPred);
      double TotalEval =
          SumIntrinsicNet - HoistSpecCost + OrigDispatchCost -
          (PostDisp + PostPred);
      if (TotalEval > BestEval + 1e-9 ||
          (ForceMerging && BestStepCount == 0)) {
        BestEval = TotalEval;
        BestStepCount = Steps.size();
      }
    }

    Steps.resize(BestStepCount);
    if (OutBestEval)
      *OutBestEval = BestEval;
    if (OutWinningPairs)
      *OutWinningPairs = std::move(Steps);
    return BestStepCount > 0;
  } else if (ActiveReplayPairs) {
    // Replay the exact winning merge sequence planned on the sandbox clone.
    for (const auto &Pair : *ActiveReplayPairs) {
      unsigned A = Pair.first;
      unsigned B = Pair.second;
      if (A >= Clusters.size() || B >= Clusters.size() || A == B)
        break;
      bool SwapAB = false;
      Value *Cond = getMergeCondition(Clusters[A], Clusters[B], SwapAB);
      Cluster &LeftC = SwapAB ? Clusters[B] : Clusters[A];
      Cluster &RightC = SwapAB ? Clusters[A] : Clusters[B];
      Cluster Merged;
      bool OK = false;
      if (LeftC.IsStub && RightC.IsStub) {
        OK = commitStubMerge(LeftC, RightC, Cond, Merged);
      } else if (LeftC.isSingleBB() && RightC.isSingleBB()) {
        B2BPlan Plan = Melder.planBlockPair(LeftC.EntryBB, RightC.EntryBB,
                                            Pat.EntryBB, Cond, Pat.JoinBB, 0, 0,
                                            /*AllowUnprofitablePlan=*/true);
        OK = commitClusterMerge(LeftC, RightC, Plan, Cond, Merged);
      } else if (LeftC.isMultiBlockRegion() && RightC.isMultiBlockRegion() &&
                 LeftC.RegionBlocks.size() == RightC.RegionBlocks.size()) {
        RegionMergePlan RP =
            planRegionArmPair(LeftC.RegionBlocks, RightC.RegionBlocks, Cond);
        OK = commitRegionClusterMerge(LeftC, RightC, RP, Cond, Merged);
      }
      if (!OK)
        break;
      SmallVector<Cluster, 16> NextClusters;
      NextClusters.reserve(Clusters.size() - 1);
      NextClusters.push_back(std::move(Merged));
      for (unsigned I = 0; I < Clusters.size(); ++I)
        if (I != A && I != B)
          NextClusters.push_back(std::move(Clusters[I]));
      std::sort(NextClusters.begin(), NextClusters.end(),
                [](const Cluster &X, const Cluster &Y) {
                  return X.MinArmIdx < Y.MinArmIdx;
                });
      Clusters = std::move(NextClusters);
      ++TotalMerges;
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
    if (HasProf)
      Profile->clearBranchProf(Pat.EntryBB);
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
      emitBalancedMonotonicDispatch(
          Clusters, TakeLeftConds, 0, K - 1, Pat.JoinBB, F, Pat.EntryBB,
          HasProf ? Profile : nullptr, ComputeArmsWaves);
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
      if (HasProf)
        Profile->clearBranchProf(Pat.EntryBB);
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
        if (HasProf) {
          SmallVector<unsigned, 16> LArms(Clusters[M].ArmIndices.begin(),
                                          Clusters[M].ArmIndices.end());
          SmallVector<unsigned, 16> RArms;
          for (unsigned J = M + 1; J < K; ++J)
            RArms.append(Clusters[J].ArmIndices.begin(),
                         Clusters[J].ArmIndices.end());
          SmallVector<unsigned, 16> AllArms(LArms.begin(), LArms.end());
          AllArms.append(RArms.begin(), RArms.end());
          double NTotal = ComputeArmsWaves(AllArms);
          double NL = ComputeArmsWaves(LArms);
          double NR = ComputeArmsWaves(RArms);
          double Both = std::min({NL, NR, std::max(0.0, NL + NR - NTotal)});
          double OnlyT = std::max(0.0, NL - Both);
          double OnlyF = std::max(0.0, NR - Both);
          if (auto *Br = dyn_cast<BranchInst>(CurDisp->getTerminator())) {
            if (Br->isConditional() && Br->getSuccessor(0) == NextDisp)
              std::swap(OnlyT, OnlyF);
          }
          Profile->setBranchProf(CurDisp, OnlyT, OnlyF, Both);
          if (M + 2 < K)
            Profile->setBBCount(NextDisp, NR);
        }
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

  if (!SandboxMode && !SilentLog) {
    INFO << "MultiWayMelder: completed " << TotalMerges << " merges (" << N
         << " arms -> " << K << " clusters)\n";
  }

  // IR was mutated (dispatch hoisting / stub creation / CFG rebuild), so always
  // report true so the caller recalculates DT/PDT/LI/GPUDA and re-snapshots BBs.
  return true;
}

/// Recognize and meld two consecutive sibling `else-if` leaf arms sharing a
/// common JoinBB when the remaining fallthrough (TailBB) is an arbitrary opaque
/// region (e.g., a large downstream switch/loop/if-else chain).
///
///   B0: br c0 ? Arm0 : B1
///   B1: <arbitrary test incl. loads> br c1 ? Arm1 : TailBB
///   Arm0 -> JoinBB, Arm1 -> JoinBB
///
/// Transforms without hoisting B1's loads into:
///   B0: br c0 ? MergeGate : B1
///   B1: <unchanged> br c1 ? MergeGate : TailBB
///   MergeGate: %isLeft = phi i1 [true, B0], [false, B1]
///              <bridge PHIs for B1-defined values used in Arm1>
///              <merged body of Arm0 & Arm1> -> JoinBB
static bool tryMeldOpaqueTailElseIfPair(
    BasicBlock *B0, DDGB2BMelder &Melder, const DominatorTree &DT,
    const LoopInfo &LI, const GPUDivergenceAnalysis *GPUDA, bool ForceMerging,
    SmallPtrSetImpl<BasicBlock *> &WaveTouchedBBs,
    SmallPtrSetImpl<BasicBlock *> &VisitedEntries,
    DARMProfileInfo *Profile = nullptr, bool DryRun = false,
    double *OutGain = nullptr, bool SilentLog = false) {
  auto *Br0 = dyn_cast<BranchInst>(B0->getTerminator());
  if (!Br0 || !Br0->isConditional())
    return false;
  if (!ForceMerging && SkipUniformBranchInDDG && GPUDA &&
      GPUDA->isUniform(*Br0))
    return false;

  Function *F = B0->getParent();
  LLVMContext &Ctx = F->getContext();

  auto checkLeafToJoin = [&](BasicBlock *Arm, BasicBlock *ExpectedPred,
                             BasicBlock *&OutJoin) -> bool {
    if (!Arm || Arm == ExpectedPred || Arm == B0)
      return false;
    if (Arm->getSinglePredecessor() != ExpectedPred)
      return false;
    if (!Arm->phis().empty())
      return false;
    auto *Term = dyn_cast<BranchInst>(Arm->getTerminator());
    if (!Term || Term->isConditional())
      return false;
    if (Arm->size() <= 1)
      return false; // trivial empty block
    BasicBlock *Join = Term->getSuccessor(0);
    if (!Join || Join == B0 || Join == ExpectedPred || Join == Arm)
      return false;
    // All outside uses of Arm defs must be PHINodes in Join (and no tokens).
    for (Instruction &I : *Arm) {
      if (I.getType()->isTokenTy())
        return false;
      for (User *U : I.users()) {
        auto *UI = dyn_cast<Instruction>(U);
        if (!UI)
          return false;
        if (UI->getParent() == Arm)
          continue;
        if (UI->getParent() != Join || !isa<PHINode>(UI))
          return false;
      }
    }
    OutJoin = Join;
    return true;
  };

  for (unsigned Arm0Idx = 0; Arm0Idx < 2; ++Arm0Idx) {
    BasicBlock *Arm0 = Br0->getSuccessor(Arm0Idx);
    BasicBlock *B1 = Br0->getSuccessor(1 - Arm0Idx);
    if (!Arm0 || !B1 || Arm0 == B1)
      continue;
    if (B1->getSinglePredecessor() != B0 || !B1->phis().empty())
      continue;
    auto *Br1 = dyn_cast<BranchInst>(B1->getTerminator());
    if (!Br1 || !Br1->isConditional())
      continue;

    BasicBlock *Join0 = nullptr;
    if (!checkLeafToJoin(Arm0, B0, Join0))
      continue;

    for (unsigned Arm1Idx = 0; Arm1Idx < 2; ++Arm1Idx) {
      BasicBlock *Arm1 = Br1->getSuccessor(Arm1Idx);
      BasicBlock *TailBB = Br1->getSuccessor(1 - Arm1Idx);
      if (!Arm1 || !TailBB || Arm1 == TailBB || Arm1 == Arm0 ||
          TailBB == Join0 || TailBB == B0 || TailBB == B1)
        continue;
      // Reject general loop backedges (e.g. TailBB is an outer/separate loop
      // header dominating B0) and never splice DecisionGate onto a hot loop
      // path just to merge cold loop-exit arms.
      if (DT.dominates(TailBB, B0) ||
          LI.getLoopDepth(Arm0) < LI.getLoopDepth(B0) ||
          LI.getLoopDepth(Arm1) < LI.getLoopDepth(B1))
        continue;

      BasicBlock *Join1 = nullptr;
      if (!checkLeafToJoin(Arm1, B1, Join1) || Join1 != Join0)
        continue;
      BasicBlock *JoinBB = Join0;

      if (WaveTouchedBBs.count(B0) || WaveTouchedBBs.count(B1) ||
          WaveTouchedBBs.count(Arm0) || WaveTouchedBBs.count(Arm1) ||
          WaveTouchedBBs.count(JoinBB))
        continue;

      bool HasTokenPhi = false;
      for (PHINode &PN : JoinBB->phis()) {
        if (PN.getType()->isTokenTy()) {
          HasTokenPhi = true;
          break;
        }
      }
      if (HasTokenPhi)
        continue;

      // Collect any B1-defined values used outside B1 (in Arm1, TailBB, or
      // downstream) so they can be bridged cleanly via PHIs at DecisionGate.
      const DataLayout &DL = F->getParent()->getDataLayout();
      SmallVector<Instruction *, 8> B1OutsideDefs;
      double BridgePhiCost = 0.0;
      bool HasTokenOutsideDef = false;
      for (Instruction &DefI : *B1) {
        if (DefI.isTerminator() || DefI.getType()->isVoidTy())
          continue;
        bool UsedOutsideB1 = false;
        bool UsedInArm1 = false;
        for (User *U : DefI.users()) {
          if (auto *UI = dyn_cast<Instruction>(U)) {
            if (UI->getParent() != B1) {
              UsedOutsideB1 = true;
              if (UI->getParent() == Arm1)
                UsedInArm1 = true;
            }
          }
        }
        if (UsedOutsideB1) {
          if (DefI.getType()->isTokenTy()) {
            HasTokenOutsideDef = true;
            break;
          }
          B1OutsideDefs.push_back(&DefI);
          if (UsedInArm1) {
            const DARMCostModel &CM = getDARMCostModel();
            const bool IsNVPTX =
                F->getParent() &&
                Triple(F->getParent()->getTargetTriple()).isNVPTX();
            Value *ZeroOrUndef =
                (DefI.getType()->isIntOrIntVectorTy() ||
                 DefI.getType()->isFPOrFPVectorTy() ||
                 DefI.getType()->isPointerTy())
                    ? static_cast<Value *>(
                          Constant::getNullValue(DefI.getType()))
                    : static_cast<Value *>(UndefValue::get(DefI.getType()));
            BridgePhiCost +=
                CM.getSelectCost(ZeroOrUndef, &DefI, DL, IsNVPTX);
          }
        }
      }
      if (HasTokenOutsideDef)
        continue;

      // Plan-then-Commit GPU NetGain gate (pass ExplicitMergeBB = JoinBB so
      // JoinBB PHI seeds and PHI select costs are modeled accurately).
      // Because DecisionGate retains two outer divergent branches (B0->B1 and
      // DecisionGate->{MergeGate,TailBB}) rather than eliminating one, subtract
      // back the canonical-diamond outer branch credit plus the i1 TakePhi and
      // any Arm1 bridge PHI slots introduced at DecisionGate, scaled by
      // NMergedCount.
      auto *DummyCond = ConstantInt::getTrue(Type::getInt1Ty(Ctx));
      B2BPlan Plan = Melder.planBlockPair(Arm0, Arm1, B0, DummyCond, JoinBB);
      const DARMCostModel &CM = getDARMCostModel();
      const bool IsNVPTX =
          F->getParent() &&
          Triple(F->getParent()->getTargetTriple()).isNVPTX();
      double TakePhiUnit = CM.getSelectCost(
          ConstantInt::getTrue(Ctx), Br1->getCondition(), DL, IsNVPTX);
      double GateOverhead = Plan.Cost.OuterBranchCredit +
                            Plan.Cost.NMergedCount *
                                (TakePhiUnit + BridgePhiCost);
      double EffectiveNetGain = Plan.Cost.getNetGain() - GateOverhead;
      if (!ForceMerging &&
          (!Plan.isProfitable() || Plan.Cost.NumMerged == 0 ||
           EffectiveNetGain < DDGB2BMelder::getMinNetGainThreshold()))
        continue;

      if (DryRun) {
        if (OutGain)
          *OutGain = EffectiveNetGain;
        return true;
      }

      if (!SilentLog) {
        INFO << "MultiWayMelder: melding opaque-tail else-if pair (%"
             << Arm0->getName() << ", %" << Arm1->getName()
             << ") NetGain=" << Plan.Cost.getNetGain()
             << ", merged=" << Plan.Cost.NumMerged << "\n";
      }

      // Emit a 100% structured SESE DecisionGate (zero cross-edges for AMDGPU
      // StructurizeCFG):
      //   B0 --(arm0)--> DecisionGate
      //   B0 --(not0)--> B1 --(uncond)--> DecisionGate
      //   DecisionGate: br i1 %take, label %MergeGate, label %TailBB
      Value *TakeArm1Cond = Br1->getCondition();
      if (Arm1Idx == 1) {
        if (!DDGB2BMelder::stripNotCondition(TakeArm1Cond)) {
          IRBuilder<> B1Bld(Br1);
          TakeArm1Cond = B1Bld.CreateNot(TakeArm1Cond, "mw.elseif.not1");
        }
      }

      // Reuse B0's existing branch condition directly as %isLeft (B0 strictly
      // dominates DecisionGate & MergeGate), avoiding an extra i1 PHI copy.
      Value *IsLeftCond = Br0->getCondition();
      if (Arm0Idx == 1) {
        if (!DDGB2BMelder::stripNotCondition(IsLeftCond)) {
          IRBuilder<> B0Bld(Br0);
          IsLeftCond = B0Bld.CreateNot(IsLeftCond, "mw.elseif.not0");
        }
      }

      BasicBlock *DecisionGate =
          BasicBlock::Create(Ctx, "mw.elseif.gate", F, TailBB);
      PHINode *TakePhi = PHINode::Create(Type::getInt1Ty(Ctx), 2,
                                         "mw.elseif.take", DecisionGate);
      TakePhi->addIncoming(ConstantInt::getTrue(Ctx), B0);
      TakePhi->addIncoming(TakeArm1Cond, B1);

      DenseMap<Value *, Value *> MapL, MapR;
      for (Instruction *DefI : B1OutsideDefs) {
        bool UsedInArm1 = false;
        for (User *U : DefI->users()) {
          if (auto *UI = dyn_cast<Instruction>(U)) {
            if (UI->getParent() == Arm1) {
              UsedInArm1 = true;
              break;
            }
          }
        }
        PHINode *BridgePhi = PHINode::Create(DefI->getType(), 2,
                                             "mw.elseif.b1", DecisionGate);
        // Values used only in TailBB are never read by B0-path threads (which
        // always take MergeGate via TakePhi=true), so undef avoids redundant
        // zero-materialization moves on the hot B0 edge.
        Value *B0Default =
            (!UsedInArm1)
                ? static_cast<Value *>(UndefValue::get(DefI->getType()))
                : ((DefI->getType()->isIntOrIntVectorTy() ||
                    DefI->getType()->isFPOrFPVectorTy() ||
                    DefI->getType()->isPointerTy())
                       ? static_cast<Value *>(
                             Constant::getNullValue(DefI->getType()))
                       : static_cast<Value *>(
                             UndefValue::get(DefI->getType())));
        BridgePhi->addIncoming(B0Default, B0);
        BridgePhi->addIncoming(DefI, B1);

        // Replace all outside-B1 uses (except TakePhi / BridgePhi) so
        // TailBB and downstream blocks use the dominating BridgePhi.
        SmallVector<Use *, 16> UsesToRewrite;
        for (Use &U : DefI->uses()) {
          if (auto *UI = dyn_cast<Instruction>(U.getUser())) {
            if (UI->getParent() != B1 && UI != TakePhi && UI != BridgePhi &&
                UI->getParent() != Arm1)
              UsesToRewrite.push_back(&U);
          }
        }
        for (Use *U : UsesToRewrite)
          U->set(BridgePhi);
        MapR[DefI] = BridgePhi;
      }

      BasicBlock *MergeGate =
          BasicBlock::Create(Ctx, "mw.elseif", F, JoinBB);
      BranchInst::Create(MergeGate, TailBB, TakePhi, DecisionGate);

      // Rewire B0 -> DecisionGate, B1 -> DecisionGate (uncond), and TailBB PHIs.
      Br0->setSuccessor(Arm0Idx, DecisionGate);
      Br1->eraseFromParent();
      BranchInst::Create(DecisionGate, B1);
      TailBB->replacePhiUsesWith(B1, DecisionGate);

      // Emit merged body of (Arm0, Arm1) into MergeGate under IsLeftCond.
      BasicBlock *ExitBB = nullptr;
      bool Emitted = Melder.emitMergedBlockBody(Plan, IsLeftCond, MergeGate,
                                                JoinBB, MapL, MapR, ExitBB);
      assert(Emitted && "emitMergedBlockBody failed for opaque-tail else-if!");
      (void)Emitted;
      if (Profile) {
        Profile->recordMergedBlock(MergeGate, Arm0, Arm1,
                                   Plan.Cost.NMergedCount);
        if (ExitBB && ExitBB != MergeGate)
          Profile->recordMergedBlock(ExitBB, Arm0, Arm1,
                                     Plan.Cost.NMergedCount);
        double NB0 = Profile->getBBCount(B0, 0.0);
        double NMerge = Plan.Cost.NMergedCount;
        double NTail = Profile->getBBCount(TailBB, 0.0);
        double GateBoth =
            std::min({NMerge, NTail, std::max(0.0, NMerge + NTail - NB0)});
        Profile->setBBCount(DecisionGate, NB0);
        Profile->setBranchProf(DecisionGate, std::max(0.0, NMerge - GateBoth),
                               std::max(0.0, NTail - GateBoth), GateBoth);
        Profile->clearBranchProf(B1);
      }

      // Update JoinBB PHIs to select between Arm0 and Arm1 incoming values.
      IRBuilder<> ExitBld(ExitBB);
      DDGB2BMelder::CleanSelectCache SelectCache;
      for (PHINode &PN : JoinBB->phis()) {
        int Idx0 = PN.getBasicBlockIndex(Arm0);
        int Idx1 = PN.getBasicBlockIndex(Arm1);
        if (Idx0 < 0 || Idx1 < 0)
          continue;
        Value *V0 = PN.getIncomingValue(Idx0);
        Value *V1 = PN.getIncomingValue(Idx1);
        if (MapL.count(V0))
          V0 = MapL[V0];
        if (MapR.count(V1))
          V1 = MapR[V1];
        Value *MergedV = DDGB2BMelder::createCleanSelect(
            IsLeftCond, V0, V1, ExitBld, "mw.elseif.phi", &SelectCache);
        PN.removeIncomingValue(Arm0, /*DeletePHIIfEmpty=*/false);
        PN.removeIncomingValue(Arm1, /*DeletePHIIfEmpty=*/false);
        PN.addIncoming(MergedV, ExitBB);
      }
      ExitBld.CreateBr(JoinBB);

      // Erase old Arm0 and Arm1 blocks.
      for (BasicBlock *DeadBB : {Arm0, Arm1}) {
        if (DeadBB->getTerminator())
          DeadBB->getTerminator()->eraseFromParent();
        while (!DeadBB->empty()) {
          Instruction &I = DeadBB->back();
          if (!I.use_empty())
            I.replaceAllUsesWith(UndefValue::get(I.getType()));
          I.eraseFromParent();
        }
        DeadBB->eraseFromParent();
        VisitedEntries.erase(DeadBB);
        WaveTouchedBBs.insert(DeadBB);
      }

      VisitedEntries.insert(B0);
      WaveTouchedBBs.insert(B0);
      WaveTouchedBBs.insert(B1);
      WaveTouchedBBs.insert(TailBB);
      WaveTouchedBBs.insert(JoinBB);
      return true;
    }
  }
  return false;
}

} // end anonymous namespace

bool MultiWayMelder::run(Function &F, DominatorTree &DT, PostDominatorTree &PDT,
                         LoopInfo &LI, const TargetTransformInfo &TTI,
                         AAResults *AA, bool ForceMerging,
                         DARMProfileInfo *Profile) {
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
    Melder.setProfile(Profile);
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
      if (!Found) {
        if (tryMeldOpaqueTailElseIfPair(BB, Melder, DT, LI, GPUDA.get(),
                                        ForceMerging, WaveTouchedBBs,
                                        VisitedEntries, Profile)) {
          AnyChanged = true;
          LocalChanged = true;
        }
        continue;
      }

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
          for (BasicBlock *ArmBB : Arm.RegionBlocks) {
            if (WaveTouchedBBs.count(ArmBB)) {
              OverlapsWave = true;
              break;
            }
          }
          if (OverlapsWave)
            break;
        }
      }
      if (OverlapsWave)
        continue;

      SmallVector<BasicBlock *, 32> PatFootprint;
      PatFootprint.push_back(Pat.EntryBB);
      PatFootprint.push_back(Pat.JoinBB);
      for (BasicBlock *DB : Pat.DispatchBBs)
        PatFootprint.push_back(DB);
      for (const auto &Arm : Pat.Arms)
        for (BasicBlock *ArmBB : Arm.RegionBlocks)
          PatFootprint.push_back(ArmBB);

      VisitedEntries.insert(BB);
      SmallPtrSet<BasicBlock *, 32> ErasedBBs;
      if (meldMultiWayPattern(Pat, Melder, DT, LI, TTI, GPUDA.get(),
                              ForceMerging, &RoundHotPeak, ErasedBBs, Profile)) {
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

static bool hasOpaqueTailElseIfCandidate(BasicBlock *B0,
                                         const DominatorTree &DT,
                                         const LoopInfo &LI,
                                         const GPUDivergenceAnalysis *GPUDA,
                                         bool ForceMerging,
                                         BasicBlock *&OutJoin) {
  auto *Br0 = dyn_cast<BranchInst>(B0->getTerminator());
  if (!Br0 || !Br0->isConditional())
    return false;
  if (!ForceMerging && SkipUniformBranchInDDG && GPUDA &&
      GPUDA->isUniform(*Br0))
    return false;

  auto checkLeaf = [&](BasicBlock *Arm, BasicBlock *ExpectedPred,
                       BasicBlock *&Join) -> bool {
    if (!Arm || Arm == ExpectedPred || Arm == B0)
      return false;
    if (Arm->getSinglePredecessor() != ExpectedPred || !Arm->phis().empty())
      return false;
    auto *Term = dyn_cast<BranchInst>(Arm->getTerminator());
    if (!Term || Term->isConditional() || Arm->size() <= 1)
      return false;
    Join = Term->getSuccessor(0);
    if (!Join || Join == B0 || Join == ExpectedPred || Join == Arm)
      return false;
    for (Instruction &I : *Arm) {
      if (I.getType()->isTokenTy())
        return false;
      for (User *U : I.users()) {
        auto *UI = dyn_cast<Instruction>(U);
        if (!UI)
          return false;
        if (UI->getParent() != Arm &&
            (UI->getParent() != Join || !isa<PHINode>(UI)))
          return false;
      }
    }
    return true;
  };

  for (unsigned Arm0Idx = 0; Arm0Idx < 2; ++Arm0Idx) {
    BasicBlock *Arm0 = Br0->getSuccessor(Arm0Idx);
    BasicBlock *B1 = Br0->getSuccessor(1 - Arm0Idx);
    if (!Arm0 || !B1 || Arm0 == B1 || B1->getSinglePredecessor() != B0 ||
        !B1->phis().empty())
      continue;
    auto *Br1 = dyn_cast<BranchInst>(B1->getTerminator());
    if (!Br1 || !Br1->isConditional())
      continue;
    BasicBlock *Join0 = nullptr;
    if (!checkLeaf(Arm0, B0, Join0))
      continue;
    for (unsigned Arm1Idx = 0; Arm1Idx < 2; ++Arm1Idx) {
      BasicBlock *Arm1 = Br1->getSuccessor(Arm1Idx);
      BasicBlock *TailBB = Br1->getSuccessor(1 - Arm1Idx);
      if (!Arm1 || !TailBB || Arm1 == TailBB || Arm1 == Arm0 ||
          TailBB == Join0 || TailBB == B0 || TailBB == B1)
        continue;
      if (DT.dominates(TailBB, B0) ||
          LI.getLoopDepth(Arm0) < LI.getLoopDepth(B0) ||
          LI.getLoopDepth(Arm1) < LI.getLoopDepth(B1))
        continue;
      BasicBlock *Join1 = nullptr;
      if (checkLeaf(Arm1, B1, Join1) && Join1 == Join0) {
        OutJoin = Join0;
        return true;
      }
    }
  }
  return false;
}

unsigned MultiWayMelder::getMaxIntervalDPArms() {
  return IntervalDPMaxArms.getValue();
}

bool MultiWayMelder::recognizePatternAt(
    BasicBlock *EntryBB, const DominatorTree &DT, PostDominatorTree &PDT,
    const LoopInfo &LI, const GPUDivergenceAnalysis *GPUDA, bool ForceMerging,
    MultiWayPattern &OutPat, bool AllowOverMaxArms) {
  (void)DT;
  (void)LI;
  OutPat = MultiWayPattern();
  if (MultiWayMode == MultiWayOrderMode::Off || !EntryBB)
    return false;
  if (!recognizeSwitch(EntryBB, PDT, OutPat) &&
      !recognizeLadder(EntryBB, PDT, OutPat))
    return false;
  if (!AllowOverMaxArms && OutPat.ExceededMaxArms)
    return false;
  if (!ForceMerging && GPUDA) {
    bool AnyDiv = false;
    for (BasicBlock *DBB : OutPat.DispatchBBs) {
      if (GPUDA->isDivergent(*DBB->getTerminator())) {
        AnyDiv = true;
        break;
      }
    }
    if (!AnyDiv)
      return false;
  }
  return true;
}

bool MultiWayMelder::hasCandidateAt(BasicBlock *BB, const DominatorTree &DT,
                                    PostDominatorTree &PDT, const LoopInfo &LI,
                                    const GPUDivergenceAnalysis *GPUDA,
                                    bool ForceMerging, BasicBlock *&OutExitBB) {
  OutExitBB = nullptr;
  if (MultiWayMode == MultiWayOrderMode::Off || !BB)
    return false;
  MultiWayPattern Pat;
  if (recognizePatternAt(BB, DT, PDT, LI, GPUDA, ForceMerging, Pat,
                         /*AllowOverMaxArms=*/true)) {
    OutExitBB = Pat.JoinBB;
    return true;
  }
  BasicBlock *JoinBB = nullptr;
  if (hasOpaqueTailElseIfCandidate(BB, DT, LI, GPUDA, ForceMerging, JoinBB)) {
    auto *PN = PDT.getNode(BB);
    BasicBlock *IDom = (PN && PN->getIDom()) ? PN->getIDom()->getBlock() : nullptr;
    OutExitBB = IDom ? IDom : JoinBB;
    return true;
  }
  return false;
}

namespace {

/// Precomputed per-arm wavefront counts and pairwise joint matrix for a
/// MultiWayPattern (shared between computeIntervalDispatchTable,
/// evaluateIntervalRowInSandbox, and applyIntervalGrouping).
struct IntervalWaveInfo {
  unsigned N = 0;
  bool HasProf = false;
  double DefaultP = 1.0;
  double EntryWaves = 1.0;
  SmallVector<double, 16> ArmCount;
  SmallVector<SmallVector<double, 16>, 16> ArmJoint;
  SmallVector<double, 16> DispNBr;     // Original dispatch BB total waves (ladder)
  SmallVector<double, 16> DispNBrBoth; // Original dispatch BB both-sides waves

  void init(const MultiWayPattern &Pat, DARMProfileInfo *Profile) {
    N = Pat.Arms.size();
    HasProf = (Profile && Profile->hasProfile());
    DefaultP = getDARMDefaultDivProb();
    EntryWaves = HasProf ? Profile->getBBCount(Pat.EntryBB, 0.0) : 1.0;
    ArmCount.assign(N, 0.0);
    ArmJoint.assign(N, SmallVector<double, 16>(N, 0.0));
    DispNBr.assign(Pat.DispatchBBs.size(), 1.0);
    DispNBrBoth.assign(Pat.DispatchBBs.size(), DefaultP);

    for (unsigned D = 0; D < Pat.DispatchBBs.size(); ++D) {
      if (HasProf) {
        auto BrC = Profile->getOuterBranchCounts(Pat.DispatchBBs[D]);
        DispNBr[D] = BrC.first;
        DispNBrBoth[D] = std::min(BrC.first, BrC.second);
      }
    }

    double SumNonEmpty = 0.0;
    for (unsigned I = 0; I < N; ++I) {
      if (!HasProf) {
        ArmCount[I] = 0.5 * (1.0 + DefaultP);
        continue;
      }
      if (Pat.Arms[I].LeafBB) {
        ArmCount[I] =
            Profile->getBBCount(Pat.Arms[I].RegionBlocks.front(), 0.0);
        SumNonEmpty += ArmCount[I];
      } else if (!Pat.IsSwitch && Pat.Arms[I].ParentDispatchBB) {
        DARMBranchProf BP;
        if (Profile->getBranchProf(Pat.Arms[I].ParentDispatchBB, BP)) {
          auto *Br = dyn_cast<BranchInst>(
              Pat.Arms[I].ParentDispatchBB->getTerminator());
          if (Br && Br->isConditional())
            ArmCount[I] =
                (Br->getSuccessor(0) == Pat.JoinBB) ? BP.nL() : BP.nR();
        }
      }
    }
    if (HasProf && Pat.IsSwitch) {
      for (unsigned I = 0; I < N; ++I)
        if (!Pat.Arms[I].LeafBB)
          ArmCount[I] = std::max(0.0, EntryWaves - SumNonEmpty);
    }

    double OuterPBoth = DefaultP;
    if (HasProf && EntryWaves > 0.0) {
      DARMBranchProf EntryBP;
      if (Profile->getBranchProf(Pat.EntryBB, EntryBP) && EntryBP.total() > 0.0)
        OuterPBoth = EntryBP.Both / EntryBP.total();
      else
        OuterPBoth = 1.0;
    }

    for (unsigned I = 0; I < N; ++I) {
      ArmJoint[I][I] = ArmCount[I];
      for (unsigned J = I + 1; J < N; ++J) {
        double JVal = 0.0;
        if (!HasProf) {
          JVal = DefaultP;
        } else {
          bool FoundJ = false;
          if (Pat.Arms[I].LeafBB && Pat.Arms[J].LeafBB) {
            FoundJ = Profile->getJointCount(Pat.Arms[I].RegionBlocks.front(),
                                            Pat.Arms[J].RegionBlocks.front(),
                                            JVal);
          }
          if (!FoundJ && !Pat.IsSwitch && J == I + 1 && J == N - 1 &&
              Pat.Arms[I].ParentDispatchBB) {
            DARMBranchProf BP;
            if (Profile->getBranchProf(Pat.Arms[I].ParentDispatchBB, BP)) {
              JVal = BP.Both;
              FoundJ = true;
            }
          }
          if (!FoundJ) {
            double MinIJ = std::min(ArmCount[I], ArmCount[J]);
            double Est = std::min(MinIJ, OuterPBoth * MinIJ);
            double FrechetLB =
                std::max(0.0, ArmCount[I] + ArmCount[J] - EntryWaves);
            JVal = std::max(Est, FrechetLB);
          }
        }
        ArmJoint[I][J] = ArmJoint[J][I] =
            std::min({JVal, ArmCount[I], ArmCount[J]});
      }
    }
  }

  double computeRangeWaves(unsigned Lo, unsigned Hi) const {
    if (Lo > Hi || Lo >= N)
      return 0.0;
    Hi = std::min(Hi, N - 1);
    if (!HasProf)
      return (Lo == Hi) ? 0.5 * (1.0 + DefaultP) : 1.0;
    if (Lo == 0 && Hi == N - 1)
      return EntryWaves;
    double U = 0.0;
    for (unsigned A = Lo; A <= Hi; ++A) {
      double NA = ArmCount[A];
      if (A == Lo) {
        U = NA;
        continue;
      }
      double SumJ = 0.0;
      for (unsigned Prev = Lo; Prev < A; ++Prev)
        SumJ += ArmJoint[A][Prev];
      double Overlap = std::min({NA, U, SumJ});
      double FrechetOverlap = std::max(0.0, U + NA - EntryWaves);
      Overlap = std::max(Overlap, FrechetOverlap);
      U = std::min(EntryWaves, std::max(U, U + NA - Overlap));
    }
    return U;
  }

  double computeSuffixWaves(const MultiWayPattern &Pat, unsigned Start) const {
    if (Start >= N)
      return 0.0;
    if (!HasProf)
      return 1.0;
    if (Start == 0)
      return EntryWaves;
    if (!Pat.IsSwitch && Start < Pat.DispatchBBs.size())
      return DispNBr[Start];
    if (Start == N - 1)
      return ArmCount[N - 1];
    return computeRangeWaves(Start, N - 1);
  }
};

/// Collect all blocks reachable from EntryBB inside the SESE region bounded by
/// JoinBB (excluding JoinBB) in deterministic reverse-post-order.
static void collectRegionBlocksRPO(BasicBlock *EntryBB, BasicBlock *JoinBB,
                                   SmallVectorImpl<BasicBlock *> &OutBlocks) {
  OutBlocks.clear();
  if (!EntryBB || EntryBB == JoinBB)
    return;
  SmallPtrSet<BasicBlock *, 16> Visited;
  SmallVector<BasicBlock *, 16> PostOrd;
  std::function<void(BasicBlock *)> dfs = [&](BasicBlock *BB) {
    if (!BB || BB == JoinBB || !Visited.insert(BB).second)
      return;
    for (BasicBlock *Succ : successors(BB))
      dfs(Succ);
    PostOrd.push_back(BB);
  };
  dfs(EntryBB);
  OutBlocks.assign(PostOrd.rbegin(), PostOrd.rend());
}

/// Unified binary cluster merge `Cur ⊕ Next` (B2B / B2R / R2B / R2R) using
/// DDGB2BMelder (for Block ⊕ Block) and RegionAnalyzer + RegionMelder on a
/// temporary canonical 2-way SynthDivBB (for Block ⊕ Region, Region ⊕ Block,
/// Region ⊕ Region). Returns true on feasible merge and writes exact intrinsic
/// gain (excluding outer branch credit) and op kind ("B2B"/"B2R"/"R2B"/"R2R").
static bool mergeClusterPairUnified(
    Cluster &Cur, Cluster &Next, BasicBlock *DomBB, BasicBlock *JoinBB,
    Value *Cond, const SmallVectorImpl<BasicBlock *> &OtherRoots,
    const IntervalWaveInfo &WInfo, const MultiWayPattern &Pat,
    DominatorTree &DT, PostDominatorTree &PDT, LoopInfo &LI,
    const TargetTransformInfo &TTI, AAResults *AA, DARMProfileInfo *Profile,
    StringRef HashFn, bool IsSandbox,
    SmallVectorImpl<BasicBlock *> &BlocksToEraseLater, double &OutIntrinsicGain,
    std::string &OutOpKind) {
  OutIntrinsicGain = -1e30;
  OutOpKind = "INFEASIBLE";
  if (Cur.IsStub && Next.IsStub)
    return false;

  Function *F = DomBB->getParent();
  LLVMContext &Ctx = F->getContext();

  auto updateClusterMeta = [&](Cluster &Merged) {
    Merged.ArmIndices.clear();
    Merged.ArmIndices.append(Cur.ArmIndices.begin(), Cur.ArmIndices.end());
    Merged.ArmIndices.append(Next.ArmIndices.begin(), Next.ArmIndices.end());
    std::sort(Merged.ArmIndices.begin(), Merged.ArmIndices.end());
    Merged.MinArmIdx = Merged.ArmIndices.front();
    Merged.MaxArmIdx = Merged.ArmIndices.back();
    Merged.IsContiguous =
        (Merged.MaxArmIdx - Merged.MinArmIdx + 1 == Merged.ArmIndices.size());
    Merged.SwitchCases.clear();
    Merged.SwitchCases.append(Cur.SwitchCases.begin(), Cur.SwitchCases.end());
    Merged.SwitchCases.append(Next.SwitchCases.begin(), Next.SwitchCases.end());
    Merged.HasSwitchDefault = Cur.HasSwitchDefault || Next.HasSwitchDefault;
    Merged.IsStub = false;
  };

  // Fast path: Block ⊕ Block via DDGB2BMelder (zero DT/PDT recompute).
  if (Cur.RegionBlocks.size() == 1 && Next.RegionBlocks.size() == 1) {
    DDGB2BMelder Melder(&TTI, nullptr, AA, &DT, &LI);
    Melder.setProfile(Profile);
    if (IsSandbox)
      Melder.setSilentDryRun(true, HashFn);

    B2BPlan Plan = Melder.planBlockPair(Cur.EntryBB, Next.EntryBB, DomBB, Cond,
                                        JoinBB, 0, 0,
                                        /*AllowUnprofitablePlan=*/true);
    if (!Plan.LeftBB || !Plan.RightBB ||
        (Plan.Segments.empty() &&
         (Plan.LeftBB->size() > 1 || Plan.RightBB->size() > 1)))
      return false;

    double IntrinsicGain = Plan.Cost.getNetGain() - Plan.Cost.OuterBranchCredit;
    BasicBlock *NewEntry = BasicBlock::Create(Ctx, "mw.shared", F, JoinBB);
    DenseMap<Value *, Value *> MapL, MapR;
    BasicBlock *NewExit = nullptr;
    if (!Melder.emitMergedBlockBody(Plan, Cond, NewEntry, JoinBB, MapL, MapR,
                                    NewExit)) {
      NewEntry->eraseFromParent();
      return false;
    }

    auto resolveVal = [](Value *V,
                         const DenseMap<Value *, Value *> &Map) -> Value * {
      auto It = Map.find(V);
      return (It != Map.end()) ? It->second : V;
    };

    IRBuilder<> ExitB(NewExit);
    DDGB2BMelder::CleanSelectCache ExitSelCache;
    for (PHINode &PN : JoinBB->phis()) {
      int IdxA = PN.getBasicBlockIndex(Cur.EntryBB);
      int IdxB = PN.getBasicBlockIndex(Next.EntryBB);
      if (IdxA < 0 && IdxB < 0)
        continue;
      Value *RL = (IdxA >= 0) ? resolveVal(PN.getIncomingValue(IdxA), MapL)
                              : UndefValue::get(PN.getType());
      Value *RR = (IdxB >= 0) ? resolveVal(PN.getIncomingValue(IdxB), MapR)
                              : UndefValue::get(PN.getType());
      Value *MV = DDGB2BMelder::createCleanSelect(Cond, RL, RR, ExitB,
                                                  "mw.phi.sel", &ExitSelCache);
      if (IdxA >= 0 && IdxB >= 0) {
        if (IdxA > IdxB) {
          PN.removeIncomingValue(IdxA, false);
          PN.removeIncomingValue(IdxB, false);
        } else {
          PN.removeIncomingValue(IdxB, false);
          PN.removeIncomingValue(IdxA, false);
        }
      } else if (IdxA >= 0) {
        PN.removeIncomingValue(IdxA, false);
      } else {
        PN.removeIncomingValue(IdxB, false);
      }
      PN.addIncoming(MV, NewExit);
    }
    ExitB.CreateBr(JoinBB);

    if (Profile) {
      Profile->recordMergedBlock(NewEntry, Cur.EntryBB, Next.EntryBB,
                                 Plan.Cost.NMergedCount);
      if (NewExit != NewEntry)
        Profile->recordMergedBlock(NewExit, Cur.EntryBB, Next.EntryBB,
                                   Plan.Cost.NMergedCount);
    }

    BlocksToEraseLater.push_back(Cur.EntryBB);
    BlocksToEraseLater.push_back(Next.EntryBB);

    Cluster Merged;
    Merged.EntryBB = NewEntry;
    Merged.ExitBB = NewExit;
    collectRegionBlocksRPO(NewEntry, JoinBB, Merged.RegionBlocks);
    Merged.CanMerge = !Merged.RegionBlocks.empty();
    updateClusterMeta(Merged);
    Cur = std::move(Merged);
    OutIntrinsicGain = IntrinsicGain;
    OutOpKind = "B2B";
    return true;
  }

  // General path: Block ⊕ Region (B2R), Region ⊕ Block (R2B), or
  // Region ⊕ Region (R2R) via temporary canonical 2-way SynthDivBB +
  // RegionAnalyzer + RegionMelder (reusing U1c exact B2R match enumeration
  // and R2R flip enumeration k <= 6).
  if (Cur.RegionBlocks.empty() || Next.RegionBlocks.empty())
    return false;

  BasicBlock *SynthDivBB =
      BasicBlock::Create(Ctx, "mw.dp.div", F, Cur.EntryBB);
  BranchInst::Create(Cur.EntryBB, Next.EntryBB, Cond, SynthDivBB);

  // Wire DomBB temporarily with a switch reaching SynthDivBB + all OtherRoots
  // so DomBB strictly dominates SynthDivBB and all remaining arms stay live.
  // Save and ERASE DomBB's old terminator (never leave a parentless
  // Instruction in value use-lists while DominatorTree queries run).
  struct SavedTerm {
    enum { None, UncondBr, CondBr, Switch } Kind = None;
    Value *CondOrKey = nullptr;
    BasicBlock *Succ0 = nullptr;
    BasicBlock *Succ1 = nullptr;
    SmallVector<std::pair<ConstantInt *, BasicBlock *>, 16> Cases;
  } Saved;
  if (Instruction *OldT = DomBB->getTerminator()) {
    if (auto *BI = dyn_cast<BranchInst>(OldT)) {
      if (BI->isConditional()) {
        Saved.Kind = SavedTerm::CondBr;
        Saved.CondOrKey = BI->getCondition();
        Saved.Succ0 = BI->getSuccessor(0);
        Saved.Succ1 = BI->getSuccessor(1);
      } else {
        Saved.Kind = SavedTerm::UncondBr;
        Saved.Succ0 = BI->getSuccessor(0);
      }
    } else if (auto *SI = dyn_cast<SwitchInst>(OldT)) {
      Saved.Kind = SavedTerm::Switch;
      Saved.CondOrKey = SI->getCondition();
      Saved.Succ0 = SI->getDefaultDest();
      for (auto &C : SI->cases())
        Saved.Cases.push_back({C.getCaseValue(), C.getCaseSuccessor()});
    }
    OldT->eraseFromParent();
  }
  auto restoreDomTerm = [&]() {
    if (Saved.Kind == SavedTerm::UncondBr) {
      BranchInst::Create(Saved.Succ0, DomBB);
    } else if (Saved.Kind == SavedTerm::CondBr) {
      BranchInst::Create(Saved.Succ0, Saved.Succ1, Saved.CondOrKey, DomBB);
    } else if (Saved.Kind == SavedTerm::Switch) {
      SwitchInst *SI = SwitchInst::Create(Saved.CondOrKey, Saved.Succ0,
                                          Saved.Cases.size(), DomBB);
      for (auto &C : Saved.Cases)
        SI->addCase(C.first, C.second);
    }
  };
  auto *ZeroI32 = ConstantInt::get(Type::getInt32Ty(Ctx), 0);
  SmallVector<BasicBlock *, 16> LiveTargets;
  SmallPtrSet<BasicBlock *, 16> SeenTargets;
  SeenTargets.insert(SynthDivBB);
  for (BasicBlock *R : OtherRoots) {
    if (R && R != JoinBB && R != Cur.EntryBB && R != Next.EntryBB &&
        SeenTargets.insert(R).second)
      LiveTargets.push_back(R);
  }
  SwitchInst *TmpSw =
      SwitchInst::Create(ZeroI32, SynthDivBB, LiveTargets.size(), DomBB);
  for (unsigned K = 0; K < LiveTargets.size(); ++K)
    TmpSw->addCase(ConstantInt::get(Type::getInt32Ty(Ctx), K + 1),
                   LiveTargets[K]);

  // Register SynthDivBB counts into Profile so RegionMelder computes exact
  // wavefront-weighted R2R / B2R gain and synthetic-block profile propagation.
  if (Profile && Profile->hasProfile()) {
    double NL = WInfo.computeRangeWaves(Cur.MinArmIdx, Cur.MaxArmIdx);
    double NR = WInfo.computeRangeWaves(Next.MinArmIdx, Next.MaxArmIdx);
    double NTotal = WInfo.computeRangeWaves(
        std::min(Cur.MinArmIdx, Next.MinArmIdx),
        std::max(Cur.MaxArmIdx, Next.MaxArmIdx));
    double Both = std::min({NL, NR, std::max(0.0, NL + NR - NTotal)});
    double OnlyT = std::max(0.0, NL - Both);
    double OnlyF = std::max(0.0, NR - Both);
    Profile->setBBCount(SynthDivBB, NTotal);
    Profile->setBranchProf(SynthDivBB, OnlyT, OnlyF, Both);
  }

  DT.recalculate(*F);
  PDT.recalculate(*F);
  LI.releaseMemory();
  LI.analyze(DT);

  auto restoreOnFail = [&]() {
    TmpSw->eraseFromParent();
    restoreDomTerm();
    if (SynthDivBB->getTerminator())
      SynthDivBB->getTerminator()->eraseFromParent();
    SynthDivBB->eraseFromParent();
    DT.recalculate(*F);
    PDT.recalculate(*F);
    LI.releaseMemory();
    LI.analyze(DT);
  };

  if (!Utils::isValidMergeLocation(*SynthDivBB, PDT)) {
    restoreOnFail();
    return false;
  }

  RegionAnalyzer MA(SynthDivBB, DT, PDT);
  MA.computeRegionMatch();
  if (MA.regionMatchSize() == 0) {
    restoreOnFail();
    return false;
  }

  RegionMelder RM(MA, &TTI, nullptr, AA, &LI, Profile);
  RM.setSandboxDryRun(/*S=*/true, HashFn);
  RM.setAllowNegativeGain(true);

  double Gain = 0.0;
  double OuterCred = 0.0;
  const char *KindStr = "NONE";
  if (!RM.evaluateMergeGain(0, Gain, &OuterCred, &KindStr)) {
    restoreOnFail();
    return false;
  }

  // Enforce Step 5.3: Region ⊕ Region is only feasible when isomorphic (R2R),
  // not via partial sub-region match that leaves unmatched outer structure.
  bool CurIsReg = Cur.RegionBlocks.size() >= 2;
  bool NextIsReg = Next.RegionBlocks.size() >= 2;
  if (CurIsReg && NextIsReg && StringRef(KindStr) != "R2R") {
    restoreOnFail();
    return false;
  }

  if (!RM.merge(0)) {
    restoreOnFail();
    return false;
  }

  // Keep TmpSw as a valid temporary terminator on DomBB (caller rebuilds final
  // dispatch CFG once all merges complete; note TmpSw's default target is
  // SynthDivBB / merged entry).
  // If SynthDivBB became a trivial empty unconditional bridge, unwrap it.
  BasicBlock *NewEntry = SynthDivBB;
  if (auto *Br = dyn_cast<BranchInst>(SynthDivBB->getTerminator())) {
    if (Br->isUnconditional() && SynthDivBB->size() == 1 &&
        SynthDivBB->phis().empty() && Br->getSuccessor(0) != JoinBB) {
      NewEntry = Br->getSuccessor(0);
      SynthDivBB->replaceAllUsesWith(NewEntry);
      Br->eraseFromParent();
      SynthDivBB->eraseFromParent();
    }
  }

  // Note: RegionMelder::merge() already erased/reused old Cur/Next blocks.
  Cluster Merged;
  Merged.EntryBB = NewEntry;
  collectRegionBlocksRPO(NewEntry, JoinBB, Merged.RegionBlocks);
  Merged.ExitBB =
      Merged.RegionBlocks.empty() ? NewEntry : Merged.RegionBlocks.back();
  Merged.CanMerge = !Merged.RegionBlocks.empty();
  updateClusterMeta(Merged);
  Cur = std::move(Merged);
  OutIntrinsicGain = Gain - OuterCred;
  OutOpKind = KindStr;
  return true;
}

} // namespace

void MultiWayMelder::computeIntervalDispatchTable(
    const MultiWayPattern &Pat, DARMProfileInfo *Profile, const DataLayout &DL,
    bool IsNVPTX, double &OutOrigDispatchCost,
    SmallVectorImpl<SmallVector<double, 16>> &OutDisp) {
  const DARMCostModel &CM = getDARMCostModel();
  unsigned N = Pat.Arms.size();
  OutOrigDispatchCost = 0.0;
  OutDisp.assign(N, SmallVector<double, 16>(N, 0.0));
  if (N < 2)
    return;

  IntervalWaveInfo W;
  W.init(Pat, Profile);

  auto isAllStubs = [&](unsigned Lo, unsigned Hi) -> bool {
    for (unsigned K = Lo; K <= Hi; ++K)
      if (Pat.Arms[K].LeafBB != nullptr)
        return false;
    return true;
  };

  auto evalBranchCost = [&](unsigned Lo, unsigned Hi) -> double {
    if (Hi + 1 >= N)
      return 0.0; // Last interval: fallthrough target, no residual branch
    bool OneWay =
        isAllStubs(Lo, Hi) || (Hi + 1 == N - 1 && Pat.Arms[N - 1].LeafBB == nullptr);
    if (!Pat.IsSwitch && Lo == Hi && Lo < Pat.DispatchBBs.size()) {
      double NBr = W.DispNBr[Lo];
      double NBrBoth = W.DispNBrBoth[Lo];
      if (OneWay)
        return NBr * CM.CostSplit1Way;
      return NBrBoth * CM.CostSplit2Way +
             std::max(0.0, NBr - NBrBoth) * CM.CostSplit1Way;
    }
    double NNode = W.computeSuffixWaves(Pat, Lo);
    if (OneWay)
      return NNode * CM.CostSplit1Way;
    double NBoth = 0.0;
    if (!W.HasProf) {
      NBoth = W.DefaultP;
    } else {
      double NL = W.computeRangeWaves(Lo, Hi);
      double NR = W.computeSuffixWaves(Pat, Hi + 1);
      NBoth = std::min({NL, NR, std::max(0.0, NL + NR - NNode)});
    }
    return NBoth * CM.CostSplit2Way +
           std::max(0.0, NNode - NBoth) * CM.CostSplit1Way;
  };

  // Precompute non-terminator instruction weight sum of each ladder DispatchBB.
  SmallVector<double, 16> DispInstWeight(Pat.DispatchBBs.size(), 0.0);
  if (!Pat.IsSwitch) {
    for (unsigned D = 0; D < Pat.DispatchBBs.size(); ++D) {
      double SumW = 0.0;
      for (const Instruction &Inst : *Pat.DispatchBBs[D]) {
        if (Inst.isTerminator())
          continue;
        SumW += CM.getInstructionWeight(&Inst, DL, IsNVPTX);
      }
      DispInstWeight[D] = SumW;
    }
  }

  // Exact original unmerged dispatch branch cost == sum_{k=0..N-1} BrDisp(k..k).
  for (unsigned K = 0; K < N; ++K)
    OutOrigDispatchCost += evalBranchCost(K, K);

  // Additive per-interval dispatch cost:
  //   Disp[l][r] = BrDisp(l..r) + PredDisp(l..r) + HoistDisp(l..r)
  for (unsigned L = 0; L < N; ++L) {
    double NNodeL = W.computeSuffixWaves(Pat, L);
    for (unsigned R = L; R < N; ++R) {
      double BrCost = evalBranchCost(L, R);
      double PredCost = 0.0;
      double HoistCost = 0.0;

      if (R > L) {
        if (Pat.IsSwitch) {
          unsigned Ops = (R - L); // mw.cl.or
          if (R == N - 1 && Pat.Arms[N - 1].IsSwitchDefault)
            Ops += 1; // mw.def
          PredCost =
              W.EntryWaves * CM.NonFoldableFlipXorCost * static_cast<double>(Ops);
        } else {
          // Per-interval hoisting of DispatchBBs[L+1 .. min(R, N-2)] into
          // GroupDispBB[m] (at NNodeL waves).
          unsigned MaxD = std::min(R, N - 2);
          if (W.HasProf) {
            for (unsigned D = L + 1; D <= MaxD && D < Pat.DispatchBBs.size(); ++D) {
              double ExtraW = std::max(0.0, NNodeL - W.DispNBr[D]);
              HoistCost += ExtraW * DispInstWeight[D];
            }
          }
          // Non-monotonic ladders also synthesize interval prefix ORs and any
          // non-foldable NOTs for TakeLeftConds[L..MaxD] inside GroupDispBB[m].
          if (!Pat.IsMonotonicLadder) {
            unsigned Ops = (MaxD > L) ? (MaxD - L) : 0; // interval prefix ORs
            for (unsigned CI = L; CI <= MaxD && CI < Pat.TakeLeftOnTrue.size();
                 ++CI) {
              if (!Pat.TakeLeftOnTrue[CI]) {
                Value *TmpRaw = Pat.TakeLeftRawCond[CI];
                if (!DDGB2BMelder::stripNotCondition(TmpRaw))
                  Ops += 1; // mw.not
              }
            }
            PredCost = NNodeL * CM.NonFoldableFlipXorCost *
                       static_cast<double>(Ops);
          }
        }
      }
      OutDisp[L][R] = BrCost + PredCost + HoistCost;
    }
  }
}

IntervalRowResult MultiWayMelder::evaluateIntervalRowInSandbox(
    MultiWayPattern &Pat, unsigned StartIdx, DominatorTree &DT,
    PostDominatorTree &PDT, LoopInfo &LI, const TargetTransformInfo &TTI,
    AAResults *AA, DARMProfileInfo *Profile, StringRef OrigFnName) {
  IntervalRowResult Res;
  unsigned N = Pat.Arms.size();
  Res.CumOpGain.assign(N, -1e30);
  Res.Feasible.assign(N, false);
  Res.StepKinds.resize(N);
  if (StartIdx + 1 >= N)
    return Res;

  Function *F = Pat.EntryBB->getParent();
  LLVMContext &Ctx = F->getContext();
  StringRef HashFn = OrigFnName.empty() ? F->getName() : OrigFnName;
  IntervalWaveInfo WInfo;
  WInfo.init(Pat, Profile);

  // Hoist all ladder DispatchBBs[1..] into EntryBB inside this sandbox so all
  // conditions dominate every arm in [StartIdx..N-1].
  Instruction *EntryTerm = Pat.EntryBB->getTerminator();
  if (!Pat.IsSwitch) {
    for (unsigned D = 1; D < Pat.DispatchBBs.size(); ++D) {
      SmallVector<Instruction *, 8> ToMove;
      for (Instruction &Inst : *Pat.DispatchBBs[D])
        if (!Inst.isTerminator())
          ToMove.push_back(&Inst);
      for (Instruction *Inst : ToMove) {
        DDGB2BMelder::sanitizeSpeculatedInst(Inst);
        Inst->moveBefore(EntryTerm);
      }
    }
  }

  // Materialize normalized conditions in EntryBB.
  IRBuilder<> EB(EntryTerm);
  SmallVector<Value *, 16> TakeLeftConds;
  SmallVector<Value *, 16> IntPref;
  SmallVector<Value *, 16> ArmPreds;
  if (!Pat.IsSwitch) {
    TakeLeftConds.resize(Pat.TakeLeftRawCond.size());
    for (unsigned I = 0; I < Pat.TakeLeftRawCond.size(); ++I) {
      Value *Raw = Pat.TakeLeftRawCond[I];
      if (Pat.TakeLeftOnTrue[I]) {
        TakeLeftConds[I] = Raw;
      } else {
        Value *U = Raw;
        if (DDGB2BMelder::stripNotCondition(U))
          TakeLeftConds[I] = U;
        else
          TakeLeftConds[I] = EB.CreateNot(Raw, "mw.not");
      }
    }
    if (!Pat.IsMonotonicLadder) {
      IntPref.assign(N, nullptr);
      for (unsigned K = StartIdx; K + 1 < N; ++K) {
        IntPref[K] = (K == StartIdx)
                         ? TakeLeftConds[K]
                         : EB.CreateOr(IntPref[K - 1], TakeLeftConds[K],
                                       "mw.ipref");
      }
    }
  } else {
    ArmPreds.assign(N, nullptr);
    Value *AnyNonDef = nullptr;
    int DefIdx = -1;
    for (unsigned I = 0; I < N; ++I) {
      if (Pat.Arms[I].IsSwitchDefault) {
        DefIdx = static_cast<int>(I);
        continue;
      }
      Value *P = nullptr;
      for (ConstantInt *C : Pat.Arms[I].SwitchCases) {
        Value *Eq = EB.CreateICmpEQ(Pat.SwitchKey, C, "mw.case");
        P = P ? EB.CreateOr(P, Eq, "mw.case.or") : Eq;
      }
      ArmPreds[I] = P;
      AnyNonDef = AnyNonDef ? EB.CreateOr(AnyNonDef, P, "mw.any") : P;
    }
    if (DefIdx >= 0) {
      ArmPreds[DefIdx] =
          AnyNonDef ? EB.CreateNot(AnyNonDef, "mw.def")
                    : ConstantInt::getTrue(Type::getInt1Ty(Ctx));
    }
    IntPref.assign(N, nullptr);
    for (unsigned K = StartIdx; K + 1 < N; ++K) {
      IntPref[K] =
          (K == StartIdx)
              ? ArmPreds[K]
              : EB.CreateOr(IntPref[K - 1], ArmPreds[K], "mw.sw.pref");
    }
  }

  // Materialize initial Cluster objects (creating stubs for empty arms).
  SmallVector<Cluster, 16> Clusters(N);
  for (unsigned I = 0; I < N; ++I) {
    Cluster &C = Clusters[I];
    if (Pat.Arms[I].LeafBB) {
      C.RegionBlocks.assign(Pat.Arms[I].RegionBlocks.begin(),
                            Pat.Arms[I].RegionBlocks.end());
      C.EntryBB = C.RegionBlocks.front();
      C.ExitBB = C.RegionBlocks.back();
      C.IsStub = false;
    } else {
      BasicBlock *Stub = BasicBlock::Create(Ctx, "mw.stub", F, Pat.JoinBB);
      BranchInst::Create(Pat.JoinBB, Stub);
      BasicBlock *ParentDisp = Pat.Arms[I].ParentDispatchBB;
      for (PHINode &PN : Pat.JoinBB->phis()) {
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
      if (Profile && Profile->hasProfile())
        Profile->setBBCount(Stub, WInfo.ArmCount[I]);
      C.EntryBB = Stub;
      C.ExitBB = Stub;
      C.RegionBlocks.push_back(Stub);
      C.IsStub = true;
    }
    C.CanMerge = true;
    C.ArmIndices.push_back(I);
    C.MinArmIdx = I;
    C.MaxArmIdx = I;
    C.IsContiguous = true;
    C.SwitchCases.append(Pat.Arms[I].SwitchCases.begin(),
                         Pat.Arms[I].SwitchCases.end());
    C.HasSwitchDefault = Pat.Arms[I].IsSwitchDefault;
  }

  // Detach old intermediate ladder dispatch terminators and point EntryBB to
  // all arms so DT/PDT stay clean if RegionMelder runs inside the sandbox.
  if (!Pat.IsSwitch && Pat.DispatchBBs.size() > 1) {
    Pat.EntryBB->getTerminator()->eraseFromParent();
    for (unsigned D = 1; D < Pat.DispatchBBs.size(); ++D)
      Pat.DispatchBBs[D]->getTerminator()->eraseFromParent();
    auto *Zero = ConstantInt::get(Type::getInt32Ty(Ctx), 0);
    SwitchInst *Sw = SwitchInst::Create(Zero, Clusters[0].EntryBB, N - 1, Pat.EntryBB);
    for (unsigned I = 1; I < N; ++I)
      Sw->addCase(ConstantInt::get(Type::getInt32Ty(Ctx), I), Clusters[I].EntryBB);
    for (unsigned D = 1; D < Pat.DispatchBBs.size(); ++D)
      Pat.DispatchBBs[D]->eraseFromParent();
    DT.recalculate(*F);
    PDT.recalculate(*F);
    LI.releaseMemory();
    LI.analyze(DT);
  }

  Cluster Cur = Clusters[StartIdx];
  double CumGain = 0.0;
  SmallVector<std::string, 8> CurKinds;
  SmallVector<BasicBlock *, 32> UnusedErase;

  for (unsigned J = StartIdx + 1; J < N; ++J) {
    Value *StepCond = nullptr;
    if (!Pat.IsSwitch && Pat.IsMonotonicLadder)
      StepCond = TakeLeftConds[J - 1];
    else
      StepCond = IntPref[J - 1];

    SmallVector<BasicBlock *, 16> OtherRoots;
    for (unsigned K = 0; K < N; ++K) {
      if (K < StartIdx || K > J)
        OtherRoots.push_back(Clusters[K].EntryBB);
    }

    double StepGain = 0.0;
    std::string OpKind;
    Res.NumOpCalls++;
    if (!mergeClusterPairUnified(Cur, Clusters[J], Pat.EntryBB, Pat.JoinBB,
                                 StepCond, OtherRoots, WInfo, Pat, DT, PDT, LI,
                                 TTI, AA, Profile, HashFn, /*IsSandbox=*/true,
                                 UnusedErase, StepGain, OpKind)) {
      break; // Step 5.4: infeasible (-inf) stops extending right from StartIdx
    }
    CumGain += StepGain;
    CurKinds.push_back(OpKind);
    Res.Feasible[J] = true;
    Res.CumOpGain[J] = CumGain;
    Res.StepKinds[J] = CurKinds;
  }
  return Res;
}

bool MultiWayMelder::applyIntervalGrouping(
    MultiWayPattern &Pat, const SmallVectorImpl<IntervalGroupSpec> &Groups,
    DominatorTree &DT, PostDominatorTree &PDT, LoopInfo &LI,
    const TargetTransformInfo &TTI, const GPUDivergenceAnalysis *GPUDA,
    AAResults *AA, bool ForceMerging, DARMProfileInfo *Profile, bool IsSandbox,
    StringRef OrigFnName) {
  (void)GPUDA;
  (void)ForceMerging;
  unsigned N = Pat.Arms.size();
  unsigned K = Groups.size();
  if (N < 2 || K == 0)
    return false;
  bool AnyMerged = false;
  for (const auto &G : Groups)
    if (G.End > G.Start)
      AnyMerged = true;
  if (!AnyMerged)
    return false;

  Function *F = Pat.EntryBB->getParent();
  LLVMContext &Ctx = F->getContext();
  StringRef HashFn = OrigFnName.empty() ? F->getName() : OrigFnName;
  bool HasProf = (Profile && Profile->hasProfile());
  IntervalWaveInfo WInfo;
  WInfo.init(Pat, Profile);

  // Materialize initial Cluster structs for all N arms.
  // Only create mw.stub BBs for empty arms that belong to a merged group (End > Start).
  SmallVector<bool, 16> ArmInMergedGroup(N, false);
  for (const auto &G : Groups)
    if (G.End > G.Start)
      for (unsigned A = G.Start; A <= G.End; ++A)
        ArmInMergedGroup[A] = true;

  SmallVector<Cluster, 16> ArmClusters(N);
  SmallVector<BasicBlock *, 32> BlocksToEraseLater;
  SmallVector<Instruction *, 32> SynthesizedPredInsts;
  auto trackPred = [&](Value *V) -> Value * {
    if (auto *I = dyn_cast_or_null<Instruction>(V))
      SynthesizedPredInsts.push_back(I);
    return V;
  };

  for (unsigned I = 0; I < N; ++I) {
    Cluster &C = ArmClusters[I];
    if (Pat.Arms[I].LeafBB) {
      C.RegionBlocks.assign(Pat.Arms[I].RegionBlocks.begin(),
                            Pat.Arms[I].RegionBlocks.end());
      C.EntryBB = C.RegionBlocks.front();
      C.ExitBB = C.RegionBlocks.back();
      C.IsStub = false;
    } else if (ArmInMergedGroup[I] || Pat.IsSwitch) {
      BasicBlock *Stub = BasicBlock::Create(Ctx, "mw.stub", F, Pat.JoinBB);
      BranchInst::Create(Pat.JoinBB, Stub);
      BasicBlock *ParentDisp = Pat.Arms[I].ParentDispatchBB;
      for (PHINode &PN : Pat.JoinBB->phis()) {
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
      if (HasProf)
        Profile->setBBCount(Stub, WInfo.ArmCount[I]);
      C.EntryBB = Stub;
      C.ExitBB = Stub;
      C.RegionBlocks.push_back(Stub);
      C.IsStub = true;
    } else {
      // Singleton stub arm: jumps directly to JoinBB from its dispatch block.
      C.EntryBB = Pat.JoinBB;
      C.ExitBB = Pat.JoinBB;
      C.IsStub = true;
    }
    C.CanMerge = true;
    C.ArmIndices.push_back(I);
    C.MinArmIdx = I;
    C.MaxArmIdx = I;
    C.IsContiguous = true;
    C.SwitchCases.append(Pat.Arms[I].SwitchCases.begin(),
                         Pat.Arms[I].SwitchCases.end());
    C.HasSwitchDefault = Pat.Arms[I].IsSwitchDefault;
  }

  if (Pat.IsSwitch) {
    // Switch: EntryBB dominates all arms. Lazily synthesize ArmPreds for
    // merged groups only.
    SmallVector<Value *, 16> ArmPreds(N, nullptr);
    Instruction *EntryTerm = Pat.EntryBB->getTerminator();
    IRBuilder<> EB(EntryTerm);
    Value *AnyNonDef = nullptr;
    int DefIdx = -1;
    bool NeedDefPred = false;
    for (const auto &G : Groups)
      if (G.End > G.Start && G.End == N - 1 && Pat.Arms[N - 1].IsSwitchDefault)
        NeedDefPred = true;
    for (unsigned I = 0; I < N; ++I) {
      if (Pat.Arms[I].IsSwitchDefault) {
        DefIdx = static_cast<int>(I);
        continue;
      }
      if (!ArmInMergedGroup[I] && !NeedDefPred)
        continue;
      Value *P = nullptr;
      for (ConstantInt *C : Pat.Arms[I].SwitchCases) {
        Value *Eq = trackPred(EB.CreateICmpEQ(Pat.SwitchKey, C, "mw.case"));
        P = P ? trackPred(EB.CreateOr(P, Eq, "mw.case.or")) : Eq;
      }
      ArmPreds[I] = P;
      if (NeedDefPred)
        AnyNonDef =
            AnyNonDef ? trackPred(EB.CreateOr(AnyNonDef, P, "mw.any")) : P;
    }
    if (NeedDefPred && DefIdx >= 0) {
      ArmPreds[DefIdx] =
          AnyNonDef ? trackPred(EB.CreateNot(AnyNonDef, "mw.def"))
                    : ConstantInt::getTrue(Type::getInt1Ty(Ctx));
    }

    SmallVector<Cluster, 16> FinalClusters;
    FinalClusters.reserve(K);
    for (unsigned M = 0; M < K; ++M) {
      const auto &G = Groups[M];
      Cluster Cur = ArmClusters[G.Start];
      if (G.End > G.Start) {
        Value *Pref = nullptr;
        for (unsigned J = G.Start + 1; J <= G.End; ++J) {
          IRBuilder<> PB(Pat.EntryBB->getTerminator());
          Pref = (J == G.Start + 1)
                     ? ArmPreds[G.Start]
                     : trackPred(PB.CreateOr(Pref, ArmPreds[J - 1], "mw.cl.or"));
          SmallVector<BasicBlock *, 16> OtherRoots;
          for (const auto &FC : FinalClusters)
            OtherRoots.push_back(FC.EntryBB);
          for (unsigned U = J + 1; U < N; ++U)
            OtherRoots.push_back(ArmClusters[U].EntryBB);
          double StepGain = 0.0;
          std::string OpKind;
          bool OK = mergeClusterPairUnified(
              Cur, ArmClusters[J], Pat.EntryBB, Pat.JoinBB, Pref, OtherRoots,
              WInfo, Pat, DT, PDT, LI, TTI, AA, Profile, HashFn, IsSandbox,
              BlocksToEraseLater, StepGain, OpKind);
          if (!OK)
            return false;
        }
      }
      FinalClusters.push_back(std::move(Cur));
    }

    // Rebuild EntryBB terminator: unconditional br if K==1, else compacted Switch.
    Pat.EntryBB->getTerminator()->eraseFromParent();
    if (K == 1) {
      BranchInst::Create(FinalClusters[0].EntryBB, Pat.EntryBB);
      if (HasProf)
        Profile->clearBranchProf(Pat.EntryBB);
    } else {
      unsigned DefC = K - 1;
      for (unsigned M = 0; M < K; ++M)
        if (FinalClusters[M].HasSwitchDefault) {
          DefC = M;
          break;
        }
      unsigned TotCases = 0;
      for (unsigned M = 0; M < K; ++M)
        if (M != DefC)
          TotCases += FinalClusters[M].SwitchCases.size();
      SwitchInst *NewSI = SwitchInst::Create(
          Pat.SwitchKey, FinalClusters[DefC].EntryBB, TotCases, Pat.EntryBB);
      for (unsigned M = 0; M < K; ++M) {
        if (M == DefC)
          continue;
        for (ConstantInt *CV : FinalClusters[M].SwitchCases)
          NewSI->addCase(CV, FinalClusters[M].EntryBB);
      }
      if (HasProf)
        Profile->clearBranchProf(Pat.EntryBB);
    }
  } else {
    // Else-if ladder: per-interval sequential dispatch + per-interval hoisting!
    // Group m covers [L..R]:
    //   - If L <= N-2: GroupDispBB[m] = Pat.DispatchBBs[L]; hoist
    //     Pat.DispatchBBs[L+1 .. min(R, N-2)] into GroupDispBB[m].
    //   - If L == N-1 (singleton last arm): no dispatch block needed.
    SmallVector<BasicBlock *, 16> GroupDispBB(K, nullptr);
    SmallVector<Value *, 16> GroupBranchCond(K, nullptr);
    SmallVector<Cluster, 16> FinalClusters;
    FinalClusters.reserve(K);

    for (unsigned M = 0; M < K; ++M) {
      const auto &G = Groups[M];
      unsigned L = G.Start, R = G.End;
      if (L < Pat.DispatchBBs.size())
        GroupDispBB[M] = Pat.DispatchBBs[L];

      if (R == L) {
        // Singleton group: zero hoisting, zero extra predicate ops.
        if (L < Pat.TakeLeftRawCond.size())
          GroupBranchCond[M] = Pat.TakeLeftRawCond[L];
        FinalClusters.push_back(ArmClusters[L]);
        continue;
      }

      // Merged group [L..R] (R > L): hoist DispatchBBs[L+1..min(R, N-2)] into
      // GroupDispBB[M], then merge A_L ⊕ A_{L+1} ⊕ ... ⊕ A_R.
      BasicBlock *DispM = GroupDispBB[M];
      assert(DispM && "Merged ladder group must have a dispatch block");
      unsigned MaxD = std::min(R, N - 2);
      Instruction *DispTerm = DispM->getTerminator();
      for (unsigned D = L + 1; D <= MaxD && D < Pat.DispatchBBs.size(); ++D) {
        SmallVector<Instruction *, 8> ToMove;
        for (Instruction &Inst : *Pat.DispatchBBs[D])
          if (!Inst.isTerminator())
            ToMove.push_back(&Inst);
        for (Instruction *Inst : ToMove) {
          DDGB2BMelder::sanitizeSpeculatedInst(Inst);
          Inst->moveBefore(DispTerm);
        }
        BlocksToEraseLater.push_back(Pat.DispatchBBs[D]);
      }

      // Materialize normalized TakeLeftConds[L..MaxD] inside DispM.
      IRBuilder<> DB(DispTerm);
      SmallVector<Value *, 16> LocalTL(MaxD - L + 1, nullptr);
      for (unsigned D = L; D <= MaxD; ++D) {
        Value *Raw = Pat.TakeLeftRawCond[D];
        if (Pat.TakeLeftOnTrue[D]) {
          LocalTL[D - L] = Raw;
        } else {
          Value *U = Raw;
          if (DDGB2BMelder::stripNotCondition(U))
            LocalTL[D - L] = U;
          else
            LocalTL[D - L] = trackPred(DB.CreateNot(Raw, "mw.not"));
        }
      }
      SmallVector<Value *, 16> LocalPref(MaxD - L + 1, nullptr);
      if (!Pat.IsMonotonicLadder) {
        for (unsigned D = L; D <= MaxD; ++D) {
          unsigned Off = D - L;
          LocalPref[Off] =
              (Off == 0)
                  ? LocalTL[0]
                  : trackPred(DB.CreateOr(LocalPref[Off - 1], LocalTL[Off],
                                          "mw.cl.or"));
        }
      }

      if (R < N - 1)
        GroupBranchCond[M] =
            Pat.IsMonotonicLadder ? LocalTL[R - L] : LocalPref[R - L];

      // Merge arms L .. R left-to-right.
      Cluster Cur = ArmClusters[L];
      for (unsigned J = L + 1; J <= R; ++J) {
        Value *StepCond = Pat.IsMonotonicLadder ? LocalTL[(J - 1) - L]
                                                : LocalPref[(J - 1) - L];
        SmallVector<BasicBlock *, 16> OtherRoots;
        for (unsigned U = J + 1; U <= R; ++U)
          OtherRoots.push_back(ArmClusters[U].EntryBB);
        if (R + 1 < N) {
          BasicBlock *NextRest =
              (R + 1 < Pat.DispatchBBs.size()) ? Pat.DispatchBBs[R + 1]
                                               : ArmClusters[N - 1].EntryBB;
          OtherRoots.push_back(NextRest);
        }
        double StepGain = 0.0;
        std::string OpKind;
        bool OK = mergeClusterPairUnified(
            Cur, ArmClusters[J], DispM, Pat.JoinBB, StepCond, OtherRoots, WInfo,
            Pat, DT, PDT, LI, TTI, AA, Profile, HashFn, IsSandbox,
            BlocksToEraseLater, StepGain, OpKind);
        if (!OK)
          return false;
      }
      FinalClusters.push_back(std::move(Cur));
    }

    // Wire sequential dispatch chain across GroupDispBB[0..K-1] and register
    // exact per-block & per-branch profile counts.
    for (unsigned M = 0; M < K; ++M) {
      const auto &G = Groups[M];
      BasicBlock *DispM = GroupDispBB[M];
      if (!DispM)
        continue; // Last singleton arm [N-1..N-1], jumped to by DispM[M-1]
      if (DispM->getTerminator())
        DispM->getTerminator()->eraseFromParent();

      if (G.End == N - 1) {
        // Last group (merged [L..N-1]): unconditional jump to cluster entry.
        BranchInst::Create(FinalClusters[M].EntryBB, DispM);
        if (HasProf) {
          Profile->setBBCount(DispM, WInfo.computeSuffixWaves(Pat, G.Start));
          Profile->clearBranchProf(DispM);
        }
      } else {
        BasicBlock *NextTarget =
            GroupDispBB[M + 1] ? GroupDispBB[M + 1] : FinalClusters[M + 1].EntryBB;
        // If the next group is a singleton stub [N-1..N-1], update JoinBB PHI
        // incoming from Pat.Arms[N-1].ParentDispatchBB to DispM.
        if (!GroupDispBB[M + 1] && FinalClusters[M + 1].IsStub) {
          BasicBlock *OldParent = Pat.Arms[N - 1].ParentDispatchBB;
          if (OldParent && OldParent != DispM) {
            for (PHINode &PN : Pat.JoinBB->phis()) {
              int Idx = PN.getBasicBlockIndex(OldParent);
              if (Idx >= 0)
                PN.setIncomingBlock(Idx, DispM);
            }
          }
        }
        BasicBlock *TrueT = FinalClusters[M].EntryBB;
        BasicBlock *FalseT = NextTarget;
        Value *BrCond = GroupBranchCond[M];
        if (G.Start == G.End && !Pat.TakeLeftOnTrue[G.Start])
          std::swap(TrueT, FalseT);
        DDGB2BMelder::createCleanCondBranch(BrCond, TrueT, FalseT, DispM);

        if (HasProf) {
          double NTotal = WInfo.computeSuffixWaves(Pat, G.Start);
          double NL = WInfo.computeRangeWaves(G.Start, G.End);
          double NR = WInfo.computeSuffixWaves(Pat, G.End + 1);
          double Both = std::min({NL, NR, std::max(0.0, NL + NR - NTotal)});
          double OnlyT = std::max(0.0, NL - Both);
          double OnlyF = std::max(0.0, NR - Both);
          if (auto *Br = dyn_cast<BranchInst>(DispM->getTerminator())) {
            if (Br->isConditional() && Br->getSuccessor(0) == NextTarget)
              std::swap(OnlyT, OnlyF);
          }
          Profile->setBBCount(DispM, NTotal);
          Profile->setBranchProf(DispM, OnlyT, OnlyF, Both);
        }
      }
    }
  }

  // Fold any trivial 1-incoming PHIs in JoinBB.
  SmallVector<PHINode *, 8> SinglePhis;
  for (PHINode &PN : Pat.JoinBB->phis())
    if (PN.getNumIncomingValues() == 1)
      SinglePhis.push_back(&PN);
  for (PHINode *PN : SinglePhis) {
    PN->replaceAllUsesWith(PN->getIncomingValue(0));
    PN->eraseFromParent();
  }

  // Erase dead merged leaf blocks and hoisted intermediate dispatch blocks.
  SmallPtrSet<BasicBlock *, 32> Erased;
  for (BasicBlock *DeadBB : BlocksToEraseLater) {
    if (!DeadBB || !Erased.insert(DeadBB).second)
      continue;
    if (DeadBB->getTerminator())
      DeadBB->getTerminator()->eraseFromParent();
    while (!DeadBB->empty()) {
      Instruction &I = DeadBB->back();
      if (!I.use_empty())
        I.replaceAllUsesWith(UndefValue::get(I.getType()));
      I.eraseFromParent();
    }
    DeadBB->eraseFromParent();
  }

  // Dead-predicate DCE.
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

  DT.recalculate(*F);
  PDT.recalculate(*F);
  LI.releaseMemory();
  LI.analyze(DT);
  assert(!verifyFunction(*F, &errs()) &&
         "MultiWayMelder::applyIntervalGrouping generated invalid LLVM IR!");
  return true;
}

bool MultiWayMelder::evaluateOpaqueTailAt(
    BasicBlock *BB, const DominatorTree &DT, const LoopInfo &LI,
    const TargetTransformInfo &TTI, const GPUDivergenceAnalysis *GPUDA,
    AAResults *AA, bool ForceMerging, DARMProfileInfo *Profile, double &OutGain,
    StringRef OrigFnName) {
  OutGain = 0.0;
  if (MultiWayMode == MultiWayOrderMode::Off || !BB)
    return false;
  DDGB2BMelder Melder(&TTI, GPUDA, AA, &DT, &LI);
  StringRef HashFn =
      OrigFnName.empty() ? BB->getParent()->getName() : OrigFnName;
  Melder.setSilentDryRun(true, HashFn);
  Melder.setProfile(Profile);
  SmallPtrSet<BasicBlock *, 32> DummyTouched, DummyVisited;
  return tryMeldOpaqueTailElseIfPair(BB, Melder, DT, LI, GPUDA, ForceMerging,
                                     DummyTouched, DummyVisited, Profile,
                                     /*DryRun=*/true, &OutGain,
                                     /*SilentLog=*/true);
}

bool MultiWayMelder::applyOpaqueTailAt(
    BasicBlock *BB, DominatorTree &DT, PostDominatorTree &PDT, LoopInfo &LI,
    const TargetTransformInfo &TTI, const GPUDivergenceAnalysis *GPUDA,
    AAResults *AA, bool ForceMerging, DARMProfileInfo *Profile, bool IsSandbox,
    StringRef OrigFnName) {
  if (MultiWayMode == MultiWayOrderMode::Off || !BB)
    return false;
  Function &F = *BB->getParent();
  DDGB2BMelder Melder(&TTI, GPUDA, AA, &DT, &LI);
  StringRef HashFn = OrigFnName.empty() ? F.getName() : OrigFnName;
  if (IsSandbox)
    Melder.setSilentDryRun(true, HashFn);
  Melder.setProfile(Profile);
  SmallPtrSet<BasicBlock *, 32> DummyTouched, DummyVisited;
  bool Changed = tryMeldOpaqueTailElseIfPair(
      BB, Melder, DT, LI, GPUDA, ForceMerging, DummyTouched, DummyVisited,
      Profile, /*DryRun=*/false, nullptr, /*SilentLog=*/IsSandbox);
  if (Changed) {
    DT.recalculate(F);
    PDT.recalculate(F);
    LI.releaseMemory();
    LI.analyze(DT);
    assert(!verifyFunction(F, &errs()) &&
           "MultiWayMelder::applyOpaqueTailAt generated invalid LLVM IR!");
  }
  return Changed;
}

bool MultiWayMelder::evaluateGreedyFallbackAt(
    BasicBlock *BB, DominatorTree &DT, PostDominatorTree &PDT, LoopInfo &LI,
    const TargetTransformInfo &TTI, const GPUDivergenceAnalysis *GPUDA,
    AAResults *AA, bool ForceMerging, DARMProfileInfo *Profile, double &OutGain,
    SmallVectorImpl<std::pair<unsigned, unsigned>> *OutWinPairs,
    StringRef OrigFnName) {
  OutGain = 0.0;
  if (OutWinPairs)
    OutWinPairs->clear();
  if (MultiWayMode == MultiWayOrderMode::Off || !BB)
    return false;

  DDGB2BMelder Melder(&TTI, GPUDA, AA, &DT, &LI);
  StringRef HashFn = OrigFnName.empty() ? BB->getParent()->getName() : OrigFnName;
  Melder.setSilentDryRun(true, HashFn);
  Melder.setProfile(Profile);

  MultiWayPattern Pat;
  if (!recognizeSwitch(BB, PDT, Pat) && !recognizeLadder(BB, PDT, Pat))
    return false;
  SmallPtrSet<BasicBlock *, 32> UnusedErased;
  int CachedHotPeak = -1;
  double BestEval = 0.0;
  SmallVector<std::pair<unsigned, unsigned>, 16> WinPairs;
  bool OK = meldMultiWayPattern(
      Pat, Melder, DT, LI, TTI, GPUDA, ForceMerging, &CachedHotPeak,
      UnusedErased, Profile, /*SandboxMode=*/false, /*ReplayPairs=*/nullptr,
      &BestEval, &WinPairs, /*PlanOnly=*/true, /*SilentLog=*/true, HashFn);
  if (!OK)
    return false;
  OutGain = BestEval;
  if (OutWinPairs)
    OutWinPairs->assign(WinPairs.begin(), WinPairs.end());
  return true;
}

bool MultiWayMelder::applyGreedyFallbackAt(
    BasicBlock *BB, DominatorTree &DT, PostDominatorTree &PDT, LoopInfo &LI,
    const TargetTransformInfo &TTI, const GPUDivergenceAnalysis *GPUDA,
    AAResults *AA, bool ForceMerging, DARMProfileInfo *Profile,
    const SmallVectorImpl<std::pair<unsigned, unsigned>> *ReplayPairs,
    bool IsSandbox, StringRef OrigFnName) {
  if (MultiWayMode == MultiWayOrderMode::Off || !BB)
    return false;
  Function &F = *BB->getParent();

  DDGB2BMelder Melder(&TTI, GPUDA, AA, &DT, &LI);
  StringRef HashFn = OrigFnName.empty() ? F.getName() : OrigFnName;
  if (IsSandbox)
    Melder.setSilentDryRun(true, HashFn);
  Melder.setProfile(Profile);

  MultiWayPattern Pat;
  if (!recognizeSwitch(BB, PDT, Pat) && !recognizeLadder(BB, PDT, Pat))
    return false;
  SmallPtrSet<BasicBlock *, 32> ErasedBBs;
  int CachedHotPeak = -1;
  const SmallVectorImpl<std::pair<unsigned, unsigned>> *UseReplay =
      (ReplayPairs && !ReplayPairs->empty()) ? ReplayPairs : nullptr;
  bool Changed = meldMultiWayPattern(
      Pat, Melder, DT, LI, TTI, GPUDA, ForceMerging, &CachedHotPeak, ErasedBBs,
      Profile, /*SandboxMode=*/false, UseReplay, nullptr, nullptr,
      /*PlanOnly=*/false, /*SilentLog=*/IsSandbox, HashFn);
  if (Changed) {
    DT.recalculate(F);
    PDT.recalculate(F);
    LI.releaseMemory();
    LI.analyze(DT);
    assert(!verifyFunction(F, &errs()) &&
           "MultiWayMelder::applyGreedyFallbackAt generated invalid LLVM IR!");
  }
  return Changed;
}

} // namespace llvm
