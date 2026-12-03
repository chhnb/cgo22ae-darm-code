#include "RegionMelder.h"
#include "CFMelderUtils.h"
#include "DARMCostModel.h"
#include "RegionReplicator.h"
#include "llvm/ADT/CachedHashString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Triple.h"
#include "llvm/ADT/iterator_range.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"
#include "llvm/Transforms/Utils/Local.h"
#include <chrono>

using namespace llvm;
#define ENABLE_TIMING 1

#define DEBUG_TYPE "cfmelder"

static cl::opt<bool> DisableMelding(
    "disable-melding", cl::init(false), cl::Hidden,
    cl::desc("Disables melding step, runs region simplification if required"));

static cl::opt<bool> EnableFullPredication(
    "enable-full-predication", cl::init(false), cl::Hidden,
    cl::desc("Enable full predication for merged blocks"));

static cl::opt<bool>
    DumpSeqAlignStats("dump-seq-align-stats", cl::init(false), cl::Hidden,
                      cl::desc("Dump information on sequence alignment"));

static cl::opt<bool> CoalesceRegionSplitsInDDG(
    "darm-coalesce-region-splits", cl::init(true), cl::Hidden,
    cl::desc("Coalesce same-side and adjacent 2-way predication splits in "
             "RegionMelder when running in DDG mode"));

static cl::opt<bool> EnableRegionNetGainGate(
    "darm-enable-region-netgain", cl::init(true), cl::Hidden,
    cl::desc("Gate R2R and B2R merges with GPU Plan-then-Commit RegionNetGain "
             "in DDG mode"));

static cl::opt<bool> AuditAlignmentEnum(
    "darm-audit-alignment", cl::init(false), cl::Hidden,
    cl::desc("Log exact B2R Match-block and R2R flip-orientation enumeration "
             "candidate counts, prune rates, and k>6 fallbacks"));

STATISTIC(NumMeldings, "Number of profitable meldings performed");
STATISTIC(BBToBBMeldings, "Number of profitable basic block to basic block meldings");
STATISTIC(BBToRegionMeldings, "Number of profitable basic block to region meldings");
STATISTIC(RegionToRegionMeldings, "Number of profitable region to region meldings");
STATISTIC(InstrAlignTime, "Time spent in instruction alignment in microseconds");

AlignedSeq<Value *> RegionMelder::getAlignmentOfBlocks(BasicBlock *LeftBb,
                                                       BasicBlock *RightBb) {
  if (B2BMeldingMode == CFMelderB2BMode::DDG) {
    DDGB2BMelder Melder(TTI, GPUDA, AA, MA.getDT(), LI);
    Melder.setProfile(Profile);
    if (SandboxDryRun)
      Melder.setSilentDryRun(true, HashFnNameOverride);
    B2BPlan Plan = Melder.planBlockPair(LeftBb, RightBb, MA.getDivergentBlock(),
                                        MA.getDivergentCondition());
    for (const auto &Seg : Plan.Segments) {
      if (!Seg.IsBranch) {
        for (const auto &St : Seg.SharedSteps) {
          if (St.StepKind == B2BStep::MERGE && St.SwapRightOperands)
            SwapRightOperandsMap[St.LeftI] = true;
        }
      }
    }
    return Melder.toAlignedSeq(Plan);
  }

  // do sequence aligment
  SmallVector<Value *, 32> LSeq;
  SmallVector<Value *, 32> RSeq;
  linearizeBb(LeftBb, LSeq);
  linearizeBb(RightBb, RSeq);
  // AlignedSequence<Value *> AlignedSeq;

  // NeedlemanWunschSA<SmallVectorImpl<Value *>> SA(ScoringSystem(-1, 2),
  //                                                InstructionMatch::match);
  // return SA.getAlignment(LSeq, RSeq);
  InstrMeldingProfitabilityModel ScoringFunc;
  auto SMSA =
      SmithWaterman<Value *, SmallVectorImpl<Value *>, nullptr>(ScoringFunc);

  auto Result = SMSA.compute(LSeq, RSeq);

  return Result;
}

void RegionMelder::computeRegionSeqAlignment(
    DenseMap<BasicBlock *, BasicBlock *> BbMap) {
  // Traverse matched blocks in deterministic Reverse Post-Order starting from
  // EntryBlockL (avoiding raw DenseMap pointer-hash iteration order).
  SmallVector<BasicBlock *, 16> PostOrderL;
  SmallPtrSet<BasicBlock *, 16> Visited;
  std::function<void(BasicBlock *)> dfs = [&](BasicBlock *BB) {
    if (!BB || !BbMap.count(BB) || !Visited.insert(BB).second)
      return;
    for (BasicBlock *Succ : successors(BB)) {
      if (BbMap.count(Succ))
        dfs(Succ);
    }
    PostOrderL.push_back(BB);
  };
  if (EntryBlockL && BbMap.count(EntryBlockL))
    dfs(EntryBlockL);
  if (Visited.size() < BbMap.size()) {
    for (BasicBlock &BB : *MA.getParentFunction()) {
      if (BbMap.count(&BB) && !Visited.count(&BB))
        dfs(&BB);
    }
  }
  for (auto It = PostOrderL.rbegin(); It != PostOrderL.rend(); ++It) {
    BasicBlock *LBB = *It;
    BasicBlock *RBB = BbMap[LBB];
    RegionInstrAlignement.concat(getAlignmentOfBlocks(LBB, RBB));
  }
  if (DumpSeqAlignStats) {
    InstrMeldingProfitabilityModel ScoringFunc;
    int SavedCycles = 0;
    for (auto Entry : RegionInstrAlignement) {
      Value *Left = Entry.getLeft();
      Value *Right = Entry.getRight();
      if (Left && Right) {
        if (isa<BasicBlock>(Left))
          continue;
        SavedCycles += ScoringFunc(Left, Right);
      } else {
        SavedCycles -= ScoringFunc.gap(0);
      }
    }
    INFO << "Number of cycles saved by alignment : " << SavedCycles << "\n";
  }
}

bool requireUnpredication(BasicBlock* Current, BasicBlock* Corresponding) {
  // if current contains store instructions we have to unpredicate
  // for (auto& I : *Current) {
  //   if(isa<StoreInst>(&I))
  //     return true;
  // }
  return Corresponding->size() > 1;
}

void RegionMelder::cloneInstructions() {
  INFO << "Cloning instructions\n";
  // generate the control flow for merged region
  IRBuilder<> Builder(&MA.getParentFunction()->getEntryBlock());
  for (auto &Entry : RegionInstrAlignement) {

    Value *LEntry = Entry.get(0);
    Value *REntry = Entry.get(1);
    if (Entry.match()) {
      if (isa<BasicBlock>(LEntry)) {
        assert(isa<BasicBlock>(REntry) &&
               "Both matching entries must be basic blocks");
        BasicBlock *NewBb =
            BasicBlock::Create(MA.getParentFunction()->getContext(),
                               "merged.bb", MA.getParentFunction());
        // update value map
        MergedValuesToLeftValues[NewBb] = LEntry;
        MergedValuesToRightValues[NewBb] = REntry;

        BasicBlock *LeftBb = dyn_cast<BasicBlock>(LEntry);
        BasicBlock *RightBb = dyn_cast<BasicBlock>(REntry);
        // update label map
        LeftBbToMergedBb[LeftBb] = NewBb;
        RightBbToMergedBb[RightBb] = NewBb;
        if (Profile && Profile->hasProfile()) {
          DARMPairCounts PC = Profile->getPairCounts(
              MA.getDivergentBlock(), LeftBb, RightBb,
              /*IsB2B=*/(LeftBb == EntryBlockL && RightBb == EntryBlockR));
          Profile->recordMergedBlock(NewBb, LeftBb, RightBb, PC.NMerged);
        }

        for (auto &I : *dyn_cast<BasicBlock>(LEntry)) {
          if (isa<PHINode>(&I)) {
            Instruction *NewI = cloneInstruction(&I, Builder);
            MergedValuesToLeftValues[NewI] = &I;
            OrigToMergedValues[&I] = NewI;
            MergedInstructions.push_back(NewI);
          }
        }

        for (auto &I : *dyn_cast<BasicBlock>(REntry)) {
          if (isa<PHINode>(&I)) {
            Instruction *NewI = cloneInstruction(&I, Builder);
            MergedValuesToRightValues[NewI] = &I;
            OrigToMergedValues[&I] = NewI;
            MergedInstructions.push_back(NewI);
          }
        }
        // add to merged blocks
        MergedBBs.push_back(NewBb);

      } else {
        assert(isa<Instruction>(LEntry) && isa<Instruction>(REntry) &&
               "Both entries must be instructions");
        // skip phi nodes
        if (!isa<PHINode>(LEntry)) {
          Instruction *LeftI = dyn_cast<Instruction>(LEntry);
          Instruction *RightI = dyn_cast<Instruction>(REntry);

          Instruction *NewI = cloneInstruction(LeftI, Builder);
          if (B2BMeldingMode == CFMelderB2BMode::DDG)
            DDGB2BMelder::finalizeMergedInst(NewI, LeftI, RightI);

          // update the maps
          MergedValuesToLeftValues[NewI] = LeftI;
          MergedValuesToRightValues[NewI] = RightI;
          OrigToMergedValues[LeftI] = NewI;
          OrigToMergedValues[RightI] = NewI;

          MergedInstructions.push_back(NewI);
        }
      }
    } else {
      DDGB2BMelder DDGHelper(TTI, GPUDA, AA);
      if (LEntry != nullptr && !isa<PHINode>(LEntry)) {
        Instruction *LeftI = dyn_cast<Instruction>(LEntry);
        Instruction *NewI = cloneInstruction(LeftI, Builder);
        // update map
        MergedValuesToLeftValues[NewI] = LeftI;
        OrigToMergedValues[LeftI] = NewI;
        MergedInstructions.push_back(NewI);

        // update splitRanges
        // unpredication is not done if one the blocks is just a branch, occurs
        // in region replication
        auto ClonedRightParentIt =
            MergedValuesToRightValues.find(NewI->getParent());
        assert(ClonedRightParentIt != MergedValuesToRightValues.end() &&
               "Cloned left BB not found for right value!");
        // if (cast<BasicBlock>(ClonedRightParentIt->second)->size() > 1)
        if (requireUnpredication(
                LeftI->getParent(),
                cast<BasicBlock>(ClonedRightParentIt->second))) {
          if (B2BMeldingMode == CFMelderB2BMode::DDG &&
              DDGHelper.shouldSpeculateUnmatched(LeftI)) {
            DDGB2BMelder::sanitizeSpeculatedInst(NewI);
          } else {
            updateSplitRangeMap(true, NewI);
          }
        } else if (B2BMeldingMode == CFMelderB2BMode::DDG &&
                   ActiveReplicatedOrigBBs.count(LeftI->getParent()) &&
                   !PredicatedRMWInsts.count(LeftI)) {
          // Guard any unsafe-to-speculate op (side effects, trapping div/rem,
          // loads, convergent calls) on a path reachable by ExpandedBlock
          // threads, and sanitize safe pure ops without forcing extra splits.
          if (DDGB2BMelder::isSafeToSpeculateUnconditionally(LeftI))
            DDGB2BMelder::sanitizeSpeculatedInst(NewI);
          else
            updateSplitRangeMap(true, NewI);
        }
      }

      if (REntry != nullptr && !isa<PHINode>(REntry)) {
        Instruction *RightI = dyn_cast<Instruction>(REntry);
        Instruction *NewI = cloneInstruction(RightI, Builder);
        // update map
        MergedValuesToRightValues[NewI] = RightI;
        OrigToMergedValues[RightI] = NewI;
        MergedInstructions.push_back(NewI);

        // update splitRanges
        // unpredication is not done if one the blocks is just a branch, occurs
        // in region replication
        auto ClonedLeftParentIt =
            MergedValuesToLeftValues.find(NewI->getParent());
        assert(ClonedLeftParentIt != MergedValuesToLeftValues.end() &&
               "Cloned left BB not found for right value!");
        // if (cast<BasicBlock>(ClonedLeftParentIt->second)->size() > 1)
        if (requireUnpredication(
                RightI->getParent(),
                cast<BasicBlock>(ClonedLeftParentIt->second))) {
          if (B2BMeldingMode == CFMelderB2BMode::DDG &&
              DDGHelper.shouldSpeculateUnmatched(RightI)) {
            DDGB2BMelder::sanitizeSpeculatedInst(NewI);
          } else {
            updateSplitRangeMap(false, NewI);
          }
        } else if (B2BMeldingMode == CFMelderB2BMode::DDG &&
                   ActiveReplicatedOrigBBs.count(RightI->getParent()) &&
                   !PredicatedRMWInsts.count(RightI)) {
          if (DDGB2BMelder::isSafeToSpeculateUnconditionally(RightI))
            DDGB2BMelder::sanitizeSpeculatedInst(NewI);
          else
            updateSplitRangeMap(false, NewI);
        }
      }
    }
  }
}

void RegionMelder::fixPhiNode(PHINode *Orig) {
  // orig->print(errs()); errs() << "\n";
  // get the merged phi node
  assert(OrigToMergedValues.find(Orig) != OrigToMergedValues.end() &&
         "phi node is not found in merged control flow!");

  PHINode *MergedPhi = dyn_cast<PHINode>(OrigToMergedValues[Orig]);

  for (unsigned I = 0; I < Orig->getNumIncomingValues(); I++) {
    BasicBlock *OrigIncomingBb = Orig->getIncomingBlock(I);
    Value *OrigIncomingV = Orig->getIncomingValue(I);
    // set the matching incoming block and value in merged PHI node
    BasicBlock *MergedIncomingBb = OrigIncomingBb;
    Value *MergedIncomingV = OrigIncomingV;
    if (LeftBbToMergedBb.find(OrigIncomingBb) != LeftBbToMergedBb.end())
      MergedIncomingBb = LeftBbToMergedBb[OrigIncomingBb];
    else if (RightBbToMergedBb.find(OrigIncomingBb) != RightBbToMergedBb.end())
      MergedIncomingBb = RightBbToMergedBb[OrigIncomingBb];

    assert(MergedIncomingBb != nullptr &&
           "matching incoming block not found for phi node!");

    MergedPhi->setIncomingBlock(I, MergedIncomingBb);

    // check if origIncoming value is merged
    if (OrigToMergedValues.find(OrigIncomingV) != OrigToMergedValues.end())
      MergedIncomingV = OrigToMergedValues[OrigIncomingV];

    // set the incoming value
    MergedPhi->setIncomingValue(I, MergedIncomingV);
  }
}

void RegionMelder::fixOperends() {
  INFO << "Fixing operends\n";
  // set the correct operends in merged instructions
  for (auto &Entry : RegionInstrAlignement) {
    Value *L = Entry.get(0);
    Value *R = Entry.get(1);

    Instruction *MergedI;
    if (Entry.match()) {
      // L->print(errs()); errs() << "\n";
      // R->print(errs()); errs() << "\n";
      // ignore basic blocks, branch instructions and phi nodes
      if (isa<BasicBlock>(L))
        continue;

      // handle phi nodes seperately
      if (isa<PHINode>(L)) {
        fixPhiNode(dyn_cast<PHINode>(L));
        fixPhiNode(dyn_cast<PHINode>(R));
        continue;
      }

      Instruction *LeftI = dyn_cast<Instruction>(L);
      Instruction *RightI = dyn_cast<Instruction>(R);
      assert(OrigToMergedValues[L] == OrigToMergedValues[R] &&
             "matching instructions must have common merged instruction");
      // set the operends of merged instruction
      MergedI = dyn_cast<Instruction>(OrigToMergedValues[L]);

      if (LeftI->isTerminator() || RightI->isTerminator()) {
        if (!ExitBlockL || LeftI->getParent() == ExitBlockL) {
          splitExitTerminators(LeftI, RightI, MergedI);
        } else if (isa<BranchInst>(L) && isa<BranchInst>(R)) {
          setOperendsForBr(cast<BranchInst>(L), cast<BranchInst>(R),
                           cast<BranchInst>(MergedI));
        } else if (isa<SwitchInst>(L) && isa<SwitchInst>(R)) {
          auto *LeftSw = cast<SwitchInst>(L);
          auto *RightSw = cast<SwitchInst>(R);
          auto *MergedSw = cast<SwitchInst>(MergedI);
          Value *LeftCond = LeftSw->getCondition();
          Value *RightCond = RightSw->getCondition();
          if (OrigToMergedValues.count(LeftCond))
            LeftCond = OrigToMergedValues[LeftCond];
          if (OrigToMergedValues.count(RightCond))
            RightCond = OrigToMergedValues[RightCond];
          Value *MergedCond = LeftCond;
          if (LeftCond != RightCond) {
            IRBuilder<> Builder(MergedSw);
            if (B2BMeldingMode == CFMelderB2BMode::DDG)
              MergedCond = DDGB2BMelder::createCleanSelect(
                  MA.getDivergentCondition(), LeftCond, RightCond, Builder,
                  "r2r.sw.sel");
            else
              MergedCond = Builder.CreateSelect(MA.getDivergentCondition(),
                                                LeftCond, RightCond);
          }
          MergedSw->setCondition(MergedCond);
        } else {
          llvm_unreachable("Unsupported internal region terminator pair");
        }
      } else
        setOperends(LeftI, RightI, MergedI);

    } else {
      // ignore branch instructions
      // TODO : returns
      if (L != nullptr) {
        assert(!isa<BranchInst>(L) && "unmatched branch found!");
        if (isa<PHINode>(L)) {
          fixPhiNode(dyn_cast<PHINode>(L));
        } else if (isa<StoreInst>(L) && EnableFullPredication) {
          StoreInst *MergedSi = dyn_cast<StoreInst>(OrigToMergedValues[L]);
          setOprendsForNonMatchingStore(MergedSi, true);
        } else {
          assert(!isa<BasicBlock>(L) &&
                 "non matching value can not be a basicblock");
          Instruction *LeftI = dyn_cast<Instruction>(L);
          MergedI = dyn_cast<Instruction>(OrigToMergedValues[L]);

          setOperends(LeftI, nullptr, MergedI);
        }
      }

      if (R != nullptr) {
        assert(!isa<BranchInst>(R) && "unmatched branch found!");
        if (isa<PHINode>(R)) {
          fixPhiNode(dyn_cast<PHINode>(R));
        } else if (isa<StoreInst>(R) && EnableFullPredication) {
          StoreInst *MergedSi = dyn_cast<StoreInst>(OrigToMergedValues[R]);
          setOprendsForNonMatchingStore(MergedSi, false);
        } else {
          assert(!isa<BasicBlock>(R) &&
                 "non matching value can not be a basicblock");
          Instruction *RightI = dyn_cast<Instruction>(R);
          MergedI = dyn_cast<Instruction>(OrigToMergedValues[R]);

          setOperends(nullptr, RightI, MergedI);
        }
      }
    }
  }
}

void RegionMelder::setOperendsForBr(BranchInst *LeftBr, BranchInst *RightBr,
                                    BranchInst *MergedBr) {

  // for branches inside the merged regions : pick the correct condition using a
  // select branch labels are set in RAUW phase
  if (ExitBlockL && LeftBr->getParent() != ExitBlockL) {
    assert(LeftBr->getNumSuccessors() == RightBr->getNumSuccessors() &&
           "branches inside the merged region must have same number of "
           "successors!");
    if (LeftBr->isConditional()) {
      Value *LeftCond = LeftBr->getCondition();
      Value *RightCond = RightBr->getCondition();
      Value *MergedCond = nullptr;
      if (OrigToMergedValues.find(LeftCond) != OrigToMergedValues.end())
        LeftCond = OrigToMergedValues[LeftCond];
      if (OrigToMergedValues.find(RightCond) != OrigToMergedValues.end())
        RightCond = OrigToMergedValues[RightCond];

      // P2: If RegionComparator matched this branch with flipped True/False
      // successors, invert RightCond before selecting so Right takes the
      // aligned successor edges.
      if (B2BMeldingMode == CFMelderB2BMode::DDG &&
          FlippedLeftBranches.count(LeftBr->getParent())) {
        Value *OrigRightCond = RightCond;
        if (DDGB2BMelder::stripNotCondition(RightCond)) {
          if (auto *OrigI = dyn_cast_or_null<Instruction>(OrigRightCond))
            DeadUnwrappedConds.push_back(OrigI);
        } else {
          IRBuilder<> FlipB(MergedBr);
          RightCond = FlipB.CreateNot(RightCond, "r2r.flip.cond");
        }
      }

      MergedCond = LeftCond;
      // create a select if left and right conditions are not same
      if (LeftCond != RightCond) {
        IRBuilder<> Builder(MergedBr);
        if (B2BMeldingMode == CFMelderB2BMode::DDG)
          MergedCond = DDGB2BMelder::createCleanSelect(
              MA.getDivergentCondition(), LeftCond, RightCond, Builder,
              "r2r.cond.sel");
        else
          MergedCond = Builder.CreateSelect(MA.getDivergentCondition(),
                                            LeftCond, RightCond);
      }
      if (B2BMeldingMode == CFMelderB2BMode::DDG) {
        Value *OrigMergedCond = MergedCond;
        if (DDGB2BMelder::stripNotCondition(MergedCond)) {
          MergedBr->swapSuccessors();
          if (auto *OrigI = dyn_cast_or_null<Instruction>(OrigMergedCond))
            DeadUnwrappedConds.push_back(OrigI);
        }
      }
      MergedBr->setCondition(MergedCond);
    }

    return;
  }

  splitExitTerminators(LeftBr, RightBr, MergedBr);
}

void RegionMelder::splitExitTerminators(Instruction *LeftTerm,
                                        Instruction *RightTerm,
                                        Instruction *MergedTerm) {
  // For terminators in exit blocks (or single-BB non-diamond merges where
  // ExitBlockL is null): create two split blocks, clone LeftTerm and RightTerm
  // (whether BranchInst, SwitchInst, etc.), remap their non-BB SSA operands,
  // and dispatch from MergedTerm's block on MA.getDivergentCondition().
  BasicBlock *NewBbLeftBr =
      BasicBlock::Create(MA.getParentFunction()->getContext(),
                         "merged.branch.split", MA.getParentFunction());
  BasicBlock *NewBbRightBr =
      BasicBlock::Create(MA.getParentFunction()->getContext(),
                         "merged.branch.split", MA.getParentFunction());
  if (Profile && Profile->hasProfile()) {
    Profile->copyBBProfile(NewBbLeftBr, LeftTerm->getParent());
    Profile->copyBBProfile(NewBbRightBr, RightTerm->getParent());
    BasicBlock *MP = MergedTerm->getParent();
    double NL = Profile->getBBCount(LeftTerm->getParent(), 0.0);
    double NR = Profile->getBBCount(RightTerm->getParent(), 0.0);
    double NM = Profile->getBBCount(MP, std::max(NL, NR));
    double Both = std::max(0.0, NL + NR - NM);
    Profile->setBranchProf(MP, std::max(0.0, NL - Both),
                           std::max(0.0, NR - Both), Both);
  }

  Instruction *NewLeftTerm = LeftTerm->clone();
  Instruction *NewRightTerm = RightTerm->clone();
  for (unsigned I = 0; I < NewLeftTerm->getNumOperands(); ++I) {
    Value *Op = NewLeftTerm->getOperand(I);
    if (!isa<BasicBlock>(Op) && OrigToMergedValues.count(Op))
      NewLeftTerm->setOperand(I, OrigToMergedValues[Op]);
  }
  for (unsigned I = 0; I < NewRightTerm->getNumOperands(); ++I) {
    Value *Op = NewRightTerm->getOperand(I);
    if (!isa<BasicBlock>(Op) && OrigToMergedValues.count(Op))
      NewRightTerm->setOperand(I, OrigToMergedValues[Op]);
  }

  IRBuilder<> Builder(NewBbLeftBr);
  Builder.Insert(NewLeftTerm);
  Builder.SetInsertPoint(NewBbRightBr);
  Builder.Insert(NewRightTerm);

  BasicBlock *MergedParent = MergedTerm->getParent();
  BranchInst *NewBi = nullptr;
  if (B2BMeldingMode == CFMelderB2BMode::DDG) {
    Value *SplitCond = MA.getDivergentCondition();
    Value *OrigCond = SplitCond;
    BasicBlock *TrueT = NewBbLeftBr;
    BasicBlock *FalseT = NewBbRightBr;
    if (DDGB2BMelder::stripNotCondition(SplitCond)) {
      std::swap(TrueT, FalseT);
      if (auto *OrigI = dyn_cast_or_null<Instruction>(OrigCond))
        DeadUnwrappedConds.push_back(OrigI);
    }
    NewBi = DDGB2BMelder::createCleanCondBranch(SplitCond, TrueT, FalseT,
                                                MergedParent);
  } else {
    Builder.SetInsertPoint(MergedParent);
    NewBi = Builder.CreateCondBr(MA.getDivergentCondition(), NewBbLeftBr,
                                 NewBbRightBr);
  }
  MergedTerm->eraseFromParent();

  MergedValuesToLeftValues[NewBi] = LeftTerm;
  MergedValuesToRightValues[NewBi] = RightTerm;
  OrigToMergedValues[LeftTerm] = NewBi;
  OrigToMergedValues[RightTerm] = NewBi;

  SmallPtrSet<BasicBlock *, 8> SeenLeftSuccs, SeenRightSuccs;
  for (unsigned S = 0; S < NewLeftTerm->getNumSuccessors(); ++S) {
    BasicBlock *SuccBb = NewLeftTerm->getSuccessor(S);
    if (SeenLeftSuccs.insert(SuccBb).second)
      SuccBb->replacePhiUsesWith(LeftTerm->getParent(), NewBbLeftBr);
  }
  for (unsigned S = 0; S < NewRightTerm->getNumSuccessors(); ++S) {
    BasicBlock *SuccBb = NewRightTerm->getSuccessor(S);
    if (SeenRightSuccs.insert(SuccBb).second)
      SuccBb->replacePhiUsesWith(RightTerm->getParent(), NewBbRightBr);
  }
}

void RegionMelder::setOprendsForNonMatchingStore(StoreInst *SI, bool IsLeft) {
  // non matching store instructions causes invalid memory write in
  // L or R path. To avoid this we have to add a redundant load that reads the
  // curent value of the address. and depending on the path we pick the correct
  // to value to write. i.e. current value in the non-matching path or intended
  // value in the matching path
  Value *Addr = SI->getPointerOperand();
  Value *Val = SI->getValueOperand();

  // find the merged operends
  if (OrigToMergedValues.find(Addr) != OrigToMergedValues.end())
    Addr = OrigToMergedValues[Addr];
  if (OrigToMergedValues.find(Val) != OrigToMergedValues.end())
    Val = OrigToMergedValues[Val];

  // create a load for the addr (gets current value)
  IRBuilder<> Builder(SI);
  Builder.SetInsertPoint(SI);
  LoadInst *RedunLoad = Builder.CreateLoad(Addr, "redun.load");
  // create a switch to pick the right value
  Value *ValueL = nullptr, *ValueR = nullptr;
  if (IsLeft) {
    ValueL = Val;
    ValueR = RedunLoad;
  } else {
    ValueL = RedunLoad;
    ValueR = Val;
  }
  Value *ValToStore =
      (B2BMeldingMode == CFMelderB2BMode::DDG)
          ? DDGB2BMelder::createCleanSelect(MA.getDivergentCondition(), ValueL,
                                            ValueR, Builder, "r2r.store.sel")
          : Builder.CreateSelect(MA.getDivergentCondition(), ValueL, ValueR);

  // set the value
  SI->setOperand(0, ValToStore);
  // set the addr
  SI->setOperand(1, Addr);
}

void RegionMelder::setOperends(Instruction *LeftI, Instruction *RightI,
                               Instruction *MergedI) {
  bool SwapR = (B2BMeldingMode == CFMelderB2BMode::DDG && LeftI && RightI &&
                MergedI->getNumOperands() == 2 &&
                SwapRightOperandsMap.lookup(LeftI));

  for (unsigned I = 0; I < MergedI->getNumOperands(); I++) {
    Value *LeftOp = nullptr, *RightOp = nullptr;

    if (LeftI)
      LeftOp = LeftI->getOperand(I);
    if (RightI)
      RightOp = RightI->getOperand(SwapR ? (1 - I) : I);

    if (LeftOp && OrigToMergedValues.find(LeftOp) != OrigToMergedValues.end())
      LeftOp = OrigToMergedValues[LeftOp];
    if (RightOp && OrigToMergedValues.find(RightOp) != OrigToMergedValues.end())
      RightOp = OrigToMergedValues[RightOp];

    // if the operends are different add a select to pick the correct one
    Value *NewOp = LeftOp ? LeftOp : RightOp;
    if (LeftOp && RightOp && LeftOp != RightOp) {
      if (B2BMeldingMode == CFMelderB2BMode::DDG) {
        Value *CanonCond = MA.getDivergentCondition();
        Value *CanonL = LeftOp;
        Value *CanonR = RightOp;
        if (DDGB2BMelder::stripNotCondition(CanonCond))
          std::swap(CanonL, CanonR);
        RegionSelectKey Key{MergedI->getParent(),
                            {CanonCond, {CanonL, CanonR}}};
        auto It = SelectCache.find(Key);
        if (It != SelectCache.end()) {
          if (auto *CachedI = dyn_cast<Instruction>(It->second)) {
            if (CachedI->getParent() == MergedI->getParent()) {
              NewOp = CachedI;
              MergedI->setOperand(I, NewOp);
              continue;
            }
          }
        }
        IRBuilder<> SelB(MergedI);
        NewOp = DDGB2BMelder::createCleanSelect(
            CanonCond, CanonL, CanonR, SelB, "merged.select");
        if (auto *SelI = dyn_cast<Instruction>(NewOp))
          if (SelI->getParent() == MergedI->getParent())
            SelectCache[Key] = NewOp;
      } else {
        SelectInst *Select =
            SelectInst::Create(MA.getDivergentCondition(), LeftOp, RightOp,
                               "merged.select", MergedI);
        NewOp = dyn_cast<Value>(Select);
      }
    }

    // set the new operenf
    MergedI->setOperand(I, NewOp);
  }
}

void RegionMelder::runPostMergeCleanup() {

  // replace all uses with merged vals
  // ignore basicblocks
  for (auto &Entry : RegionInstrAlignement) {

    Value *L = Entry.get(0);
    Value *R = Entry.get(1);

    Value *MergedValLeft = nullptr;
    Value *MergedValRight = nullptr;
    if (Entry.match()) {
      if (isa<BasicBlock>(L)) {
        MergedValLeft = LeftBbToMergedBb[dyn_cast<BasicBlock>(L)];
        MergedValRight = MergedValLeft;

      } else if (isa<PHINode>(L)) {
        MergedValLeft = OrigToMergedValues[L];
        MergedValRight = OrigToMergedValues[R];
      } else {
        MergedValLeft = OrigToMergedValues[L];
        MergedValRight = MergedValLeft;
      }

      L->replaceAllUsesWith(MergedValLeft);
      R->replaceAllUsesWith(MergedValRight);

    } else {
      if (L != nullptr) {
        if (isa<BasicBlock>(L))
          MergedValLeft = LeftBbToMergedBb[dyn_cast<BasicBlock>(L)];
        else
          MergedValLeft = OrigToMergedValues[L];

        L->replaceAllUsesWith(MergedValLeft);
      }
      if (R != nullptr) {
        if (isa<BasicBlock>(R))
          MergedValRight = LeftBbToMergedBb[dyn_cast<BasicBlock>(R)];
        else
          MergedValRight = OrigToMergedValues[R];

        R->replaceAllUsesWith(MergedValRight);
      }
    }
  }
  // fix outside phi nodes that are invalid after merge
  // FixOutsidePHINodes(outsidePhisBeforeRAUW);

  // erase orig instructions in merged regions
  for (auto &Entry : RegionInstrAlignement) {

    Value *L = Entry.get(0);
    Value *R = Entry.get(1);

    if (Entry.match()) {
      if (isa<BasicBlock>(L)) {
        if (L != R) {
          dyn_cast<BasicBlock>(L)->eraseFromParent();
          dyn_cast<BasicBlock>(R)->eraseFromParent();
        } else {
          dyn_cast<BasicBlock>(L)->eraseFromParent();
        }
      }
    } else {
      if (L != nullptr) {
        if (isa<BasicBlock>(L)) {
          dyn_cast<BasicBlock>(L)->eraseFromParent();
        }
      }

      if (R != nullptr) {
        if (isa<BasicBlock>(R)) {
          dyn_cast<BasicBlock>(R)->eraseFromParent();
        }
      }
    }
  }

  // merging can result in additional predessors for merged entry blocks
  // scan all phi nodes and add missing incoming blocks, value will be undef
  // because these transitions will not happen during execution
  for (auto &BB : *MA.getParentFunction()) {
    for (PHINode &PN : BB.phis()) {
      for (auto It = pred_begin(&BB); It != pred_end(&BB); ++It) {
        if (PN.getBasicBlockIndex(*It) < 0) {
          PN.addIncoming(UndefValue::get(PN.getType()), *It);
        }
      }
    }
  }
}

Region *RegionMelder::getRegionToReplicate(BasicBlock *MatchedBlock,
                                           BasicBlock *PathEntry) {
  Region *Candidate = MA.getRI()->getRegionFor(MatchedBlock);
  while (Candidate && !Candidate->isTopLevelRegion()) {
    BasicBlock *Entry = Candidate->getEntry();
    if (Candidate->getExit() && Candidate->contains(MatchedBlock) &&
        MA.getDT()->dominates(PathEntry, Entry) &&
        MA.getPDT()->dominates(Entry, PathEntry)) {
      return Candidate;
    }
    Candidate = Candidate->getParent();
  }
  return nullptr;
}


static bool isSafeToReplicateRegion(Region *R, BasicBlock *ExpandedBlock,
                                    const LoopInfo *LI) {
  if (!R || !ExpandedBlock || !ExpandedBlock->getUniqueSuccessor())
    return false;
  BasicBlock *Entry = R->getEntry();
  BasicBlock *Exit = R->getExit();
  const Loop *EntryLoop = LI ? LI->getLoopFor(Entry) : nullptr;

  // RegionReplicator only supports acyclic regions whose internal blocks all
  // end in BranchInst. Replicating a loop or SwitchInst either crashes in
  // replicateCFG/concretizeBranchConditions or turns a loop latch into an
  // unconditional infinite loop.
  DenseMap<BasicBlock *, unsigned> Color; // 0=unvisited, 1=visiting, 2=done
  for (BasicBlock *BB : R->blocks()) {
    if (!isa<BranchInst>(BB->getTerminator()))
      return false;
    if (LI && LI->getLoopFor(BB) != EntryLoop)
      return false;
    Color[BB] = 0;
  }

  // Explicit DFS cycle check inside R->blocks() (catches irreducible cycles
  // and works even when LoopInfo is null).
  SmallVector<std::pair<BasicBlock *, succ_iterator>, 16> Stack;
  for (BasicBlock *StartBB : R->blocks()) {
    if (Color[StartBB] != 0)
      continue;
    Color[StartBB] = 1;
    Stack.push_back({StartBB, succ_begin(StartBB)});
    while (!Stack.empty()) {
      BasicBlock *Curr = Stack.back().first;
      succ_iterator &It = Stack.back().second;
      if (It == succ_end(Curr)) {
        Color[Curr] = 2;
        Stack.pop_back();
        continue;
      }
      BasicBlock *Succ = *It++;
      if (Succ == Exit || !R->contains(Succ))
        continue;
      unsigned C = Color.lookup(Succ);
      if (C == 1)
        return false; // internal cycle
      if (C == 0) {
        Color[Succ] = 1;
        Stack.push_back({Succ, succ_begin(Succ)});
      }
    }
  }
  return true;
}

bool RegionMelder::evaluateMergeGainImpl(unsigned Index, double &OutGain,
                                         bool SilentDryRun,
                                         B2BPlan *OutB2BPlan,
                                         double *OutOuterCredit,
                                         const char **OutKind) {
  OutGain = 0.0;
  if (OutOuterCredit)
    *OutOuterCredit = 0.0;
  if (OutKind)
    *OutKind = "NONE";
  if (B2BMeldingMode != CFMelderB2BMode::DDG)
    return false;
  auto ExitBlocks = MA.getRegionMatchExitBlocks(Index);
  auto EntryBlocks = MA.getRegionMatchEntryBlocks(Index);
  const DARMCostModel &CM = getDARMCostModel();
  Function *ParentFn = MA.getParentFunction();
  const DataLayout &DL = ParentFn->getParent()->getDataLayout();
  const bool IsNVPTX = Triple(ParentFn->getParent()->getTargetTriple()).isNVPTX();
  // Soundness guard: DivergentBB must dominate both matched entry blocks so
  // MA.getDivergentCondition() dominates UnifyBB and the merged region.
  // (For B2R with multiple candidates, dominance is checked per candidate below.)
  if (!MA.hasB2RCandidates() &&
      (!MA.getDT()->dominates(MA.getDivergentBlock(), EntryBlocks.first) ||
       !MA.getDT()->dominates(MA.getDivergentBlock(), EntryBlocks.second))) {
    if (!SilentDryRun)
      INFO << "DDG-CFMelder skipped: DivergentBB does not dominate both "
              "matched entry blocks\n";
    return false;
  }

  DDGB2BMelder Melder(TTI, GPUDA, AA, MA.getDT(), LI);
  Melder.setProfile(Profile);
  if (SilentDryRun)
    Melder.setSilentDryRun(true, HashFnNameOverride);

  // Helper: compute nesting depth of block BB inside region starting at Entry
  // (number of dominating conditional branches strictly between DivBB and BB,
  // used only in profile-free mode to scale nested B2R/R2R reach probability).
  auto getNestingDepth = [&](BasicBlock *BB, BasicBlock *DivBB) -> unsigned {
    if (!BB || !DivBB || BB == DivBB || !MA.getDT())
      return 0;
    unsigned Depth = 0;
    DomTreeNode *N = MA.getDT()->getNode(BB);
    DomTreeNode *DivN = MA.getDT()->getNode(DivBB);
    if (!N || !DivN)
      return 0;
    N = N->getIDom();
    while (N && N != DivN) {
      if (BasicBlock *DomBB = N->getBlock())
        if (auto *BI = dyn_cast<BranchInst>(DomBB->getTerminator()))
          if (BI->isConditional())
            ++Depth;
      N = N->getIDom();
    }
    return Depth;
  };

  auto getOuterBranchCredit = [&]() -> std::pair<double, double> {
    double NBr = 1.0, NBrBoth = getDARMDefaultDivProb();
    if (Profile) {
      auto P = Profile->getOuterBranchCounts(MA.getDivergentBlock());
      NBr = P.first;
      NBrBoth = P.second;
    }
    double Credit = NBrBoth * CM.CostSplit2Way +
                    std::max(0.0, NBr - NBrBoth) * CM.CostSplit1Way;
    return {NBr, Credit};
  };

  // 1) Pure single-BB (B2B) without region-side candidate enumeration
  if (!MA.hasB2RCandidates() && !MA.requireRegionReplication() &&
      !ExitBlocks.first && !ExitBlocks.second) {
    B2BPlan Plan = Melder.planBlockPair(
        EntryBlocks.first, EntryBlocks.second, MA.getDivergentBlock(),
        MA.getDivergentCondition(), /*ExplicitMergeBB=*/nullptr, 0, 0,
        AllowNegativeGain);
    if (!AllowNegativeGain && !Plan.isProfitable()) {
      if (!SilentDryRun)
        INFO << "DDG-B2B rejected unprofitable merge (NetGain="
             << Plan.Cost.getNetGain() << ")\n";
      return false;
    }
    if (AllowNegativeGain &&
        (!Plan.LeftBB || !Plan.RightBB ||
         (Plan.Segments.empty() &&
          (Plan.LeftBB->size() > 1 || Plan.RightBB->size() > 1))))
      return false;
    // U2b: dynamic wavefront counts already capture loop frequency; loop weight
    // 1+depth is deleted.
    OutGain = CM.evaluate(Plan.Cost.toCostTerms());
    if (OutOuterCredit)
      *OutOuterCredit = Plan.Cost.OuterBranchCredit;
    if (OutKind)
      *OutKind = "B2B";
    if (OutB2BPlan)
      *OutB2BPlan = std::move(Plan);
    return AllowNegativeGain || CM.isProfitableGain(OutGain);
  }

  // 2) Region-to-Region (R2R) with exact flip-orientation enumeration & unified
  //    DARMCostModel::evaluate() priced by per-pair dynamic wavefront counts
  if (EnableRegionNetGainGate && !MA.requireRegionReplication() &&
      ExitBlocks.first && ExitBlocks.second) {
    const auto &CandIsos = MA.getCandidateIsomorphisms(Index);
    SmallVector<RegionIsomorphism, 2> FallbackVec;
    const SmallVectorImpl<RegionIsomorphism> *IsoList = &CandIsos;
    if (CandIsos.empty()) {
      FallbackVec.push_back(
          {MA.getRegionMatch(Index), MA.getFlippedBranches(Index)});
      IsoList = &FallbackVec;
    }

    // Memoize block-pair ILP plans across candidate orientations of this R2R pair
    DenseMap<std::pair<BasicBlock *, BasicBlock *>, B2BPlan> PairPlanCache;
    auto getSubPlan = [&](BasicBlock *BL, BasicBlock *BR) -> const B2BPlan & {
      auto It = PairPlanCache.find({BL, BR});
      if (It != PairPlanCache.end())
        return It->second;
      unsigned DL_ = getNestingDepth(BL, MA.getDivergentBlock());
      unsigned DR_ = getNestingDepth(BR, MA.getDivergentBlock());
      B2BPlan P = Melder.planBlockPair(BL, BR, MA.getDivergentBlock(),
                                       MA.getDivergentCondition(),
                                       /*ExplicitMergeBB=*/nullptr, DL_, DR_);
      return PairPlanCache.try_emplace({BL, BR}, std::move(P)).first->second;
    };

    auto OuterBr = getOuterBranchCredit();
    double OuterNBr = OuterBr.first;
    double OuterCredit = OuterBr.second;
    bool ExitMismatch =
        (ExitBlocks.first != ExitBlocks.second) &&
        (ExitBlocks.first->getTerminator()->getNumSuccessors() > 1 ||
         ExitBlocks.second->getTerminator()->getNumSuccessors() > 1 ||
         ExitBlocks.first->getUniqueSuccessor() !=
             ExitBlocks.second->getUniqueSuccessor());

    int BestIsoIdx = -1;
    double BestGain = -1e30;
    unsigned BestMerged = 0, BestSplits = 0;

    // Build deterministic BB index map so Iso.Mapping iteration never depends
    // on DenseMap pointer-hash order.
    DenseMap<const BasicBlock *, unsigned> BBOrder;
    unsigned BBOrdIdx = 0;
    for (const BasicBlock &BB : *ParentFn)
      BBOrder[&BB] = BBOrdIdx++;

    for (unsigned IsoIdx = 0; IsoIdx < IsoList->size(); ++IsoIdx) {
      const RegionIsomorphism &Iso = (*IsoList)[IsoIdx];

      // U2c: Admissible O(|R|) region-level upper bound BEFORE calling ILP on
      // any block pair in this isomorphism.
      struct IsoPairInfo {
        BasicBlock *BL;
        BasicBlock *BR;
        DARMPairCounts PairC;
        double PairUB;
        double MinBrCost;
        double InternalBrCredit;
      };
      SmallVector<std::pair<BasicBlock *, BasicBlock *>, 16> SortedIsoPairs;
      SortedIsoPairs.reserve(Iso.Mapping.size());
      for (const auto &KV : Iso.Mapping) {
        if (KV.first == ExitBlocks.first && KV.second == ExitBlocks.second)
          continue;
        SortedIsoPairs.push_back({KV.first, KV.second});
      }
      std::sort(SortedIsoPairs.begin(), SortedIsoPairs.end(),
                [&](const std::pair<BasicBlock *, BasicBlock *> &A,
                    const std::pair<BasicBlock *, BasicBlock *> &B) {
                  unsigned OA = BBOrder.lookup(A.first);
                  unsigned OB = BBOrder.lookup(B.first);
                  if (OA != OB)
                    return OA < OB;
                  return BBOrder.lookup(A.second) < BBOrder.lookup(B.second);
                });

      SmallVector<IsoPairInfo, 16> PairInfos;
      PairInfos.reserve(SortedIsoPairs.size());
      double RunningUB =
          OuterCredit - (ExitMismatch ? OuterNBr * CM.CostSplit2Way : 0.0);

      for (const auto &KV : SortedIsoPairs) {
        BasicBlock *BL = KV.first;
        BasicBlock *BR = KV.second;
        unsigned DL_ = getNestingDepth(BL, MA.getDivergentBlock());
        unsigned DR_ = getNestingDepth(BR, MA.getDivergentBlock());
        bool IsEntryPair = (BL == EntryBlocks.first && BR == EntryBlocks.second);
        DARMPairCounts PairC =
            Profile ? Profile->getPairCounts(MA.getDivergentBlock(), BL, BR,
                                             IsEntryPair, DL_, DR_)
                    : DARMPairCounts::fromDefaultProb(
                          getDARMDefaultDivProb(),
                          std::pow(0.5 * (1.0 + getDARMDefaultDivProb()),
                                   static_cast<double>(DL_)),
                          std::pow(0.5 * (1.0 + getDARMDefaultDivProb()),
                                   static_cast<double>(DR_)));
        double PUB = 0.0;
        if (BL->size() > 1 || BR->size() > 1) {
          PUB = Melder.estimateBlockPairNetGainUpperBound(
              BL, BR, PairC, /*IsCanonicalDiamond=*/false, nullptr, 0.0);
        }
        double MinBrCost = 0.0;
        double InternalBrCredit = 0.0;
        auto *LBr = dyn_cast<BranchInst>(BL->getTerminator());
        auto *RBr = dyn_cast<BranchInst>(BR->getTerminator());
        if (LBr && RBr && LBr->isConditional() && RBr->isConditional()) {
          Value *LCond = LBr->getCondition();
          Value *RCond = RBr->getCondition();
          bool IsFlipped = Iso.FlippedLeftBranches.count(BL) > 0;
          auto *LCI = dyn_cast<Instruction>(LCond);
          auto *RCI = dyn_cast<Instruction>(RCond);
          bool CanCondsMerge =
              (LCI && LCI->getParent() == BL && RCI && RCI->getParent() == BR);
          double BrSel = 0.0, BrFlip = 0.0;
          CM.addR2RBranchCondCost(LCond, RCond, IsFlipped, CanCondsMerge, DL,
                                  IsNVPTX, BrSel, BrFlip);
          MinBrCost = PairC.NMerged * (BrSel + BrFlip);
          // Merging aligned internal conditional branches eliminates one
          // branch execution on the PairC.NBoth wavefronts where both sides
          // are active (1-way if one successor post-dominates the other, else
          // 2-way).
          auto isOneWayBr = [&](const BranchInst *Br) -> bool {
            BasicBlock *S0 = Br->getSuccessor(0);
            BasicBlock *S1 = Br->getSuccessor(1);
            if (!S0 || !S1)
              return true;
            if (S0 == S1)
              return true;
            const PostDominatorTree *PDT = MA.getPDT();
            return PDT && (PDT->dominates(S0, S1) || PDT->dominates(S1, S0));
          };
          bool IsOneWay = isOneWayBr(LBr) && isOneWayBr(RBr);
          InternalBrCredit =
              PairC.NBoth * (IsOneWay ? CM.CostSplit1Way : CM.CostSplit2Way);
        }
        RunningUB += PUB + InternalBrCredit - MinBrCost;
        PairInfos.push_back({BL, BR, PairC, PUB, MinBrCost, InternalBrCredit});
      }

      if ((!AllowNegativeGain && !CM.isProfitableGain(RunningUB + 1e-7)) ||
          (BestIsoIdx >= 0 && RunningUB <= BestGain + 1e-9))
        continue;

      DARMCostTerms R2RTerms;
      R2RTerms.EliminatedBranchCredit = OuterCredit;
      unsigned TotalMerged = 0;
      unsigned TotalSplits = 0;
      bool PrunedMidIso = false;

      for (const IsoPairInfo &PI : PairInfos) {
        BasicBlock *BL = PI.BL;
        BasicBlock *BR = PI.BR;
        const DARMPairCounts &PairC = PI.PairC;
        const B2BPlan *SubPlanPtr = nullptr;
        double ActualPairGain = 0.0;
        if (BL->size() > 1 || BR->size() > 1) {
          SubPlanPtr = &getSubPlan(BL, BR);
          DARMCostTerms SubT = SubPlanPtr->Cost.toCostTerms();
          ActualPairGain = CM.evaluate(SubT);
          R2RTerms.addScaled(SubT, 1.0);
          TotalMerged += SubPlanPtr->Cost.NumMerged;
          TotalSplits +=
              SubPlanPtr->Cost.NumBranch1Way + SubPlanPtr->Cost.NumBranch2Way;
        }
        // Account for internal conditional branch r2r.cond.sel & r2r.flip.cond
        // emitted by setOperendsForBr, scaled by this pair's n_merged.
        double ActualBrCost = 0.0;
        auto *LBr = dyn_cast<BranchInst>(BL->getTerminator());
        auto *RBr = dyn_cast<BranchInst>(BR->getTerminator());
        if (LBr && RBr && LBr->isConditional() && RBr->isConditional()) {
          Value *LCond = LBr->getCondition();
          Value *RCond = RBr->getCondition();
          bool CondsMerged = false;
          if (SubPlanPtr) {
            for (const B2BStep &St : SubPlanPtr->Steps) {
              if (St.StepKind == B2BStep::MERGE && St.LeftI == LCond &&
                  St.RightI == RCond) {
                CondsMerged = true;
                break;
              }
            }
          }
          double BrSel = 0.0, BrFlip = 0.0;
          bool IsFlipped = Iso.FlippedLeftBranches.count(BL) > 0;
          CM.addR2RBranchCondCost(LCond, RCond, IsFlipped, CondsMerged, DL,
                                  IsNVPTX, BrSel, BrFlip);
          R2RTerms.SelectCost += PairC.NMerged * BrSel;
          R2RTerms.FlipXorCost += PairC.NMerged * BrFlip;
          R2RTerms.EliminatedBranchCredit += PI.InternalBrCredit;
          ActualBrCost = PairC.NMerged * (BrSel + BrFlip);
        }
        // Incremental branch-and-bound tightening as each block pair is solved.
        RunningUB = RunningUB - (PI.PairUB - PI.MinBrCost) +
                    (ActualPairGain - ActualBrCost);
        if ((!AllowNegativeGain && !CM.isProfitableGain(RunningUB + 1e-7)) ||
            (BestIsoIdx >= 0 && RunningUB <= BestGain + 1e-9)) {
          PrunedMidIso = true;
          break;
        }
      }
      if (PrunedMidIso)
        continue;
      // Exit mismatch generates a real 2-way divergent branch + 2 split blocks
      // in splitExitTerminators -> cost OuterNBr * kappa2.
      if (ExitMismatch)
        R2RTerms.GuardSegmentCost += OuterNBr * CM.CostSplit2Way;

      double Gain = CM.evaluate(R2RTerms);
      if (TotalMerged > 0 &&
          (AllowNegativeGain || CM.isProfitableGain(Gain)) &&
          Gain > BestGain + 1e-9) {
        BestIsoIdx = static_cast<int>(IsoIdx);
        BestGain = Gain;
        BestMerged = TotalMerged;
        BestSplits = TotalSplits;
      }
    }

    if (AuditAlignmentEnum && !SilentDryRun) {
      errs() << "AUDIT_ALIGN kind=R2R fn=" << ParentFn->getName()
             << " div=" << MA.getDivergentBlock()->getName()
             << " k_flip=" << MA.getR2RNumFlippableBranches(Index)
             << " n_isos=" << IsoList->size()
             << " unique_pairs=" << PairPlanCache.size()
             << " fallback=" << (MA.r2rUsedBudgetFallback(Index) ? 1 : 0)
             << " chosen=" << BestIsoIdx
             << " gain=" << format("%.2f", (BestIsoIdx >= 0 ? BestGain : 0.0))
             << "\n";
    }

    if (BestIsoIdx < 0) {
      if (!SilentDryRun)
        INFO << "DDG-R2R rejected unprofitable region merge (n_isos="
             << IsoList->size() << ")\n";
      return false;
    }
    MA.selectRegionIsomorphism(Index, static_cast<unsigned>(BestIsoIdx));
    if (!SilentDryRun)
      INFO << "DDG-R2R accepted region merge (RegionNetGain=" << BestGain
           << ", merged=" << BestMerged << ", splits=" << BestSplits
           << ", iso=" << BestIsoIdx << "/" << IsoList->size() << ")\n";
    OutGain = BestGain;
    if (OutOuterCredit)
      *OutOuterCredit = OuterCredit;
    if (OutKind)
      *OutKind = "R2R";
    return true;
  }

  // 3) BB-to-Region (B2R) with exact Match-block enumeration, per-match-block
  //    dynamic wavefront counts (using MatchBB's counts, NOT outer branch),
  //    and unified DARMCostModel::evaluate()
  if (EnableRegionNetGainGate &&
      (MA.requireRegionReplication() || MA.hasB2RCandidates())) {
    BasicBlock *LeftPathEntry =
        MA.getDivergentBlock()->getTerminator()->getSuccessor(0);
    BasicBlock *RightPathEntry =
        MA.getDivergentBlock()->getTerminator()->getSuccessor(1);
    bool ExpandingLeft = false;
    BasicBlock *ExpandedBlock = nullptr;
    BasicBlock *OtherPathEntry = nullptr;
    SmallVector<BasicBlock *, 16> Candidates;

    if (MA.hasB2RCandidates()) {
      ExpandingLeft = MA.isB2RExpandingLeft();
      ExpandedBlock = ExpandingLeft ? EntryBlocks.first : EntryBlocks.second;
      OtherPathEntry = ExpandingLeft ? RightPathEntry : LeftPathEntry;
      const auto &Cs = MA.getB2RCandidateBlocks();
      Candidates.assign(Cs.begin(), Cs.end());
    } else {
      auto Mapping = MA.getRegionMatch(Index);
      BasicBlock *Left = Mapping.begin()->first;
      BasicBlock *Right = Mapping.begin()->second;
      if (MA.getPDT()->dominates(Left, LeftPathEntry)) {
        ExpandingLeft = true;
        ExpandedBlock = Left;
        OtherPathEntry = RightPathEntry;
        Candidates.push_back(Right);
      } else {
        ExpandingLeft = false;
        ExpandedBlock = Right;
        OtherPathEntry = LeftPathEntry;
        Candidates.push_back(Left);
      }
    }

    if (!ExpandedBlock || ExpandedBlock->size() <= 1)
      return false;

    auto OuterBr = getOuterBranchCredit();
    double OuterCredit = OuterBr.second;
    Value *ConstTrue = ConstantInt::getTrue(Type::getInt1Ty(ParentFn->getContext()));
    Instruction *DivTerm = MA.getDivergentBlock()->getTerminator();

    BasicBlock *BestCand = nullptr;
    double BestGain = -1e30;
    double BestOuterCredit = 0.0;
    unsigned BestMerged = 0, BestSplits = 0;
    double BestRepCost = 0.0;
    unsigned NumEvaluated = 0, NumPruned = 0, NumUnsafe = 0;

    for (BasicBlock *Cand : Candidates) {
      if (!Cand || Cand->size() <= 1)
        continue;
      BasicBlock *Left = ExpandingLeft ? ExpandedBlock : Cand;
      BasicBlock *Right = ExpandingLeft ? Cand : ExpandedBlock;
      if (!MA.getDT()->dominates(MA.getDivergentBlock(), Left) ||
          !MA.getDT()->dominates(MA.getDivergentBlock(), Right)) {
        ++NumUnsafe;
        continue;
      }

      unsigned DepthL = getNestingDepth(Left, MA.getDivergentBlock());
      unsigned DepthR = getNestingDepth(Right, MA.getDivergentBlock());
      DARMPairCounts MatchC =
          Profile ? Profile->getPairCounts(MA.getDivergentBlock(), Left, Right,
                                           /*IsB2B=*/false, DepthL, DepthR)
                  : DARMPairCounts::fromDefaultProb(
                        getDARMDefaultDivProb(),
                        std::pow(0.5 * (1.0 + getDARMDefaultDivProb()),
                                 static_cast<double>(DepthL)),
                        std::pow(0.5 * (1.0 + getDARMDefaultDivProb()),
                                 static_cast<double>(DepthR)));

      bool NeedsRep = !MA.getPDT()->dominates(Cand, OtherPathEntry);
      double RepSelectCost = 0.0;
      double RepGuardCost = 0.0;
      if (NeedsRep) {
        Region *RToRep = getRegionToReplicate(Cand, OtherPathEntry);
        if (!isSafeToReplicateRegion(RToRep, ExpandedBlock, LI)) {
          ++NumUnsafe;
          continue;
        }
        auto ActiveBlocks =
            RegionReplicator::computeExpandedReachableBlocks(RToRep, Cand);
        for (BasicBlock *BB : ActiveBlocks) {
          double BBExec = MatchC.NMerged;
          if (Profile && Profile->hasProfile()) {
            double OrigN = Profile->getBBCount(BB, 0.0);
            bool OnPathToCand =
                (BB == OtherPathEntry || MA.getDT()->dominates(BB, Cand));
            BBExec = OnPathToCand ? std::max(OrigN, MatchC.NMerged) : OrigN;
          }
          if (auto *BI = dyn_cast<BranchInst>(BB->getTerminator()))
            if (BI->isConditional())
              RepSelectCost +=
                  BBExec * CM.getSelectCost(BI->getCondition(), ConstTrue, DL,
                                            IsNVPTX);
          bool HasGuardedSideEffect = false;
          for (Instruction &I : *BB) {
            if (I.isTerminator() || isa<PHINode>(&I))
              continue;
            if (auto *SI = dyn_cast<StoreInst>(&I)) {
              if (RegionReplicator::isSafeForPredicatedRMW(SI, MA.getDT(),
                                                           DivTerm)) {
                RepSelectCost +=
                    BBExec * CM.getSafeRMWSelectCost(SI->getValueOperand(), DL,
                                                     IsNVPTX);
                RepGuardCost +=
                    BBExec * CM.getSafeRMWLoadCost(
                                 SI->getValueOperand()->getType(), DL, IsNVPTX);
              } else {
                HasGuardedSideEffect = true;
              }
            } else if (!DDGB2BMelder::isSafeToSpeculateUnconditionally(&I)) {
              HasGuardedSideEffect = true;
            }
          }
          if (HasGuardedSideEffect)
            RepGuardCost += BBExec * CM.CostSplit1Way; // GuardedBBs = kappa1
        }
      }

      // U2c: Zero-count skip + tighter admissible upper-bound prune using
      // Match block's counts (including provable minimum Guard+Spec cost).
      if (MatchC.HasProfile && MatchC.NMerged <= 1e-12) {
        ++NumPruned;
        continue;
      }
      BasicBlock *CandMergeBB = nullptr;
      bool CandIsCanon = DDGB2BMelder::isCanonicalDiamond(
          MA.getDivergentBlock(), Left, Right, CandMergeBB);
      double CandOuterCredit =
          CandIsCanon ? MatchC.outerBranchCost(CM.CostSplit1Way, CM.CostSplit2Way)
                      : 0.0;
      double PairUB = Melder.estimateBlockPairNetGainUpperBound(
          Left, Right, MatchC, CandIsCanon, CandMergeBB, CandOuterCredit);
      double UB = PairUB +
                  (NeedsRep ? (OuterCredit - RepSelectCost - RepGuardCost)
                            : 0.0);
      bool PruneByThresh =
          !AllowNegativeGain &&
          ((CM.MinNetGainThreshold > 0.0)
               ? (UB < CM.MinNetGainThreshold - 1e-9)
               : (UB <= 1e-9));
      bool PruneByBest = (BestCand != nullptr && UB <= BestGain + 1e-9);
      if (PruneByThresh || PruneByBest) {
        ++NumPruned;
        continue;
      }

      ++NumEvaluated;
      B2BPlan Plan = Melder.planBlockPair(Left, Right, MA.getDivergentBlock(),
                                          MA.getDivergentCondition(),
                                          /*ExplicitMergeBB=*/nullptr, DepthL,
                                          DepthR, AllowNegativeGain);
      DARMCostTerms B2RTerms;
      B2RTerms.addScaled(Plan.Cost.toCostTerms(), 1.0);
      double UsedOuterCredit = Plan.Cost.OuterBranchCredit;
      if (NeedsRep) {
        B2RTerms.EliminatedBranchCredit += OuterCredit;
        B2RTerms.SelectCost += RepSelectCost;
        B2RTerms.GuardSegmentCost += RepGuardCost;
        UsedOuterCredit += OuterCredit;
      }
      double Gain = CM.evaluate(B2RTerms);
      unsigned TotalSplits = Plan.Cost.NumBranch1Way + Plan.Cost.NumBranch2Way;
      if (Plan.Cost.NumMerged > 0 &&
          (AllowNegativeGain || CM.isProfitableGain(Gain)) &&
          Gain > BestGain + 1e-9) {
        BestCand = Cand;
        BestGain = Gain;
        BestOuterCredit = UsedOuterCredit;
        BestMerged = Plan.Cost.NumMerged;
        BestSplits = TotalSplits;
        BestRepCost = RepSelectCost + RepGuardCost;
      }
    }

    if (AuditAlignmentEnum && !SilentDryRun) {
      errs() << "AUDIT_ALIGN kind=B2R fn=" << ParentFn->getName()
             << " div=" << MA.getDivergentBlock()->getName()
             << " n_cands=" << Candidates.size()
             << " eval=" << NumEvaluated
             << " pruned=" << NumPruned
             << " unsafe=" << NumUnsafe
             << " chosen=" << (BestCand ? BestCand->getName() : "none")
             << " gain=" << format("%.2f", (BestCand ? BestGain : 0.0)) << "\n";
    }

    if (!BestCand) {
      if (!SilentDryRun)
        INFO << "DDG-B2R rejected unprofitable replication merge (cands="
             << Candidates.size() << ", eval=" << NumEvaluated
             << ", pruned=" << NumPruned << ")\n";
      return false;
    }
    MA.selectB2RMatchBlock(BestCand);
    if (!SilentDryRun)
      INFO << "DDG-B2R accepted replication merge (B2RNetGain=" << BestGain
           << ", merged=" << BestMerged << ", splits=" << BestSplits
           << ", repCost=" << BestRepCost << ", cands=" << Candidates.size()
           << ", pruned=" << NumPruned << ")\n";
    OutGain = BestGain;
    if (OutOuterCredit)
      *OutOuterCredit = BestOuterCredit;
    if (OutKind)
      *OutKind = ExpandingLeft ? "B2R" : "R2B";
    return true;
  }

  // If EnableRegionNetGainGate is disabled for R2R/B2R, dry-run returns false
  // while commit path in merge() proceeds ungated (preserving legacy flag).
  return false;
}

bool RegionMelder::evaluateMergeGain(unsigned Index, double &OutGain,
                                     double *OutOuterCredit,
                                     const char **OutKind) {
  return evaluateMergeGainImpl(Index, OutGain, /*SilentDryRun=*/true,
                               /*OutB2BPlan=*/nullptr, OutOuterCredit, OutKind);
}

bool RegionMelder::merge(unsigned Index) {
  // Reset per-merge state so a RegionMelder instance is clean on every call.
  SelectCache.clear();
  SwapRightOperandsMap.clear();
  FlippedLeftBranches.clear();
  ActiveReplicatedOrigBBs.clear();
  PredicatedRMWInsts.clear();
  EntryBlockL = EntryBlockR = nullptr;
  ExitBlockL = ExitBlockR = nullptr;
  CurrMapping.clear();
  RegionInstrAlignement.clear();
  MergedValuesToLeftValues.clear();
  MergedValuesToRightValues.clear();
  OrigToMergedValues.clear();
  LeftBbToMergedBb.clear();
  RightBbToMergedBb.clear();
  MergedInstructions.clear();
  MergedBBs.clear();
  DeadUnwrappedConds.clear();
  SplitRanges.clear();

  bool RegionAlreadySimplified = false;

  // Plan-then-Commit GPU NetGain gate for B2B, R2R, and B2R in DDG mode
  // (reuses evaluateMergeGainImpl so dry-run & commit stay 100% consistent).
  if (B2BMeldingMode == CFMelderB2BMode::DDG) {
    auto ExitBlocks = MA.getRegionMatchExitBlocks(Index);
    auto EntryBlocks = MA.getRegionMatchEntryBlocks(Index);
    bool IsSingleBB = (!MA.hasB2RCandidates() && !MA.requireRegionReplication() &&
                       !ExitBlocks.first && !ExitBlocks.second);
    if (IsSingleBB || EnableRegionNetGainGate) {
      double Gain = 0.0;
      B2BPlan B2BPlanOut;
      if (!evaluateMergeGainImpl(Index, Gain, /*SilentDryRun=*/SandboxDryRun,
                                 IsSingleBB ? &B2BPlanOut : nullptr))
        return false;

      if (IsSingleBB) {
        EntryBlockL = EntryBlocks.first;
        EntryBlockR = EntryBlocks.second;
        if (B2BPlanOut.IsCanonicalDiamond && !DisableMelding) {
          DDGB2BMelder Melder(TTI, GPUDA, AA, MA.getDT(), LI);
          Melder.setProfile(Profile);
          if (SandboxDryRun)
            Melder.setSilentDryRun(true, HashFnNameOverride);
          INFO << "DDG-B2B committing canonical diamond merge (NetGain="
               << B2BPlanOut.Cost.getNetGain() << ")\n";
          if (Melder.emitCanonicalDiamond(B2BPlanOut)) {
            if (!SandboxDryRun) {
              BBToBBMeldings++;
              NumMeldings++;
            }
            return true;
          }
        }
      }
    } else if (!MA.getDT()->dominates(MA.getDivergentBlock(),
                                      EntryBlocks.first) ||
               !MA.getDT()->dominates(MA.getDivergentBlock(),
                                      EntryBlocks.second)) {
      INFO << "DDG-CFMelder skipped: DivergentBB does not dominate both "
              "matched entry blocks\n";
      return false;
    }
  }

  if (MA.requireRegionReplication()) {
    INFO << "Replicating regions in BB-region match\n";
    auto Mapping = MA.getRegionMatch(Index);
    assert(Mapping.size() == 1 &&
           "more than one pair of basic blocks to match in BB-region match");

    // determine on which side region needs to be replicated
    BasicBlock *LeftPathEntry =
        MA.getDivergentBlock()->getTerminator()->getSuccessor(0);
    BasicBlock *RightPathEntry =
        MA.getDivergentBlock()->getTerminator()->getSuccessor(1);

    BasicBlock *ExpandedBlock, *MatchedBlock = nullptr;
    Region *RToReplicate = nullptr;
    BasicBlock *Left = Mapping.begin()->first, *Right = Mapping.begin()->second;
    bool ExpandingLeft = false;
    if (MA.getPDT()->dominates(Left, LeftPathEntry)) {
      DEBUG << "Replicating right region\n";
      ExpandedBlock = Left;
      MatchedBlock = Right;
      RToReplicate = getRegionToReplicate(MatchedBlock, RightPathEntry);
      ExpandingLeft = true;
    } else {
      DEBUG << "Replicating left region\n";
      ExpandedBlock = Right;
      MatchedBlock = Left;
      RToReplicate = getRegionToReplicate(MatchedBlock, LeftPathEntry);
    }
    if (!isSafeToReplicateRegion(RToReplicate, ExpandedBlock, LI)) {
      INFO << "B2R skipped: region to replicate is invalid, cyclic, or "
              "contains non-branch terminators\n";
      return false;
    }

    // simplify the replicated region
    BasicBlock *ExitToReplicate = RToReplicate->getExit();
    BasicBlock *EntryToReplicate = RToReplicate->getEntry();
    if (MA.requireRegionSimplification(RToReplicate)) {
      INFO << "Replicated region is not a simple region, running region "
              "simplification\n";
      BasicBlock *Entry = RToReplicate->getEntry();
      ExitToReplicate =
          simplifyRegion(RToReplicate->getExit(), RToReplicate->getEntry());

      // recompute control-flow analyses , FIXME : this might be too expensive
      MA.recomputeControlFlowAnalyses();
      RToReplicate = MA.getRI()->getRegionFor(Entry);
      INFO << "region after region simplification : ";
      errs() << "[";
      RToReplicate->getEntry()->printAsOperand(errs(), false);
      errs() << " : ";
      RToReplicate->getExit()->printAsOperand(errs(), false);
      errs() << "]\n";

      RegionAlreadySimplified = true;
    }

    // Record which original blocks inside RToReplicate are actually reachable
    // by ExpandedBlock threads so cloneInstructions only guards side effects
    // in those blocks (sibling blocks stay un-guarded and zero-overhead!).
    if (B2BMeldingMode == CFMelderB2BMode::DDG)
      ActiveReplicatedOrigBBs =
          RegionReplicator::computeExpandedReachableBlocks(RToReplicate,
                                                           MatchedBlock);

    // replicate the region
    RegionReplicator RR(MA, ExpandingLeft);
    Region *ReplicatedR =
        RR.replicate(ExpandedBlock, MatchedBlock, RToReplicate, Profile);
    PredicatedRMWInsts = RR.getPredicatedRMWInsts();

    // prepare for melding
    if (ExpandingLeft) {
      EntryBlockL = ReplicatedR->getEntry();
      ExitBlockL = ReplicatedR->getExit();
      EntryBlockR = EntryToReplicate;
      ExitBlockR = ExitToReplicate;
    } else {
      EntryBlockR = ReplicatedR->getEntry();
      ExitBlockR = ReplicatedR->getExit();
      EntryBlockL = EntryToReplicate;
      ExitBlockL = ExitToReplicate;
    }

    RR.getBasicBlockMapping(CurrMapping, ExpandingLeft);

    if (!SandboxDryRun)
      BBToRegionMeldings++;

  } else {

    // set entry and exits
    EntryBlockL = MA.getRegionMatchEntryBlocks(Index).first;
    EntryBlockR = MA.getRegionMatchEntryBlocks(Index).second;

    // exit blocks are set for only region-region melding, otherwise null
    auto ExitBlocks = MA.getRegionMatchExitBlocks(Index);
    if (ExitBlocks.first && ExitBlocks.second) {
      ExitBlockL = ExitBlocks.first;
      ExitBlockR = ExitBlocks.second;
      if (!SandboxDryRun)
        RegionToRegionMeldings++;
    }
    else{
      if (B2BMeldingMode == CFMelderB2BMode::SW &&
          (!isa<BranchInst>(EntryBlockL->getTerminator()) ||
           !isa<BranchInst>(EntryBlockR->getTerminator()))) {
        return false;
      }
      BasicBlock* LeftUniqueSucc = EntryBlockL->getUniqueSuccessor();
      BasicBlock* RightUniqueSucc = EntryBlockR->getUniqueSuccessor();
      // if diamonf control-flow
      if (LeftUniqueSucc && RightUniqueSucc && LeftUniqueSucc == RightUniqueSucc) {
        if (!SandboxDryRun)
          BBToBBMeldings++;
      }
      else {
        if (!SandboxDryRun)
          BBToRegionMeldings++;
      }
    }

    CurrMapping = MA.getRegionMatch(Index);
    FlippedLeftBranches = MA.getFlippedBranches(Index);
  }

  INFO << "Melding entry blocks ";
  EntryBlockL->printAsOperand(errs(), false);
  errs() << " , ";
  EntryBlockR->printAsOperand(errs(), false);
  errs() << "\n";

  if (ExitBlockL) {
    INFO << "Melding exit blocks ";
    ExitBlockL->printAsOperand(errs(), false);
    errs() << " , ";
    ExitBlockR->printAsOperand(errs(), false);
    errs() << "\n";
  }
  // run pre merge passes
  runPreMergePasses(RegionAlreadySimplified);

  if (!DisableMelding) {

    // parentFunc->print(errs());

    // compute alignment
#if ENABLE_TIMING == 1
    auto T1 = std::chrono::high_resolution_clock::now();
#endif
    computeRegionSeqAlignment(CurrMapping);
#if ENABLE_TIMING == 1
    auto T2 = std::chrono::high_resolution_clock::now();
    auto micros = std::chrono::duration_cast<std::chrono::microseconds>(T2-T1).count();
    InstrAlignTime += (unsigned int)(micros);
#endif
    // for(auto& Entry : RegionInstrAlignement) {
    //   if(Entry.getLeft())
    //     Entry.getLeft()->print(errs());
    //   else
    //     errs() << "_";
    //   errs() << ":";
    //   if(Entry.getRight())
    //     Entry.getRight()->print(errs());
    //   else
    //     errs() << "_";
    //   errs() << "\n";
    // }
    // while(true);

    // merge
    cloneInstructions();
    fixOperends();
    runPostMergeCleanup();
    // parentFunc->print(errs());
    runPostOptimizations();

    if (!EnableFullPredication)
      runUnpredicationPass();

    // Erase any unwrapped `xor i1 %c, true` conditions that became dead AFTER
    // RAUW, original-block cleanup, and unpredication.
    SmallPtrSet<Instruction *, 8> SeenDead;
    for (WeakTrackingVH &VH : DeadUnwrappedConds) {
      if (auto *DeadI =
              dyn_cast_or_null<Instruction>(static_cast<Value *>(VH))) {
        if (SeenDead.insert(DeadI).second && DeadI->getParent() &&
            DeadI->use_empty())
          DeadI->eraseFromParent();
      }
    }
    DeadUnwrappedConds.clear();
  }
  if (!SandboxDryRun)
    NumMeldings++;
  // verify the function
  // assert(!verifyFunction(*MA.getParentFunction()) &&
  //        "function verification failed!");
  return true;
}

void RegionMelder::linearizeBb(BasicBlock *BB,
                               SmallVectorImpl<Value *> &LinearizedVals) {
  LinearizedVals.push_back(BB);
  for (Instruction &I : *BB) {
    LinearizedVals.push_back(&I);
  }
}

Instruction *RegionMelder::cloneInstruction(Instruction *OrigI,
                                            IRBuilder<> &Builder) {
  Instruction *NewI = OrigI->clone();

  BasicBlock *InsertAt = nullptr;
  // decide whta place to insert at
  if (LeftBbToMergedBb.find(OrigI->getParent()) != LeftBbToMergedBb.end())
    InsertAt = LeftBbToMergedBb[OrigI->getParent()];
  if (InsertAt == nullptr)
    InsertAt = RightBbToMergedBb[OrigI->getParent()];

  // insertion
  Builder.SetInsertPoint(InsertAt);
  Builder.Insert(NewI);

  return NewI;
}

void RegionMelder::runUnpredicationPass() {

  // In DDG mode, coalesce fragmented predication splits before mutating CFG:
  // 1) Merge consecutive same-side ranges separated only by same-side-only
  //    instructions (e.g., speculated GEPs feeding loads/stores on the same
  //    branch side) so a single EXEC-mask guard covers the whole block.
  // 2) Emit directly adjacent opposite-side ranges as a single 2-way if-else
  //    instead of two sequential 1-way branches on the same condition.
  if (B2BMeldingMode == CFMelderB2BMode::DDG && CoalesceRegionSplitsInDDG &&
      SplitRanges.size() > 1) {
    auto isSameSideOnly = [&](Instruction *I, bool Dir) -> bool {
      if (isa<PHINode>(I) || I->isTerminator())
        return false;
      if (Dir) {
        // True side (Left): must not come from Right or be a merged select
        if (MergedValuesToRightValues.count(I))
          return false;
        return MergedValuesToLeftValues.count(I) > 0;
      } else {
        // False side (Right): must not come from Left or be a merged select
        if (MergedValuesToLeftValues.count(I))
          return false;
        return MergedValuesToRightValues.count(I) > 0;
      }
    };

    SmallVector<InstrRange, 16> Coalesced;
    for (const auto &R : SplitRanges) {
      if (!Coalesced.empty()) {
        auto &Prev = Coalesced.back();
        if (Prev.splitToTrue() == R.splitToTrue() &&
            Prev.getEnd()->getParent() == R.getStart()->getParent()) {
          bool CanAbsorb = true;
          Instruction *Cur = Prev.getEnd()->getNextNode();
          while (Cur && Cur != R.getStart()) {
            if (!isSameSideOnly(Cur, Prev.splitToTrue())) {
              CanAbsorb = false;
              break;
            }
            Cur = Cur->getNextNode();
          }
          if (CanAbsorb && Cur == R.getStart()) {
            Prev = InstrRange(Prev.getStart(), R.getEnd(), Prev.splitToTrue());
            continue;
          }
        }
      }
      Coalesced.push_back(R);
    }
    SplitRanges.assign(Coalesced.begin(), Coalesced.end());
  }

  for (size_t Idx = 0; Idx < SplitRanges.size(); ++Idx) {
    auto &Range = SplitRanges[Idx];
    BasicBlock *BB = Range.getStart()->getParent();

    // Check if the next range is directly adjacent in the same BB on the
    // opposite side and has no data dependence on Range -> emit 1x 2-way split!
    if (B2BMeldingMode == CFMelderB2BMode::DDG && CoalesceRegionSplitsInDDG &&
        Idx + 1 < SplitRanges.size()) {
      auto &NextR = SplitRanges[Idx + 1];
      if (NextR.splitToTrue() != Range.splitToTrue() &&
          NextR.getStart()->getParent() == BB &&
          Range.getEnd()->getNextNode() == NextR.getStart()) {
        SmallPtrSet<Instruction *, 16> R1Set;
        for (Instruction *I = Range.getStart(); I; I = I->getNextNode()) {
          R1Set.insert(I);
          if (I == Range.getEnd())
            break;
        }
        bool Indep = true;
        for (Instruction *I = NextR.getStart(); I; I = I->getNextNode()) {
          for (Use &Op : I->operands()) {
            if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
              if (R1Set.count(OpI)) {
                Indep = false;
                break;
              }
            }
          }
          if (!Indep || I == NextR.getEnd())
            break;
        }
        if (Indep) {
          BasicBlock *Split1 = SplitBlock(BB, Range.getStart(), nullptr,
                                          nullptr, nullptr,
                                          "predication.split.1");
          BasicBlock *Split2 = SplitBlock(Split1, NextR.getStart(), nullptr,
                                          nullptr, nullptr,
                                          "predication.split.2");
          BasicBlock *TailBlock =
              SplitBlock(Split2, NextR.getEnd()->getNextNode(), nullptr,
                         nullptr, nullptr, "predication.tail");
          if (Profile && Profile->hasProfile()) {
            // TailBlock inherits BB's original terminator & count
            Profile->copyBBProfile(TailBlock, BB);
            double NBB = Profile->getBBCount(BB, 0.0);
            DARMBranchProf DivBP;
            double NL = NBB, NR = NBB, NBoth = NBB;
            if (Profile->getBranchProf(MA.getDivergentBlock(), DivBP)) {
              double Tot = DivBP.total();
              if (Tot > 0.0) {
                NL = NBB * (DivBP.nL() / Tot);
                NR = NBB * (DivBP.nR() / Tot);
                NBoth = NBB * (DivBP.Both / Tot);
              }
            }
            Profile->setBBCount(Split1, Range.splitToTrue() ? NL : NR);
            Profile->setBBCount(Split2, Range.splitToTrue() ? NR : NL);
            Profile->setBranchProf(BB, std::max(0.0, NL - NBoth),
                                   std::max(0.0, NR - NBoth), NBoth);
          }

          Instruction *OldBr = BB->getTerminator();
          BasicBlock *TrueT = Range.splitToTrue() ? Split1 : Split2;
          BasicBlock *FalseT = Range.splitToTrue() ? Split2 : Split1;
          Value *SplitCond = MA.getDivergentCondition();
          if (B2BMeldingMode == CFMelderB2BMode::DDG) {
            Value *OrigCond = SplitCond;
            if (DDGB2BMelder::stripNotCondition(SplitCond)) {
              std::swap(TrueT, FalseT);
              if (auto *OrigI = dyn_cast_or_null<Instruction>(OrigCond))
                DeadUnwrappedConds.push_back(OrigI);
            }
          }
          BranchInst *NewBr = BranchInst::Create(TrueT, FalseT, SplitCond, BB);
          OldBr->replaceAllUsesWith(NewBr);
          OldBr->eraseFromParent();

          // Bypass Split2 from Split1 directly to TailBlock
          cast<BranchInst>(Split1->getTerminator())->setSuccessor(0, TailBlock);

          auto materializeSplitPhis = [&](BasicBlock *DefBB,
                                          BasicBlock *OtherPred) {
            for (auto &I : *DefBB) {
              if (I.isTerminator())
                continue;
              SmallVector<Instruction *, 16> Users;
              for (User *U : I.users()) {
                if (auto *UI = dyn_cast<Instruction>(U)) {
                  if (UI->getParent() != DefBB)
                    Users.push_back(UI);
                }
              }
              if (!Users.empty()) {
                PHINode *NewPhi = PHINode::Create(
                    I.getType(), 2, "", TailBlock->getFirstNonPHI());
                NewPhi->addIncoming(&I, DefBB);
                NewPhi->addIncoming(UndefValue::get(NewPhi->getType()),
                                    OtherPred);
                for (Instruction *UI : Users)
                  UI->replaceUsesOfWith(&I, NewPhi);
              }
            }
          };
          materializeSplitPhis(Split1, Split2);
          materializeSplitPhis(Split2, Split1);

          ++Idx; // consumed NextR
          continue;
        }
      }
    }

    BasicBlock *SplitBb = SplitBlock(BB, Range.getStart(), nullptr, nullptr,
                                     nullptr, "predication.split");
    BasicBlock *TailBlock =
        SplitBlock(SplitBb, Range.getEnd()->getNextNode(), nullptr, nullptr,
                   nullptr, "predication.tail");
    if (Profile && Profile->hasProfile()) {
      Profile->copyBBProfile(TailBlock, BB);
      double NBB = Profile->getBBCount(BB, 0.0);
      DARMBranchProf DivBP;
      double NSide = NBB;
      if (Profile->getBranchProf(MA.getDivergentBlock(), DivBP)) {
        double Tot = DivBP.total();
        if (Tot > 0.0)
          NSide = NBB * ((Range.splitToTrue() ? DivBP.nL() : DivBP.nR()) / Tot);
      }
      Profile->setBBCount(SplitBb, NSide);
      double NSkip = std::max(0.0, NBB - NSide);
      double Both = std::min(NSide, NSkip);
      if (Range.splitToTrue())
        Profile->setBranchProf(BB, std::max(0.0, NSide - Both),
                               std::max(0.0, NSkip - Both), Both);
      else
        Profile->setBranchProf(BB, std::max(0.0, NSkip - Both),
                               std::max(0.0, NSide - Both), Both);
    }
    // now only execute the splitBlock conditionally
    Instruction *OldBr = BB->getTerminator();
    BasicBlock *TrueTarget = nullptr;
    BasicBlock *FalseTarget = nullptr;
    if (Range.splitToTrue()) {
      TrueTarget = SplitBb;
      FalseTarget = TailBlock;
    } else {
      TrueTarget = TailBlock;
      FalseTarget = SplitBb;
    }
    Value *SplitCond = MA.getDivergentCondition();
    if (B2BMeldingMode == CFMelderB2BMode::DDG) {
      Value *OrigCond = SplitCond;
      if (DDGB2BMelder::stripNotCondition(SplitCond)) {
        std::swap(TrueTarget, FalseTarget);
        if (auto *OrigI = dyn_cast_or_null<Instruction>(OrigCond))
          DeadUnwrappedConds.push_back(OrigI);
      }
    }
    BranchInst *NewBr =
        BranchInst::Create(TrueTarget, FalseTarget, SplitCond, BB);
    OldBr->replaceAllUsesWith(NewBr);
    OldBr->eraseFromParent();

    // add phi node where necessary

    for (auto &I : *SplitBb) {
      SmallVector<Instruction *, 32> Users;
      PHINode *NewPhi = nullptr;
      for (auto It = I.user_begin(); It != I.user_end(); ++It) {
        Instruction *User = dyn_cast<Instruction>(*It);
        if (User->getParent() != SplitBb) {
          Users.push_back(User);
        }
      }

      if (!Users.empty()) {
        NewPhi =
            PHINode::Create(I.getType(), 2, "", TailBlock->getFirstNonPHI());
        NewPhi->addIncoming(&I, SplitBb);
        NewPhi->addIncoming(UndefValue::get(NewPhi->getType()), BB);
        for (auto User : Users) {
          User->replaceUsesOfWith(&I, NewPhi);
        }
      }
    }
  }
}

void RegionMelder::updateSplitRangeMap(bool Direction, Instruction *I) {
  InstrRange Range(I, I, Direction);
  if (!SplitRanges.empty() && SplitRanges.back().canExtendUsing(Range)) {
    InstrRange Prev = SplitRanges.pop_back_val();
    SplitRanges.push_back(Prev.extendUsing(Range));
  } else {
    SplitRanges.push_back(Range);
  }
}

bool RegionMelder::isExitBlockSafeToMerge(BasicBlock *Exit, BasicBlock *Entry) {
  Region *R = MA.getRI()->getRegionFor(Entry);

  for (auto It = pred_begin(Exit); It != pred_end(Exit); ++It) {
    if (!R->contains(*It)) {
      // errs() << "not safe to merge\n";
      // (*it)->print(errs());
      return false;
    }
  }
  return true;
}

BasicBlock *RegionMelder::simplifyRegion(BasicBlock *Exit, BasicBlock *Entry) {
  // only applies for region merges (not needed for bb merges)
  // if the exit block of the region (to be merged) has preds from outside that
  // region create a new exit block and add an edge from new to old exit

  // create a new exit block
  Function *ParentFunc = MA.getParentFunction();
  BasicBlock *NewExit = BasicBlock::Create(ParentFunc->getContext(), "new.exit",
                                           ParentFunc, Exit);
  if (Profile && Profile->hasProfile())
    Profile->setBBCount(NewExit, Profile->getBBCount(Entry, 0.0));
  // add a jump from new exit to old exit
  BranchInst::Create(Exit, NewExit);
  Region *MergedR = MA.getRI()->getRegionFor(Entry);

  // move relavant phi nodes from old exit to new exit
  SmallVector<BasicBlock *, 4> IncomingBlocksToDelete;
  for (auto &Phi : Exit->phis()) {

    IncomingBlocksToDelete.clear();
    // create a new phi in new exit block
    PHINode *NewPhi =
        PHINode::Create(Phi.getType(), 1, "moved.phi", &*NewExit->begin());
    for (unsigned I = 0; I < Phi.getNumIncomingValues(); ++I) {
      Value *IncomingV = Phi.getIncomingValue(I);
      BasicBlock *IncomingB = Phi.getIncomingBlock(I);
      // incomingB->print(errs());

      if (MergedR->contains(IncomingB)) {
        NewPhi->addIncoming(IncomingV, IncomingB);
        IncomingBlocksToDelete.push_back(IncomingB);
      }
    }
    Phi.addIncoming(NewPhi, NewExit);
    // remove incoming values from within region for the old exit
    for (auto BB : IncomingBlocksToDelete) {
      Phi.removeIncomingValue(BB);
    }
  }

  // unlink the old exit from the region and link new exit block to region
  SmallVector<BasicBlock *, 4> PredsWithinRegion;
  for (auto It = pred_begin(Exit); It != pred_end(Exit); ++It) {
    BasicBlock *Pred = *It;
    // TODO : self loops?
    if (MergedR->contains(Pred))
      PredsWithinRegion.push_back(Pred);
  }

  for (BasicBlock *Pred : PredsWithinRegion) {
    Pred->getTerminator()->replaceSuccessorWith(Exit, NewExit);
  }

  return NewExit;
}

bool RegionMelder::isInsideMeldedRegion(BasicBlock *BB, BasicBlock *Entry,
                                        BasicBlock *Exit) {
  // melded region is a single BB
  if (!Exit) {
    return BB == Entry;
  }
  // melded region has mutiple BBs
  return (MA.getDT()->dominates(Entry, BB) && MA.getPDT()->dominates(Exit, BB));
}

void RegionMelder::mergeOutsideDefsAtEntry() {

  SmallVector<BasicBlock *, 16> LeftEntryPreds, RightEntryPreds;

  auto CreateUnifyingBB = [&]() {
    BasicBlock *UnifyBB =
        BasicBlock::Create(MA.getParentFunction()->getContext(), "unify.bb",
                           MA.getParentFunction(), EntryBlockL);
    if (Profile && Profile->hasProfile()) {
      DARMPairCounts UC = Profile->getPairCounts(
          MA.getDivergentBlock(), EntryBlockL, EntryBlockR, /*IsB2B=*/false);
      Profile->recordMergedBlock(UnifyBB, EntryBlockL, EntryBlockR, UC.NMerged);
      Profile->setBranchProf(UnifyBB, std::max(0.0, UC.NL - UC.NBoth),
                             std::max(0.0, UC.NR - UC.NBoth), UC.NBoth);
    }
    BranchInst::Create(UnifyBB, UnifyBB, MA.getDivergentCondition(), UnifyBB);

    for (auto &PHI : EntryBlockL->phis()) {
      // add a new phi in unifying block
      PHINode *MovedPHI =
          PHINode::Create(PHI.getType(), 1, "moved.phi", &*UnifyBB->begin() );
      for (unsigned int I = 0; I < PHI.getNumIncomingValues(); ++I) {
        if (!isInsideMeldedRegion(PHI.getIncomingBlock(I), EntryBlockL,
                                  ExitBlockL)) {
          MovedPHI->addIncoming(PHI.getIncomingValue(I),
                                PHI.getIncomingBlock(I));
          PHI.setIncomingBlock(I, UnifyBB);
          PHI.setIncomingValue(I, MovedPHI);
        }
      }
    }

    for (auto &PHI : EntryBlockR->phis()) {
      // add a new phi in unifying block
      PHINode *MovedPHI =
          PHINode::Create(PHI.getType(), 1, "moved.phi", &*UnifyBB->begin());
      for (unsigned int I = 0; I < PHI.getNumIncomingValues(); ++I) {
        if (!isInsideMeldedRegion(PHI.getIncomingBlock(I), EntryBlockR,
                                  ExitBlockR)) {
          MovedPHI->addIncoming(PHI.getIncomingValue(I),
                                PHI.getIncomingBlock(I));
          PHI.setIncomingBlock(I, UnifyBB);
          PHI.setIncomingValue(I, MovedPHI);
        }
      }
    }

    // find the predecessors of left and right entries
    for (auto *LeftPred :
         make_range(pred_begin(EntryBlockL), pred_end(EntryBlockL))) {
      if (!isInsideMeldedRegion(LeftPred, EntryBlockL, ExitBlockL)){
        LeftEntryPreds.push_back(LeftPred);
      }
    }

    for (auto *RightPred :
         make_range(pred_begin(EntryBlockR), pred_end(EntryBlockR))) {
      if (!isInsideMeldedRegion(RightPred, EntryBlockR, ExitBlockR)){
        RightEntryPreds.push_back(RightPred);
      }
    }

    // add missing preds in phi nodes of unifybb
    for (auto &PHI : UnifyBB->phis()) {
      for (auto &Pred : LeftEntryPreds) {
        if (PHI.getBasicBlockIndex(Pred) == -1) {
          PHI.addIncoming(llvm::UndefValue::get(PHI.getType()), Pred);
        }
      }
      for (auto &Pred : RightEntryPreds) {
        if (PHI.getBasicBlockIndex(Pred) == -1) {
          PHI.addIncoming(llvm::UndefValue::get(PHI.getType()), Pred);
        }
      }
    }

    // set the branches correctly
    for (auto &LeftPred : LeftEntryPreds) {
      LeftPred->getTerminator()->replaceSuccessorWith(EntryBlockL, UnifyBB);
    }
    for (auto &RightPred : RightEntryPreds) {
      RightPred->getTerminator()->replaceSuccessorWith(EntryBlockR, UnifyBB);
    }

    UnifyBB->getTerminator()->setSuccessor(0, EntryBlockL);
    UnifyBB->getTerminator()->setSuccessor(1, EntryBlockR);

    return UnifyBB;
  };

  // create a unifiying basic block
  BasicBlock *UnifyingBB = CreateUnifyingBB();

  // recompute control-flow analyses
  MA.recomputeControlFlowAnalyses();

  // check if there are any def-use chains that are broken
  for (auto &BB : *MA.getParentFunction()) {
    // only need to check basic blocks detween top entry and unify BB
    if (MA.getDT()->dominates(MA.getDivergentBlock(), &BB) &&
        MA.getPDT()->dominates(UnifyingBB, &BB)) {
      // iterate over all users and check for broken def-uses
      for (auto &Def : make_range(BB.begin(), BB.end())) {
        SmallVector<Instruction *, 32> BrokenUsers;
        for (auto &Use : make_range(Def.use_begin(), Def.use_end())) {
          Instruction *User = dyn_cast<Instruction>(Use.getUser());
          // User->print(errs()); errs() << "\n";
          if (!MA.getDT()->dominates(&Def, Use)) {

            BrokenUsers.push_back(User);
          }
        }
        PHINode *NewUnifyingPHI = nullptr;
        for (Instruction *BrokenUser : BrokenUsers) {
          // errs() << "borken user\n";
          // add a new phi node in the unifying block
          if (!NewUnifyingPHI) {
            NewUnifyingPHI = PHINode::Create(Def.getType(), 0, "unify.phi",
                                              &*UnifyingBB->begin());

            BasicBlock *TopLeftSucc =
                MA.getDivergentBlock()->getTerminator()->getSuccessor(0);
            // which path the def is in?
            bool DefInLeft = MA.getDT()->dominates(TopLeftSucc, Def.getParent());

            // add incoming values for phi
            if (DefInLeft) {
              for (auto &LeftPred : LeftEntryPreds) {
                NewUnifyingPHI->addIncoming(&Def, LeftPred);
              }
              for (auto &RightPred : RightEntryPreds) {
                NewUnifyingPHI->addIncoming(
                    llvm::UndefValue::get(NewUnifyingPHI->getType()), RightPred);
              }
            } else {
              for (auto &LeftPred : LeftEntryPreds) {
                NewUnifyingPHI->addIncoming(
                    llvm::UndefValue::get(NewUnifyingPHI->getType()), LeftPred);
              }
              for (auto &RightPred : RightEntryPreds) {
                NewUnifyingPHI->addIncoming(&Def, RightPred);
              }
            }
          }
          BrokenUser->replaceUsesOfWith(&Def, NewUnifyingPHI);
        }
      }
    }
  }
}

void RegionMelder::updateMapping(BasicBlock *NewBb, BasicBlock *OldBb,
                                 bool IsLeft) {
  auto It = CurrMapping.begin();
  bool Found = false;
  for (; It != CurrMapping.end(); ++It) {
    if (IsLeft) {
      if (It->first == OldBb) {

        Found = true;
        break;
      }
    } else {
      if (It->second == OldBb) {
        Found = true;
        break;
      }
    }
  }
  assert(Found && "Old exit not found in the mapping!");
  CurrMapping.erase(It);
  if (IsLeft) {
    CurrMapping.insert(
        std::pair<BasicBlock *, BasicBlock *>(NewBb, ExitBlockR));
  } else {
    CurrMapping.insert(
        std::pair<BasicBlock *, BasicBlock *>(ExitBlockL, NewBb));
  }
}

void RegionMelder::runPreMergePasses(bool RegionAlreadySimplified) {

  // check if exit blocks need to be isolated
  if (ExitBlockL) {
    if (!RegionAlreadySimplified) {
      DEBUG << "Left exit not safe to merge\n";
      BasicBlock *OldExitLeft = ExitBlockL;
      ExitBlockL = simplifyRegion(ExitBlockL, EntryBlockL);
      // update the mapping
      updateMapping(ExitBlockL, OldExitLeft, true);
      MA.recomputeControlFlowAnalyses();
    }
  }

  if (ExitBlockR) {
    if (!RegionAlreadySimplified) {
      DEBUG << "Right exit not safe to merge\n";
      BasicBlock *OldExitRight = ExitBlockR;
      ExitBlockR = simplifyRegion(ExitBlockR, EntryBlockR);
      // update the mapping
      updateMapping(ExitBlockR, OldExitRight, false);
      MA.recomputeControlFlowAnalyses();
    }
  }

  mergeOutsideDefsAtEntry();
}

void RegionMelder::runPostOptimizations() {

  INFO << "Running post-merge optimizations\n";

  // check for phi nodes with identical incoming value, block pairs
  // and fold them
  for (auto &BB : *MA.getParentFunction()) {
    for (PHINode &Phi : BB.phis()) {
      bool Changed = false;
      do {
        Changed = false;
        for (unsigned I = 0; I < Phi.getNumIncomingValues(); I++) {
          for (unsigned J = I + 1; J < Phi.getNumIncomingValues(); J++) {
            if (Phi.getIncomingBlock(I) == Phi.getIncomingBlock(J) &&
                Phi.getIncomingValue(I) == Phi.getIncomingValue(J)) {
              Phi.removeIncomingValue(J);
              Changed = true;
              break;
            }
          }
          if(Changed) { break;}
        }
      } while (Changed);
    }
  }

  // remove phi nodes with one incoming value
  SmallVector<PHINode *, 8> PNToDelete;
  for (auto &BB : *MA.getParentFunction()) {
    for (auto &Phi : BB.phis()) {
      if (Phi.getNumIncomingValues() == 1)
        PNToDelete.push_back(&Phi);
    }
  }

  for (PHINode *PN : PNToDelete) {
    DEBUG << "Erasing phi node\n";
    // PN->print(DEBUG);
    // DEBUG << "\n";
    PN->replaceAllUsesWith(PN->getIncomingValue(0));
    PN->eraseFromParent();
  }

  // check for conditional branches with same target and fold them
  for (auto &BB : *MA.getParentFunction()) {
    if (BranchInst *BI = dyn_cast<BranchInst>(BB.getTerminator())) {
      if (BI->getNumSuccessors() == 2 &&
          BI->getSuccessor(0) == BI->getSuccessor(1)) {
        DEBUG << "Converting conditional branch to unconditional\n";
        IRBuilder<> Builder(BI);
        // BasicBlock *singleDest = BI->getSuccessor(0);
        // singleDest->removePredecessor(BI->getParent());
        Builder.CreateBr(BI->getSuccessor(0));
        BI->eraseFromParent();
      }
    }
  }
}
