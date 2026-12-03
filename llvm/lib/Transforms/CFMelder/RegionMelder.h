#ifndef LLVM_LIB_TRANSFORMS_REGION_MELDER_H
#define LLVM_LIB_TRANSFORMS_REGION_MELDER_H

#include "DDGB2BMelder.h"
#include "RegionAnalyzer.h"
#include "InstructionMatch.h"
#include "SmithWaterman.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/ValueMap.h"
#include "llvm/TableGen/Record.h"

namespace llvm {


// simple scoring function for intruction alignment
struct InstrMeldingProfitabilityModel : public ScoringFunction<Value *> {
public:
  int operator()(Value *V1, Value *V2) override {


    if (!InstructionMatch::match(V1, V2))
      return 0;

    int SavedCycles = 0;
    if (isa<Instruction>(V1)) {
      Instruction *I1 = dyn_cast<Instruction>(V1);
      SavedCycles = InstructionMatch::getInstructionCost(I1);
    }
    else if (isa<BasicBlock>(V1)) {
      SavedCycles = 3;
    }

    return SavedCycles;
  }
  int gap(int K) override { return 2; }
};

class RegionMelder {
private:
  RegionAnalyzer &MA;
  const TargetTransformInfo *TTI = nullptr;
  const GPUDivergenceAnalysis *GPUDA = nullptr;
  AAResults *AA = nullptr;
  const LoopInfo *LI = nullptr;
  DARMProfileInfo *Profile = nullptr;
  bool SandboxDryRun = false;
  bool AllowNegativeGain = false;
  std::string HashFnNameOverride;

  // Select CSE cache (keyed by (MergedBB, Cond, TrueV, FalseV)), commutative
  // operand-swap map, branch-flip set, and expanded-reachable B2R blocks (DDG)
  using RegionSelectKey =
      std::pair<BasicBlock *,
                std::pair<Value *, std::pair<Value *, Value *>>>;
  DenseMap<RegionSelectKey, Value *> SelectCache;
  DenseMap<Instruction *, bool> SwapRightOperandsMap;
  DenseSet<BasicBlock *> FlippedLeftBranches;
  SmallPtrSet<BasicBlock *, 16> ActiveReplicatedOrigBBs;
  SmallPtrSet<const Instruction *, 32> PredicatedRMWInsts;

  // entry and exits of currently merging regions
  // if single BB, exit is null
  BasicBlock *EntryBlockL{nullptr}, *EntryBlockR{nullptr};
  BasicBlock *ExitBlockL{nullptr}, *ExitBlockR{nullptr};
  DenseMap<BasicBlock *, BasicBlock *> CurrMapping;

  AlignedSeq<Value *> RegionInstrAlignement;
  using ValueToValueMapTy = ValueMap<const Value *, WeakTrackingVH>;

  // value maps
  ValueToValueMapTy MergedValuesToLeftValues;
  ValueToValueMapTy MergedValuesToRightValues;
  ValueToValueMapTy OrigToMergedValues;

  // label map
  DenseMap<BasicBlock *, BasicBlock *> LeftBbToMergedBb;
  DenseMap<BasicBlock *, BasicBlock *> RightBbToMergedBb;

  // merged instructions
  SmallVector<Instruction *, 0> MergedInstructions;
  SmallVector<BasicBlock *, 0> MergedBBs;
  SmallVector<WeakTrackingVH, 8> DeadUnwrappedConds;

  // un-predication
  struct InstrRange {
  private:
    Instruction *StartI, *EndI;
    bool Direction;

  public:
    InstrRange(Instruction *Start, Instruction *End, bool Dir)
        : StartI(Start), EndI(End), Direction(Dir) {}
    Instruction *getStart() const { return StartI; }
    Instruction *getEnd() const { return EndI; }
    bool splitToTrue() const { return Direction; }
    bool splitToFalse() const { return !Direction; }
    friend raw_ostream &operator<<(raw_ostream &OS, const InstrRange &Range) {
      OS << "start : ";
      Range.getStart()->print(OS);
      OS << ", end : ";
      Range.getEnd()->print(OS);
      OS << ", direction : " << (Range.splitToTrue() ? "T" : "F");
      return OS;
    }

    bool canExtendUsing(const InstrRange &Other) {
      return Other.getStart()->getPrevNode() == EndI &&
             Other.splitToTrue() == splitToTrue();
    }
    InstrRange extendUsing(const InstrRange &Other) {
      assert(canExtendUsing(Other) &&
             "this range can not be extended with provided range !");
      return InstrRange(StartI, Other.getEnd(), splitToTrue());
    }
  };

  SmallVector<InstrRange, 16> SplitRanges;

  AlignedSeq<Value *> getAlignmentOfBlocks(BasicBlock *LeftBb,
                                           BasicBlock *RightBb);
  void computeRegionSeqAlignment(DenseMap<BasicBlock *, BasicBlock *> BbMap);
  void linearizeBb(BasicBlock *BB, SmallVectorImpl<Value *> &LinearizedVals);
  void cloneInstructions();
  void fixOperends();
  void runPostMergeCleanup();
  void setOperends(Instruction *LeftI, Instruction *RightI,
                   Instruction *MergedI);
  void setOperendsForBr(BranchInst *LeftBr, BranchInst *RightBr,
                        BranchInst *MergedBr);
  void splitExitTerminators(Instruction *LeftTerm, Instruction *RightTerm,
                            Instruction *MergedTerm);
  Instruction *cloneInstruction(Instruction *OrigI, IRBuilder<> &Builder);
  void fixPhiNode(PHINode *Orig);
  void runPostOptimizations();
  void setOprendsForNonMatchingStore(StoreInst *SI, bool IsLeft);
  void runPreMergePasses(bool RegionAlreadySimplified);
  void mergeOutsideDefsAtEntry();

  // makes the region SESE, after simplification exit block of the region
  // is connected to rest of the CFG with only one edge
  BasicBlock *simplifyRegion(BasicBlock *Exit, BasicBlock *Entry);
  
  bool isExitBlockSafeToMerge(BasicBlock *Exit, BasicBlock *Entry);
  void updateMapping(BasicBlock *NewBb, BasicBlock *OldBb, bool IsLeft);

  void runUnpredicationPass();
  void updateSplitRangeMap(bool Direction, Instruction *I);

  bool isInsideMeldedRegion(BasicBlock *BB, BasicBlock* Entry, BasicBlock* Exit);

  // finds the region whose entry block post dominates the path entry block
  Region* getRegionToReplicate(BasicBlock * MatchedBlock, BasicBlock* PathEntry);

  // Single shared GPU NetGain evaluator & profitability gate for B2B/R2R/B2R.
  // Called by both evaluateMergeGain() (silent dry-run) and merge() (commit).
  bool evaluateMergeGainImpl(unsigned Index, double &OutGain,
                             bool SilentDryRun, struct B2BPlan *OutB2BPlan,
                             double *OutOuterCredit = nullptr,
                             const char **OutKind = nullptr);

public:
  RegionMelder(RegionAnalyzer &MA, const TargetTransformInfo *TTI = nullptr,
               const GPUDivergenceAnalysis *GPUDA = nullptr,
               AAResults *AA = nullptr, const LoopInfo *LI = nullptr,
               DARMProfileInfo *Profile = nullptr)
      : MA(MA), TTI(TTI), GPUDA(GPUDA), AA(AA), LI(LI), Profile(Profile) {}
  void setProfile(DARMProfileInfo *P) { Profile = P; }
  // Enable silent sandbox mode (suppresses audit logs, JSON dumps, and stats;
  // OrigFnName keeps ILP plan hash lookups identical on cloned functions).
  void setSandboxDryRun(bool S, StringRef OrigFnName = "") {
    SandboxDryRun = S;
    HashFnNameOverride = OrigFnName.str();
  }
  // When true (used by RegionGroupingDP for multi-arm interval ⊕ steps whose
  // outer dispatch credit is accounted for globally in Disp), accept the best
  // valid merge even if NetGain <= 0.
  void setAllowNegativeGain(bool A) { AllowNegativeGain = A; }
  // Dry-run GPU NetGain evaluation for I'th region pair (side-effect-free).
  // Returns true iff profitable (or valid when AllowNegativeGain is set) and
  // writes NetGain to OutGain (plus optional OutOuterCredit and OutKind).
  bool evaluateMergeGain(unsigned Index, double &OutGain,
                         double *OutOuterCredit = nullptr,
                         const char **OutKind = nullptr);
  // meld I'th region pair; returns true if IR was modified
  bool merge(unsigned Index);

};

} // namespace llvm


#endif