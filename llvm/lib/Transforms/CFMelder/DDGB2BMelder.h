#ifndef LLVM_LIB_TRANSFORMS_DDG_B2B_MELDER_H
#define LLVM_LIB_TRANSFORMS_DDG_B2B_MELDER_H

#include "DARMCostModel.h"
#include "FullILPSolver.h"
#include "SeqAlignmentUtils.h"
#include <map>
#include <string>
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/DivergenceAnalysis.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instruction.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/raw_ostream.h"

namespace llvm {

extern cl::opt<bool> SkipUniformBranchInDDG;

/// Detailed breakdown of GPU NetGain for a B2B merge plan.
/// All quantities are normalized to 1.0 = one 32-bit VALU throughput unit.
struct B2BCostBreakdown {
  double DivBenefit = 0.0;      // Saved divergent execution (measured ISA W)
  double SelectCost = 0.0;      // Cost of v_cndmask / select instructions added
  double GuardSegmentCost = 0.0; // Generated guards in dynamic wavefront units
  double SplitCostDelta = 0.0;  // Net CFG split cost vs original 1x 2-way split
  double SpecCost = 0.0;        // Resource cost of speculated pure I-G insts
  int PeakVGPROrig = 0;         // Block-local peak VGPR before merge
  int PeakVGPRNew = 0;          // Block-local peak VGPR after merge
  unsigned NumMerged = 0;
  unsigned NumSpecL = 0;
  unsigned NumSpecR = 0;
  unsigned NumBranch1Way = 0;
  unsigned NumBranch2Way = 0;
  unsigned NumSelects = 0;
  unsigned NumCommutativeSwaps = 0;
  bool IsCanonicalDiamond = false;
  double NMergedCount = 1.0;       // Dynamic wavefront count of merged block
  double OuterBranchCredit = 0.0;  // Eliminated outer branch dynamic cost
  double GuardedSpecSaving = 0.0;  // Spec cost saved by ops placed in BRANCH

  DARMCostTerms toCostTerms() const {
    DARMCostTerms T;
    T.MergedBenefit = DivBenefit;
    T.SpecCost = SpecCost;
    T.SelectCost = SelectCost;
    T.GuardSegmentCost = GuardSegmentCost;
    T.EliminatedBranchCredit = IsCanonicalDiamond ? OuterBranchCredit : 0.0;
    return T;
  }

  double getNetGain() const {
    return getDARMCostModel().evaluate(toCostTerms());
  }

};

/// A single step produced by the dual-ready-queue DDG scheduler.
struct B2BStep {
  enum Kind {
    MERGE,       // Both L and R emitted as one shared instruction
    SPECULATE_L, // Pure lightweight L inst emitted unconditionally in shared BB
    SPECULATE_R, // Pure lightweight R inst emitted unconditionally in shared BB
    BRANCH_L,    // Side-effecting/heavy L inst isolated in conditional block
    BRANCH_R     // Side-effecting/heavy R inst isolated in conditional block
  };

  Kind StepKind;
  Instruction *LeftI = nullptr;
  Instruction *RightI = nullptr;
  bool SwapRightOperands = false;
};

/// Coalesced emission segment for 3-state IR CodeGen.
struct B2BSegment {
  bool IsBranch = false;
  bool IsHeavySpecGuard = false;
  // Used when !IsBranch (MERGE, SPECULATE_L, SPECULATE_R)
  SmallVector<B2BStep, 16> SharedSteps;
  // Used when IsBranch: emitted as a single 2-way if-then-else or 1-way if
  SmallVector<Instruction *, 8> BranchLeftInsts;
  SmallVector<Instruction *, 8> BranchRightInsts;
};

/// Complete plan-then-commit artifact for merging two basic blocks.
struct B2BPlan {
  BasicBlock *LeftBB = nullptr;
  BasicBlock *RightBB = nullptr;
  BasicBlock *DivergentBB = nullptr;
  BasicBlock *MergeBB = nullptr;
  Value *DivergentCond = nullptr;
  bool IsCanonicalDiamond = false;

  SmallVector<B2BStep, 32> Steps;
  SmallVector<B2BSegment, 8> Segments;
  B2BCostBreakdown Cost;

  bool isProfitable() const;
};

/// Per-runImpl mutable state (function-level ILP LP-iteration budget and
/// structural ILP result cache), passed explicitly instead of static/TLS globals.
struct DDGPassState {
  int64_t FnILPLpItersUsed = 0;
  std::map<std::string, darm_stage1::FullILPResult> ILPCache;
  std::map<std::string, darm_stage1::FullILPResult> PrefetchCache;
  SmallPtrSet<const BasicBlock *, 16> FreshDivergentBBs;
  void markFreshDivergentBlock(const BasicBlock *BB) {
    if (BB)
      FreshDivergentBBs.insert(BB);
  }
  void unmarkFreshDivergentBlock(const BasicBlock *BB) {
    FreshDivergentBBs.erase(BB);
  }
};

/// DDG-based Basic-Block-to-Basic-Block melder tailored for AMDGPU / ROCm.
class DDGB2BMelder {
public:
  DDGB2BMelder(const GPUDivergenceAnalysis *GPUDA, AAResults *AA,
               DDGPassState *PassState = nullptr);

  /// Strict GPU-safe instruction compatibility check (GEP struct indices,
  /// address spaces, intrinsic immarg, convergent ops, etc.).
  static bool canMatchInstructions(Instruction *L, Instruction *R);

  /// Drop poison-generating flags (including nnan/ninf on FPMathOperators)
  /// and unknown non-debug metadata when speculating/hoisting an instruction.
  static void sanitizeSpeculatedInst(Instruction *I);

  /// Pure soundness check: returns true iff I can be executed unconditionally
  /// on inactive lanes without causing UB, traps, memory access, or convergent
  /// violations (independent of speculation cost threshold).
  static bool isSafeToSpeculateUnconditionally(const Instruction *I);

  /// Intersect IR flags, alignments, tail-call kinds, and metadata safely
  /// after cloning U to represent the merged instruction of (U, V).
  static void finalizeMergedInst(Instruction *NewI, Instruction *U,
                                 Instruction *V);

  /// Whether two basic blocks form a canonical diamond:
  /// DivergentBB -> {LeftBB, RightBB} -> MergeBB, single predecessors, no
  /// internal PHIs in LeftBB/RightBB.
  static bool isCanonicalDiamond(BasicBlock *DivergentBB, BasicBlock *LeftBB,
                                 BasicBlock *RightBB, BasicBlock *&OutMergeBB);

  /// Plan a B2B merge without mutating any IR (Plan-then-Commit).
  /// When ExplicitMergeBB is provided MergeBB PHIs
  /// are accounted for and one eliminated divergent branch is credited even
  /// when DivergentBB is part of a multi-way dispatch tree.
  B2BPlan planBlockPair(BasicBlock *LeftBB, BasicBlock *RightBB,
                        BasicBlock *DivergentBB, Value *DivergentCond,
                        BasicBlock *ExplicitMergeBB = nullptr,
                        unsigned NestedDepthL = 0,
                        unsigned NestedDepthR = 0,
                        bool AllowUnprofitablePlan = false);

  /// Fast mathematically admissible upper bound on B2B `DivBenefit` for exact
  /// branch-and-bound pruning during B2R Match-block enumeration (never prunes
  /// a candidate whose true ILP objective could beat BestGain).
  double estimateBlockPairBenefitUpperBound(BasicBlock *LeftBB,
                                            BasicBlock *RightBB) const;

  /// Tight O(|L|+|R|) mathematically admissible upper bound on B2B `NetGain`
  /// given dynamic wavefront pair counts (accounts for NBoth * MaxDivBen,
  /// OuterBrCredit, provable minimum Guard+Speculation cost across {0,L,R,LR}
  /// guard configurations, and mandatory external Exit-PHI selects).
  /// Provably >= true optimal ILP/Stage-2 NetGain for every feasible schedule.
  double estimateBlockPairNetGainUpperBound(BasicBlock *LeftBB,
                                            BasicBlock *RightBB,
                                            bool IsCanonicalDiamond,
                                            BasicBlock *MergeBB,
                                            double OuterBrCredit) const;

  /// Emit ultra-clean 3-state IR directly for a canonical diamond plan.
  /// Returns true if IR was transformed.
  bool emitCanonicalDiamond(const B2BPlan &Plan);

  /// Convert a DDG plan into an AlignedSeq<Value *> so RegionMelder can also
  /// leverage DDG alignment for basic blocks inside multi-block regions.
  AlignedSeq<Value *> toAlignedSeq(const B2BPlan &Plan) const;

  /// Helper used by RegionMelder in DDG mode to check if an unmatched inst
  /// can stay in the shared block (speculated) instead of splitting CFG.
  bool shouldSpeculateUnmatched(Instruction *I) const;

  /// Query the normalized AMDGPU divergence-saving benefit of an instruction.
  double getInstructionBenefit(const Instruction *I) const;

  /// Estimate 32-bit VGPR slots consumed by a value type (0 for void/i1).
  static int getVGPRSlots(Type *Ty, const DataLayout &DL);

  /// Unwrap any `xor i1 %c, true` (logical NOT) chain on Cond.
  /// Returns true if an odd number of negations were stripped (caller must
  /// swap True/False operands or branch targets).
  static bool stripNotCondition(Value *&Cond);

  using CleanSelectCache =
      DenseMap<std::pair<Value *, std::pair<Value *, Value *>>, Value *>;

  /// Emit a canonicalized select: unwraps negated conditions (swapping arms so
  /// `select (xor c, true), a, b` becomes `select c, b, a`), folds constants,
  /// identities, undefs, redundant nested selects, and trivial i1 selects.
  static Value *createCleanSelect(Value *Cond, Value *TrueV, Value *FalseV,
                                  IRBuilder<> &Builder,
                                  const Twine &Name = "b2b.sel",
                                  CleanSelectCache *SelectCache = nullptr);

  /// Emit a canonicalized conditional branch: unwraps negated conditions
  /// (swapping TrueBB/FalseBB) and folds constant conditions.
  static BranchInst *createCleanCondBranch(Value *Cond, BasicBlock *TrueBB,
                                           BasicBlock *FalseBB,
                                           BasicBlock *InsertAtEnd);

  void setSilentDryRun() { SilentDryRun = true; }
  const SmallPtrSetImpl<const BasicBlock *> &getFreshDivergentBBs() const {
    return FreshDivergentBBs;
  }
  bool canSafelySpeculate(const Instruction *I) const;

private:
  const GPUDivergenceAnalysis *GPUDA;
  AAResults *AA;
  DDGPassState *PassState = nullptr;
  bool SilentDryRun = false;
  SmallPtrSet<const BasicBlock *, 16> FreshDivergentBBs;
};


/// Self-contained read-only Stage-1 solver job for deterministic parallel prefetch.
struct Stage1BatchJob {
  std::string CacheKey;
  darm_stage1::Stage1Instance Inst;
  unsigned CompatPairCount = 0;
  darm_stage1::FullILPConfig Cfg;
  bool UseILP = true;
};

/// Collect a read-only Stage-1 job for a single-BB canonical pair (no IR mutation).
/// Returns false if already cached, empty, or trivial.
bool collectB2BStage1Job(
    BasicBlock *LeftBB, BasicBlock *RightBB, BasicBlock *DivergentBB,
    BasicBlock *MergeBB, const GPUDivergenceAnalysis *DA, AAResults *AA,
    const LoopInfo *LI, DDGPassState *PassState, Stage1BatchJob &OutJob,
    bool AllowUnprofitablePlan = false);

/// Solve a batch of unique uncached Stage-1 jobs in parallel (each HiGHS instance
/// strictly threads=1) and commit results into PassState->ILPCache in deterministic order.
unsigned getParallelJobs();
void prefetchB2BStage1Jobs(std::vector<Stage1BatchJob> &Jobs,
                           DDGPassState *PassState);

} // namespace llvm

#endif
