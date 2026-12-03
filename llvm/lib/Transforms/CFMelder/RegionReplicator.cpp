#include "RegionReplicator.h"
#include "DDGB2BMelder.h"
#include "llvm/ADT/iterator_range.h"
#include "llvm/Analysis/Loads.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"

using namespace llvm;

Region *RegionReplicator::replicate(BasicBlock *ExpandedBlock,
                                    BasicBlock *MatchedBlock,
                                    Region *RegionToReplicate,
                                    DARMProfileInfo *Profile) {
  SmallPtrSet<BasicBlock *, 16> ExpandedReachable;
  if (Profile && Profile->hasProfile())
    ExpandedReachable =
        computeExpandedReachableBlocks(RegionToReplicate, MatchedBlock);

  // replicate the CFG of region and place the ExpandedBlock in right place
  BasicBlock *ReplicatedEntry =
      replicateCFG(ExpandedBlock, MatchedBlock, RegionToReplicate);

  if (Profile && Profile->hasProfile()) {
    for (const auto &KV : Mapping) {
      BasicBlock *Orig = KV.first;
      BasicBlock *Rep = KV.second;
      if (Rep == ExpandedBlock)
        continue;
      if (ExpandedReachable.count(Orig))
        Profile->copyBBProfile(Rep, ExpandedBlock);
      else
        Profile->setBBCount(Rep, 0.0);
    }
  }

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
    // Curr->printAsOperand(errs(), false);
    // errs() << " into ";
    // ReplicatedBB->printAsOperand(errs(), false);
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
    // Orig->printAsOperand(errs(), false);
    // errs() << "\n";
    // errs() << "Replicated : ";
    // Replicated->printAsOperand(errs(), false);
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

bool RegionReplicator::isSafeForPredicatedRMW(const StoreInst *SI,
                                              const DominatorTree *DT,
                                              const Instruction *CtxI) {
  if (!SI || SI->isVolatile() || SI->isAtomic())
    return false;
  unsigned AS = SI->getPointerAddressSpace();
  // Strictly restrict branchless load-select-store RMW to thread-private
  // scratch/alloca memory (AS == 5). Never perform unguarded RMW on shared
  // LDS (AS == 3) or global memory (AS == 1/0), where inactive lanes writing
  // back stale values can cause cross-thread/intra-wavefront lost updates.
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
      Addr, SI->getValueOperand()->getType(), SI->getAlign(), DL, CheckCtx, DT);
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
  SmallPtrSet<BasicBlock *, 16> ActiveForExpanded;
  if (B2BMeldingMode == CFMelderB2BMode::DDG)
    ActiveForExpanded =
        computeExpandedReachableBlocks(RToReplicate, MatchedBlock);

  for(BasicBlock* BB : RToReplicate->blocks()) {
    if (BB == MatchedBlock) { continue;}
    // In DDG mode, skip sibling blocks unreachable by ExpandedBlock threads!
    if (B2BMeldingMode == CFMelderB2BMode::DDG && !ActiveForExpanded.count(BB))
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
      // In DDG mode, never emit unsound rr.redun.load on global/LDS/unverified
      // stores; leave them for RegionMelder's safe conditional guard branch.
      if (B2BMeldingMode == CFMelderB2BMode::DDG &&
          !isSafeForPredicatedRMW(SI, MA.getDT(),
                                  MA.getDivergentBlock()->getTerminator()))
        continue;

      Value* NewData = SI->getValueOperand();
      Value* Addr = SI->getPointerOperand();
      // add a load instruction preserving the store's exact alignment
      Builder.SetInsertPoint(SI);
      LoadInst* OldData = Builder.CreateLoad(Addr, "rr.redun.load");
      OldData->setAlignment(SI->getAlign());
      // add a select to pick the right value to store
      Value* SelectI = nullptr;
      if (B2BMeldingMode == CFMelderB2BMode::DDG) {
        SelectI = IsExpandingLeft
                      ? DDGB2BMelder::createCleanSelect(
                            MA.getDivergentCondition(), OldData, NewData,
                            Builder, "rr.store.sel")
                      : DDGB2BMelder::createCleanSelect(
                            MA.getDivergentCondition(), NewData, OldData,
                            Builder, "rr.store.sel");
      } else if (IsExpandingLeft) {
        SelectI = SelectInst::Create(MA.getDivergentCondition(), OldData, NewData, "rr.store.sel", SI);
      } else {
        SelectI = SelectInst::Create(MA.getDivergentCondition(), NewData, OldData, "rr.store.sel", SI);
      }
      // give right value to store
      SI->setOperand(0, SelectI);
      SI->setOperand(1, Addr);
      PredicatedRMWInsts.insert(OldData);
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
            PHINode::Create(I->getType(), 0, "rr.phi", &*BB->begin());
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
