#include "RegionReplicator.h"
#include "DDGB2BMelder.h"
#include "llvm/ADT/iterator_range.h"
#include "llvm/Analysis/Loads.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"

using namespace llvm;

Region *RegionReplicator::replicate(BasicBlock *ExpandedBlock,
                                    BasicBlock *MatchedBlock,
                                    Region *RegionToReplicate) {
  // replicate the CFG of region and place the ExpandedBlock in right place
  BasicBlock *ReplicatedEntry =
      replicateCFG(ExpandedBlock, MatchedBlock, RegionToReplicate);

  // recompute CF analysis
  MA.recomputeControlFlowAnalyses();

  Region *ReplicatedR = MA.getRI()->getRegionFor(ReplicatedEntry);
  // place PHI nodes in the replicated region for correct def-use
  addPhiNodes(ExpandedBlock, ReplicatedR);

  // concretize the branch conditions within the replicated region
  concretizeBranchConditions(ExpandedBlock, ReplicatedR);

  fullPredicateStores(MA.getRI()->getRegionFor(MatchedBlock), MatchedBlock);

  return ReplicatedR;
}

void RegionReplicator::getBasicBlockMapping(
    DenseMap<BasicBlock *, BasicBlock *> &Map, bool IsExpandingLeft) {
  for (auto It : Mapping) {
    BasicBlock *Orig = It.first;
    BasicBlock *Replicated = It.second;
    if (IsExpandingLeft) {
      Map.insert(std::pair<BasicBlock *, BasicBlock *>(Replicated, Orig));
    } else {
      Map.insert(std::pair<BasicBlock *, BasicBlock *>(Orig, Replicated));
    }
  }
}

BasicBlock *RegionReplicator::replicateCFG(BasicBlock *ExpandedBlock,
                                           BasicBlock *MatchedBlock,
                                           Region *RegionToReplicate) {
  // remember the predessors of expanded block
  SmallVector<BasicBlock *, 32> PredsOfExpandedBlock;
  for (auto It = pred_begin(ExpandedBlock); It != pred_end(ExpandedBlock);
       ++It) {
    PredsOfExpandedBlock.push_back(*It);
  }
  // DenseMap<BasicBlock *, BasicBlock *> Mapping;

  // traverse the region to replicate and make new basic blocks
  SmallSet<BasicBlock *, 32> WorkList;
  SmallVector<BasicBlock *, 32> Visited;
  WorkList.insert(RegionToReplicate->getEntry());

  BasicBlock *ExpandedBlockExit = ExpandedBlock->getUniqueSuccessor();
  assert(ExpandedBlockExit != nullptr &&
         "Expanded block does not have a unique successor");

  while (!WorkList.empty()) {
    auto Curr = *WorkList.begin();
    WorkList.erase(Curr);
    BasicBlock *ReplicatedBB = nullptr;
    Visited.push_back(Curr);
    // if the visited block is the block we want to match eventually
    if (Curr == MatchedBlock) {
      ReplicatedBB = ExpandedBlock;
      // if there is a conditional branch at the end of matched block we need
      // add a conditional branch to exapnded block as well
      BranchInst *BI = dyn_cast<BranchInst>(Curr->getTerminator());
      assert(BI && "no branch instruction at end of replicated block!");
      if (BI->isConditional()) {
        ExpandedBlock->getTerminator()->eraseFromParent();
        BranchInst::Create(ExpandedBlock, ExpandedBlock,
                           ConstantInt::getTrue(Type::getInt1Ty(
                               MA.getParentFunction()->getContext())),
                           ExpandedBlock);
      }
    }
    // if not replicate the basic block
    else {
      ReplicatedBB =
          BasicBlock::Create(MA.getParentFunction()->getContext(),
                             "replicated.bb", MA.getParentFunction());
      // add a  branch
      if (dyn_cast<BranchInst>(Curr->getTerminator())->isUnconditional()) {
        BranchInst::Create(ExpandedBlock, ReplicatedBB);
      } else {
        // set branching condition to true, and concretize later
        BranchInst::Create(ExpandedBlock, ExpandedBlock,
                           ConstantInt::getTrue(Type::getInt1Ty(
                               MA.getParentFunction()->getContext())),
                           ReplicatedBB);
      }
    }

    // errs() << "replicating ";
    // errs() << " into ";
    // errs() << "\n";

    // add replaicted basic block to mapping
    Mapping.insert(std::pair<BasicBlock *, BasicBlock *>(Curr, ReplicatedBB));

    // add all successors to visited including exit
    for (auto It = succ_begin(Curr); It != succ_end(Curr); ++It) {
      BasicBlock *Succ = *It;
      if (std::find(Visited.begin(), Visited.end(), Succ) == Visited.end() &&
          (Succ == RegionToReplicate->getExit() ||
           RegionToReplicate->contains(Succ))) {
        WorkList.insert(Succ);
      }
    }
  }

  // set edges in the new region
  for (auto It : Mapping) {
    BasicBlock *Orig = It.first;
    BasicBlock *Replicated = It.second;

    // errs() << "Orig : ";
    // errs() << "\n";
    // errs() << "Replicated : ";
    // errs() << "\n";

    for (unsigned I = 0; I < Orig->getTerminator()->getNumSuccessors(); ++I) {
      BasicBlock *OrigSucc = Orig->getTerminator()->getSuccessor(I);
      auto It1 = Mapping.find(OrigSucc);
      // edges inside the region
      if (It1 != Mapping.end()) {
        Replicated->getTerminator()->setSuccessor(I, It1->second);
      }
      // edges to exit
      else {
        Replicated->getTerminator()->setSuccessor(I, ExpandedBlockExit);
      }
    }
  }

  // connect the new entry with rest of the control flow
  BasicBlock *OrigEntry = RegionToReplicate->getEntry();
  BasicBlock *ReplicatedEntry = Mapping[OrigEntry];

  // traverse all predesessors of orig entry and connect to new entry
  for (BasicBlock *Pred : PredsOfExpandedBlock) {
    Pred->getTerminator()->replaceSuccessorWith(ExpandedBlock, ReplicatedEntry);
  }

  return ReplicatedEntry;
}

static const Value *stripIntCast(const Value *V) {
  while (auto *CI = dyn_cast_or_null<CastInst>(V)) {
    if (CI->getOpcode() == Instruction::ZExt ||
        CI->getOpcode() == Instruction::SExt)
      V = CI->getOperand(0);
    else
      break;
  }
  return V;
}

static bool isWorkitemIdX(const Value *V) {
  const Value *Core = stripIntCast(V);
  auto *II = dyn_cast_or_null<IntrinsicInst>(Core);
  if (!II)
    return false;
  auto *Callee = II->getCalledFunction();
  return Callee && Callee->getName() == "llvm.amdgcn.workitem.id.x";
}

struct ThreadPrivateLDSAccess {
  const GlobalVariable *GV = nullptr;
  const ArrayType *OuterArr = nullptr;
  const ArrayType *InnerArr = nullptr;
  const Value *TidCore = nullptr;
  const Value *InnerIdx = nullptr; // nullptr for 1D array GV[tid]
};

// Parse both multi-index GEPs:
//   gep [N x [M x T]], ptr addrspace(3) @GV, i32 0, i32 %tid [, i32 %idx]
// and LLVM 22 opaque-pointer row/cell GEPs:
//   %row  = gep [M x T], ptr addrspace(3) @GV, i32 %tid [, i32 %idx]
//   %cell = gep T, ptr addrspace(3) %row, i32 %idx
static bool extractThreadPrivateLDSAccess(const Value *Ptr,
                                          ThreadPrivateLDSAccess &Out) {
  auto *GEP = dyn_cast_or_null<GEPOperator>(Ptr);
  if (!GEP)
    return false;

  const Value *BasePtr = GEP->getPointerOperand();
  const Value *InnerIdx = nullptr;
  const GEPOperator *RowGEP = GEP;

  if (auto *ParentGEP = dyn_cast<GEPOperator>(BasePtr)) {
    // Chained 1-index element GEP on top of row GEP.
    if (GEP->getNumIndices() != 1)
      return false;
    InnerIdx = GEP->getOperand(1);
    RowGEP = ParentGEP;
    BasePtr = RowGEP->getPointerOperand();
  }

  auto *GV = dyn_cast<GlobalVariable>(BasePtr);
  if (!GV || !GV->hasLocalLinkage() || GV->getAddressSpace() != 3)
    return false;
  auto *OuterArr = dyn_cast<ArrayType>(GV->getValueType());
  if (!OuterArr)
    return false;
  const ArrayType *InnerArr = dyn_cast<ArrayType>(OuterArr->getElementType());

  const Value *TidIdx = nullptr;
  Type *RowSrcTy = RowGEP->getSourceElementType();
  if (RowSrcTy == OuterArr) {
    // Form A: gep [N x ...], @GV, 0, %tid [, %idx]
    if (RowGEP->getNumIndices() < 2 || RowGEP->getNumIndices() > 3)
      return false;
    auto *Idx0 = dyn_cast<ConstantInt>(RowGEP->getOperand(1));
    if (!Idx0 || !Idx0->isZero())
      return false;
    TidIdx = RowGEP->getOperand(2);
    if (RowGEP->getNumIndices() == 3) {
      if (InnerIdx || !InnerArr)
        return false;
      InnerIdx = RowGEP->getOperand(3);
    }
  } else if (RowSrcTy == OuterArr->getElementType()) {
    // Form B (LLVM 22 opaque pointers): gep [M x T], @GV, %tid [, %idx]
    if (RowGEP->getNumIndices() < 1 || RowGEP->getNumIndices() > 2)
      return false;
    TidIdx = RowGEP->getOperand(1);
    if (RowGEP->getNumIndices() == 2) {
      if (InnerIdx || !InnerArr)
        return false;
      InnerIdx = RowGEP->getOperand(2);
    }
  } else {
    return false;
  }

  if (RowGEP != GEP) {
    // Chained GEP must index elements of InnerArr (reject byte-offset cross-row GEPs).
    if (!InnerArr || GEP->getSourceElementType() != InnerArr->getElementType())
      return false;
  } else if (InnerArr && !InnerIdx) {
    // Direct store/load to row pointer `%row` accesses element 0 of InnerArr.
    InnerIdx = ConstantInt::get(Type::getInt32Ty(GV->getContext()), 0);
  }

  if (!isWorkitemIdX(TidIdx))
    return false;

  Out.GV = GV;
  Out.OuterArr = OuterArr;
  Out.InnerArr = InnerArr;
  Out.TidCore = stripIntCast(TidIdx);
  Out.InnerIdx = InnerIdx;
  return true;
}

// Verify that every access in F to static LDS global array GV[N x ...]
// strictly indexes the outer dimension by the same workitem.id.x() value
// (proving disjoint per-thread LDS partitions with zero cross-thread aliasing),
// and that the store's inner index is provably in-bounds for all lanes.
static bool isProvablyThreadPrivateStaticLDSStore(const StoreInst *SI,
                                                  const DominatorTree *DT,
                                                  const Instruction *CtxI) {
  const Function *F = SI->getFunction();
  const Value *Addr = SI->getPointerOperand();
  ThreadPrivateLDSAccess Acc;
  if (!extractThreadPrivateLDSAccess(Addr, Acc))
    return false;
  const GlobalVariable *GV = Acc.GV;
  const ArrayType *OuterArr = Acc.OuterArr;
  const ArrayType *InnerArr = Acc.InnerArr;
  const Value *TidCore = Acc.TidCore;

  auto isDirectLoadOrStorePtrOnly = [](const Value *PtrV) -> bool {
    for (const User *PU : PtrV->users()) {
      if (isa<LoadInst>(PU))
        continue;
      if (auto *PSI = dyn_cast<StoreInst>(PU)) {
        if (PSI->getPointerOperand() == PtrV &&
            PSI->getValueOperand() != PtrV)
          continue;
      }
      return false;
    }
    return true;
  };

  // 1. Disjointness check: every use of GV must be a GEP inside F whose
  //    outer index is the exact same workitem.id.x() (no escape, no cross-lane
  //    sharing, and no byte-offset cross-row GEP).
  for (const User *U : GV->users()) {
    auto *UGEP = dyn_cast<GEPOperator>(U);
    auto *UI = dyn_cast_or_null<Instruction>(UGEP);
    if (!UGEP || !UI || UI->getFunction() != F)
      return false;

    Type *SrcTy = UGEP->getSourceElementType();
    bool IsRowOnly = false;
    if (SrcTy == OuterArr) {
      if (UGEP->getNumIndices() < 2 || UGEP->getNumIndices() > 3)
        return false;
      auto *UIdx0 = dyn_cast<ConstantInt>(UGEP->getOperand(1));
      if (!UIdx0 || !UIdx0->isZero())
        return false;
      if (stripIntCast(UGEP->getOperand(2)) != TidCore)
        return false;
      IsRowOnly = (UGEP->getNumIndices() == 2 && InnerArr != nullptr);
    } else if (SrcTy == OuterArr->getElementType()) {
      if (UGEP->getNumIndices() < 1 || UGEP->getNumIndices() > 2)
        return false;
      if (stripIntCast(UGEP->getOperand(1)) != TidCore)
        return false;
      IsRowOnly = (UGEP->getNumIndices() == 1 && InnerArr != nullptr);
    } else {
      return false;
    }

    for (const User *PU : UGEP->users()) {
      if (isa<LoadInst>(PU))
        continue;
      if (auto *PSI = dyn_cast<StoreInst>(PU)) {
        if (PSI->getPointerOperand() == UGEP &&
            PSI->getValueOperand() != UGEP)
          continue;
      }
      if (IsRowOnly) {
        if (auto *CellGEP = dyn_cast<GEPOperator>(PU)) {
          auto *CellI = dyn_cast<Instruction>(CellGEP);
          if (CellI && CellI->getFunction() == F &&
              CellGEP->getNumIndices() == 1 &&
              CellGEP->getSourceElementType() == InnerArr->getElementType() &&
              isDirectLoadOrStorePtrOnly(CellGEP))
            continue;
        }
      }
      return false;
    }
  }

  // 2. Bounds safety for inactive lanes on inner index.
  if (!InnerArr)
    return true;
  uint64_t InnerLen = InnerArr->getNumElements();
  const Value *InnerIdx = Acc.InnerIdx;
  if (!InnerIdx)
    return false;
  if (auto *CI = dyn_cast<ConstantInt>(InnerIdx))
    return CI->getZExtValue() < InnerLen;

  const Instruction *CheckCtx = CtxI ? CtxI : SI;

  // Fast path (common in LLVM 22 opaque-pointer IR): Addr itself is already
  // dereferenced by a Load/Store dominating CheckCtx (so all lanes reaching
  // DivBB already proved Addr in-bounds).
  if (DT) {
    for (const User *U : Addr->users()) {
      if (auto *LI = dyn_cast<LoadInst>(U)) {
        if (DT->dominates(LI, CheckCtx))
          return true;
      } else if (auto *STI = dyn_cast<StoreInst>(U)) {
        if (STI->getPointerOperand() == Addr && DT->dominates(STI, CheckCtx))
          return true;
      }
    }
  }

  // Dynamic inner index: prove it is already dereferenced on all paths
  // reaching CheckCtx (e.g., loop-header PHI whose every incoming index was
  // just loaded/stored in GV[tid][incoming] on that incoming edge).
  auto isIndexAccessedInBB = [&](const BasicBlock *BB, const Value *IdxVal) {
    for (const Instruction &Inst : *BB) {
      const Value *Ptr = nullptr;
      if (auto *LI = dyn_cast<LoadInst>(&Inst))
        Ptr = LI->getPointerOperand();
      else if (auto *STI = dyn_cast<StoreInst>(&Inst))
        Ptr = STI->getPointerOperand();
      if (!Ptr)
        continue;
      ThreadPrivateLDSAccess IAcc;
      if (!extractThreadPrivateLDSAccess(Ptr, IAcc))
        continue;
      if (IAcc.GV == GV && IAcc.TidCore == TidCore && IAcc.InnerIdx == IdxVal)
        return true;
    }
    return false;
  };

  if (auto *PN = dyn_cast<PHINode>(InnerIdx)) {
    if (DT && DT->dominates(PN, CheckCtx) && PN->getNumIncomingValues() > 0) {
      for (unsigned i = 0, e = PN->getNumIncomingValues(); i < e; ++i) {
        if (!isIndexAccessedInBB(PN->getIncomingBlock(i),
                                 PN->getIncomingValue(i)))
          return false;
      }
      return true;
    }
  }
  return false;
}

bool RegionReplicator::isSafeForPredicatedRMW(const StoreInst *SI,
                                              const DominatorTree *DT,
                                              const Instruction *CtxI) {
  if (!SI || SI->isVolatile() || SI->isAtomic())
    return false;
  unsigned AS = SI->getPointerAddressSpace();
  // Allow branchless load-select-store RMW ONLY for:
  //   (1) thread-private static scratch/alloca memory (AS == 5), or
  //   (2) provably thread-partitioned static LDS arrays (AS == 3) indexed
  //       exclusively by workitem.id.x() with provably in-bounds indices.
  // Never perform unguarded RMW on shared/global memory where inactive lanes
  // could race or index out-of-bounds.
  if (AS == 3)
    return isProvablyThreadPrivateStaticLDSStore(SI, DT, CtxI);
  if (AS != 5)
    return false;
  const Value *Addr = SI->getPointerOperand();
  const Value *Base = getUnderlyingObject(Addr);
  auto *AI = dyn_cast<AllocaInst>(Base);
  if (!AI || !AI->isStaticAlloca())
    return false;

  // Require constant offset so inactive lanes cannot index OOB via a divergent
  // or undef/poison dynamic index.
  if (Addr != Base) {
    auto *GEP = dyn_cast<GEPOperator>(Addr);
    if (!GEP || !GEP->hasAllConstantIndices())
      return false;
  }

  const DataLayout &DL = SI->getModule()->getDataLayout();
  const Instruction *CheckCtx = CtxI ? CtxI : SI;
  return isDereferenceableAndAlignedPointer(
      Addr, SI->getValueOperand()->getType(), SI->getAlign(), DL, CheckCtx,
      /*AC=*/nullptr, DT);
}

Value *RegionReplicator::findLiveValueForPredicatedRMW(
    const StoreInst *SI, const DominatorTree *DT, const Instruction *CtxI) {
  if (!SI || SI->getPointerAddressSpace() != 3 || !DT)
    return nullptr;
  ThreadPrivateLDSAccess Acc;
  if (!extractThreadPrivateLDSAccess(SI->getPointerOperand(), Acc))
    return nullptr;
  if (!isProvablyThreadPrivateStaticLDSStore(SI, DT, CtxI))
    return nullptr;

  const GlobalVariable *GV = Acc.GV;
  const Value *TidCore = Acc.TidCore;
  const Value *Addr = SI->getPointerOperand();
  Type *ValTy = SI->getValueOperand()->getType();
  const Instruction *CheckCtx = CtxI ? CtxI : SI;

  // Path 1 (direct dominating load/store in CheckCtx's BB or SI's BB with no
  // intervening store to GV): handles LLVM 22 NQU where DivBB loads `%37 = load
  // i32, ptr %36` directly before `br i1 %39` and SI stores to `%36` in its
  // immediate successor.
  {
    const BasicBlock *CtxBB = CheckCtx->getParent();
    const BasicBlock *SIBB = SI->getParent();
    if (SIBB == CtxBB || SIBB->getSinglePredecessor() == CtxBB) {
      bool Clobbered = false;
      Value *Found = nullptr;
      for (auto It = std::next(SI->getReverseIterator()), End = SIBB->rend();
           It != End; ++It) {
        if (auto *LI = dyn_cast<LoadInst>(&*It)) {
          if (LI->getPointerOperand() == Addr && LI->getType() == ValTy) {
            Found = const_cast<LoadInst *>(LI);
            break;
          }
        } else if (auto *STI = dyn_cast<StoreInst>(&*It)) {
          if (STI->getPointerOperand() == Addr &&
              STI->getValueOperand()->getType() == ValTy) {
            Found = const_cast<Value *>(STI->getValueOperand());
            break;
          }
          if (getUnderlyingObject(STI->getPointerOperand()) == GV) {
            Clobbered = true;
            break;
          }
        }
      }
      if (Found && DT->dominates(Found, CheckCtx))
        return Found;
      if (!Clobbered && SIBB != CtxBB) {
        for (auto It = CheckCtx->getReverseIterator(), End = CtxBB->rend();
             It != End; ++It) {
          if (auto *LI = dyn_cast<LoadInst>(&*It)) {
            if (LI->getPointerOperand() == Addr && LI->getType() == ValTy)
              return const_cast<LoadInst *>(LI);
          } else if (auto *STI = dyn_cast<StoreInst>(&*It)) {
            if (STI->getPointerOperand() == Addr &&
                STI->getValueOperand()->getType() == ValTy)
              return const_cast<Value *>(STI->getValueOperand());
            if (getUnderlyingObject(STI->getPointerOperand()) == GV)
              break;
          }
        }
      }
    }
  }

  // Path 2 (loop-header PHI live-value forwarding): handles IR where the value
  // of GV[tid][IdxPN] is carried across loop iterations in a matching PHI.
  auto *IdxPN = dyn_cast_or_null<PHINode>(Acc.InnerIdx);
  if (!IdxPN || !DT->dominates(IdxPN, CheckCtx))
    return nullptr;

  const BasicBlock *HdrBB = IdxPN->getParent();
  if (SI->getParent() != HdrBB) {
    if (SI->getParent()->getSinglePredecessor() != HdrBB)
      return nullptr;
    for (const Instruction &Inst : *HdrBB) {
      if (auto *STI = dyn_cast<StoreInst>(&Inst))
        if (getUnderlyingObject(STI->getPointerOperand()) == GV)
          return nullptr;
    }
  }
  for (const Instruction &Inst : *SI->getParent()) {
    if (&Inst == SI)
      break;
    if (auto *STI = dyn_cast<StoreInst>(&Inst))
      if (getUnderlyingObject(STI->getPointerOperand()) == GV)
        return nullptr;
  }

  auto getLastAccessValInBB = [&](const BasicBlock *BB,
                                  const Value *IdxVal) -> Value * {
    Value *LastVal = nullptr;
    for (const Instruction &Inst : *BB) {
      if (auto *STI = dyn_cast<StoreInst>(&Inst)) {
        ThreadPrivateLDSAccess IAcc;
        if (extractThreadPrivateLDSAccess(STI->getPointerOperand(), IAcc) &&
            IAcc.GV == GV && IAcc.TidCore == TidCore &&
            IAcc.InnerIdx == IdxVal) {
          LastVal = const_cast<Value *>(STI->getValueOperand());
        } else if (getUnderlyingObject(STI->getPointerOperand()) == GV) {
          LastVal = nullptr;
        }
      } else if (auto *LI = dyn_cast<LoadInst>(&Inst)) {
        ThreadPrivateLDSAccess IAcc;
        if (extractThreadPrivateLDSAccess(LI->getPointerOperand(), IAcc) &&
            IAcc.GV == GV && IAcc.TidCore == TidCore &&
            IAcc.InnerIdx == IdxVal) {
          LastVal = const_cast<LoadInst *>(LI);
        }
      }
    }
    return LastVal;
  };

  unsigned NumInc = IdxPN->getNumIncomingValues();
  SmallVector<Value *, 4> ExpectedVals(NumInc, nullptr);
  for (unsigned i = 0; i < NumInc; ++i) {
    ExpectedVals[i] = getLastAccessValInBB(IdxPN->getIncomingBlock(i),
                                           IdxPN->getIncomingValue(i));
    if (!ExpectedVals[i] || ExpectedVals[i]->getType() != ValTy)
      return nullptr;
  }

  for (const PHINode &CandPN : HdrBB->phis()) {
    if (CandPN.getType() != ValTy || CandPN.getNumIncomingValues() != NumInc)
      continue;
    bool Match = true;
    for (unsigned i = 0; i < NumInc; ++i) {
      if (CandPN.getIncomingValueForBlock(IdxPN->getIncomingBlock(i)) !=
          ExpectedVals[i]) {
        Match = false;
        break;
      }
    }
    if (Match)
      return const_cast<PHINode *>(&CandPN);
  }
  return nullptr;
}

SmallPtrSet<BasicBlock *, 16>
RegionReplicator::computeExpandedReachableBlocks(Region *RToReplicate,
                                                 BasicBlock *MatchedBlock) {
  SmallPtrSet<BasicBlock *, 16> Reachable;
  if (!RToReplicate || !MatchedBlock)
    return Reachable;
  BasicBlock *Entry = RToReplicate->getEntry();
  BasicBlock *Exit = RToReplicate->getExit();

  // Backward BFS from MatchedBlock to Entry (ancestors inside RToReplicate)
  SmallVector<BasicBlock *, 16> Work;
  SmallPtrSet<BasicBlock *, 16> VisitedBack;
  Work.push_back(MatchedBlock);
  VisitedBack.insert(MatchedBlock);
  while (!Work.empty()) {
    BasicBlock *Curr = Work.pop_back_val();
    if (Curr == Entry)
      continue;
    for (BasicBlock *Pred : predecessors(Curr)) {
      if (RToReplicate->contains(Pred) && VisitedBack.insert(Pred).second) {
        Reachable.insert(Pred);
        Work.push_back(Pred);
      }
    }
  }

  // Forward BFS from MatchedBlock to Exit (descendants inside RToReplicate)
  SmallPtrSet<BasicBlock *, 16> VisitedFwd;
  Work.push_back(MatchedBlock);
  VisitedFwd.insert(MatchedBlock);
  while (!Work.empty()) {
    BasicBlock *Curr = Work.pop_back_val();
    for (BasicBlock *Succ : successors(Curr)) {
      if (Succ != Exit && RToReplicate->contains(Succ) &&
          VisitedFwd.insert(Succ).second) {
        Reachable.insert(Succ);
        Work.push_back(Succ);
      }
    }
  }

  Reachable.erase(MatchedBlock);
  return Reachable;
}

void RegionReplicator::fullPredicateStores(
    Region *RToReplicate, BasicBlock *MatchedBlock) {
  SmallPtrSet<BasicBlock *, 16> ActiveForExpanded =
      computeExpandedReachableBlocks(RToReplicate, MatchedBlock);

  for(BasicBlock* BB : RToReplicate->blocks()) {
    if (BB == MatchedBlock) { continue;}
    // Skip sibling blocks unreachable by ExpandedBlock threads!
    if (!ActiveForExpanded.count(BB))
      continue;
    SmallVector<StoreInst*, 32> Stores;
    for(Instruction & I : make_range(BB->begin(), BB->end())) {
      if (isa<StoreInst>(&I)) {
        Stores.push_back(cast<StoreInst>(&I));
      }
    }

    IRBuilder<> Builder(BB);
    // process the stores
    for(StoreInst* SI : Stores) {
      // Never emit unsound rr.redun.load on global/LDS/unverified stores;
      // leave them for RegionMelder's safe conditional guard branch.
      if (!isSafeForPredicatedRMW(SI, MA.getDT(),
                                  MA.getDivergentBlock()->getTerminator()))
        continue;

      Value *NewData = SI->getValueOperand();
      Value *Addr = SI->getPointerOperand();
      Builder.SetInsertPoint(SI);
      Value *OldData = findLiveValueForPredicatedRMW(
          SI, MA.getDT(), MA.getDivergentBlock()->getTerminator());
      if (!OldData) {
        LoadInst *RedunLoad =
            Builder.CreateLoad(NewData->getType(), Addr, "rr.redun.load");
        RedunLoad->setAlignment(SI->getAlign());
        PredicatedRMWInsts.insert(RedunLoad);
        OldData = RedunLoad;
      }
      // add a select to pick the right value to store
      Value *SelectI = IsExpandingLeft
                           ? DDGB2BMelder::createCleanSelect(
                                 MA.getDivergentCondition(), OldData, NewData,
                                 Builder, "rr.store.sel")
                           : DDGB2BMelder::createCleanSelect(
                                 MA.getDivergentCondition(), NewData, OldData,
                                 Builder, "rr.store.sel");
      // give right value to store
      SI->setOperand(0, SelectI);
      SI->setOperand(1, Addr);
      if (auto *SelInst = dyn_cast<Instruction>(SelectI))
        PredicatedRMWInsts.insert(SelInst);
      PredicatedRMWInsts.insert(SI);

    }

  }
}

void RegionReplicator::addPhiNodes(BasicBlock *ExpandedBlock,
                                   Region *ReplicatedRegion) {
  // compute DF
  DominanceFrontier DF;
  DF.analyze(*MA.getDT());

  // get uses outside the expanded block
  SmallSet<Instruction *, 32> InstrsWithOutsideUses;

  for (auto &I : *ExpandedBlock) {
    for (Use &Use : I.uses()) {
      Instruction *User = cast<Instruction>(Use.getUser());
      if (User->getParent() != ExpandedBlock) {
        InstrsWithOutsideUses.insert(&I);
        break;
      }
    }
  }

  // Iterated dominance frontier PHI placement, bounded per original definition
  // and stopped at ReplicatedRegion->getExit() so cycles/exits can never loop.
  BasicBlock *RegionExit = ReplicatedRegion->getExit();
  for (Instruction *OrigI : InstrsWithOutsideUses) {
    SmallPtrSet<BasicBlock *, 16> PlacedBBs;
    SmallVector<Instruction *, 16> WorkList;
    WorkList.push_back(OrigI);

    while (!WorkList.empty()) {
      Instruction *I = WorkList.pop_back_val();
      if (I->getParent() == RegionExit)
        continue;

      // add phi nodes in DF for this instruction
      auto It = DF.find(I->getParent());
      if (It == DF.end())
        continue;

      for (auto *BB : It->second) {
        // add a phi node only if DF is within the replicated region (or its exit)
        if (!(ReplicatedRegion->contains(BB) || RegionExit == BB))
          continue;
        if (!PlacedBBs.insert(BB).second)
          continue;

        PHINode *NewPHI =
            PHINode::Create(I->getType(), 0, "rr.phi", BB->begin());
        for (auto PredIt = pred_begin(BB); PredIt != pred_end(BB); ++PredIt) {
          BasicBlock *Pred = *PredIt;
          if (MA.getDT()->dominates(I->getParent(), Pred)) {
            NewPHI->addIncoming(I, Pred);
          } else {
            NewPHI->addIncoming(llvm::UndefValue::get(I->getType()), Pred);
          }
        }
        // replace users
        SmallVector<Instruction *, 32> UsersToModify;
        for (Use &Use : I->uses()) {
          Instruction *User = cast<Instruction>(Use.getUser());
          if (User->getParent() != NewPHI->getParent() &&
              User->getParent() != ExpandedBlock) {
            UsersToModify.push_back(User);
          }
        }
        for (Instruction *User : UsersToModify) {
          User->replaceUsesOfWith(I, NewPHI);
        }
        // Propagate further only while still inside the replicated region
        if (BB != RegionExit)
          WorkList.push_back(NewPHI);
      }
    }
  }

  // finally change the phi nodes in the successors of exit
  BasicBlock *Exit = ReplicatedRegion->getExit();
  for (auto SuccIt = succ_begin(Exit); SuccIt != succ_end(Exit); ++SuccIt) {
    BasicBlock *Succ = *SuccIt;
    for (auto &PN : Succ->phis()) {
      PN.replaceIncomingBlockWith(ExpandedBlock, Exit);
    }
  }
}

void RegionReplicator::concretizeBranchConditions(BasicBlock *ExpandedBlock,
                                                  Region *ReplicatedRegion) {
  // go from expanded block to entry and set branch conditions so that
  // expanded block is always executed
  BasicBlock *Entry = ReplicatedRegion->getEntry();
  SmallVector<BasicBlock *, 32> WorkList;
  SmallPtrSet<BasicBlock *, 32> Visited;

  WorkList.push_back(ExpandedBlock);
  Visited.insert(ExpandedBlock);
  Value *TrueV = ConstantInt::getTrue(
      Type::getInt1Ty(MA.getParentFunction()->getContext()));
  Value *FalseV = ConstantInt::getFalse(
      Type::getInt1Ty(MA.getParentFunction()->getContext()));
  while (!WorkList.empty()) {
    BasicBlock *Curr = WorkList.pop_back_val();

    if (Curr == Entry)
      continue;

    for (auto PredIt = pred_begin(Curr); PredIt != pred_end(Curr); ++PredIt) {
      BasicBlock *Pred = *PredIt;
      if (!ReplicatedRegion->contains(Pred))
        continue;
      assert(isa<BranchInst>(Pred->getTerminator()) &&
             "basic block without a branch instruction inside the replicated "
             "region!");
      BranchInst *BI = cast<BranchInst>(Pred->getTerminator());
      if (BI->isConditional()) {
        Value *Cond = (BI->getSuccessor(0) == Curr) ? TrueV : FalseV;
        BI->setCondition(Cond);
      }
      if (Visited.insert(Pred).second)
        WorkList.push_back(Pred);
    }
  }
}
