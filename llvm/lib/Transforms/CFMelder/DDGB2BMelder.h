#ifndef LLVM_LIB_TRANSFORMS_DDG_B2B_MELDER_H
#define LLVM_LIB_TRANSFORMS_DDG_B2B_MELDER_H

#include "DARMCostModel.h"
#include "DARMProfile.h"
#include "SeqAlignmentUtils.h"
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

enum class CFMelderB2BMode {
  SW,  // Original DARM Smith-Waterman sequence alignment
  DDG  // DDG-based co-scheduling + GPU NetGain cost model + 3-state CodeGen
};

extern cl::opt<CFMelderB2BMode> B2BMeldingMode;
extern cl::opt<bool> SkipUniformBranchInDDG;
extern cl::opt<bool> DumpB2BPlan;

/// Detailed breakdown of GPU NetGain for a B2B merge plan.
/// All quantities are normalized to 1.0 = one 32-bit VALU throughput unit.
struct B2BCostBreakdown {
  double DivBenefit = 0.0;      // Saved divergent execution + coalescing bonus
  double SelectCost = 0.0;      // Cost of v_cndmask / select instructions added
  double SplitCostDelta = 0.0;  // Net CFG split cost vs original 1x 2-way split
  double SpecCost = 0.0;        // Resource cost of speculated pure I-G insts
  double RegPressureCost = 0.0; // Penalty for peak VGPR live-range + occupancy drop
  int LiveAcrossVGPR = 0;       // Function-wide divergent VGPRs live across merge
  int PeakVGPROrig = 0;         // Block-local peak VGPR before merge
  int PeakVGPRNew = 0;          // Block-local peak VGPR after merge
  unsigned WavesOrig = 10;      // Estimated AMDGPU waves/SIMD before merge
  unsigned WavesNew = 10;       // Estimated AMDGPU waves/SIMD after merge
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
    const DARMCostModel &CM = getDARMCostModel();
    DARMCostTerms T;
    T.MergedBenefit = DivBenefit;
    T.SpecCost = SpecCost;
    T.SelectCost = SelectCost;
    T.GuardSegmentCost = NMergedCount * (NumBranch1Way * CM.CostSplit1Way +
                                         NumBranch2Way * CM.CostSplit2Way);
    T.EliminatedBranchCredit = IsCanonicalDiamond ? OuterBranchCredit : 0.0;
    return T;
  }

  double getNetGain() const {
    return getDARMCostModel().evaluate(toCostTerms());
  }

  void print(raw_ostream &OS) const;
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
  void print(raw_ostream &OS) const;
};

/// DDG-based Basic-Block-to-Basic-Block melder tailored for AMDGPU / ROCm.
/// Target-specific GPU SIMD register-file and occupancy profile.
/// Automatically derived from Module TargetTriple + Function target-cpu /
/// target-features (supports AMD GCN, CDNA1/2/3, RDNA1/2/3, and NVIDIA NVPTX).
struct GPUOccupancyProfile {
  unsigned RegsPerSIMD = 256;       // Vector regs per SIMD / warp scheduler
  unsigned Granularity = 4;         // Register allocation granularity
  unsigned MaxRegsPerThread = 256;  // Max architectural regs/thread before spill
  unsigned MaxWavesPerSIMD = 10;    // Hardware max waves/warps per SIMD
  unsigned HighPressureFloor = 100; // Steep incremental penalty floor
  const char *ArchName = "amdgpu-gcn";
};

class DDGB2BMelder {
public:
  DDGB2BMelder(const TargetTransformInfo *TTI,
               const GPUDivergenceAnalysis *GPUDA, AAResults *AA,
               const DominatorTree *DT = nullptr,
               const LoopInfo *LI = nullptr);

  /// Infer the GPU SIMD register-file & occupancy profile from F's target
  /// triple, target-cpu, and target-features (defaults to GCN/gfx906 if absent).
  static GPUOccupancyProfile getOccupancyProfile(const Function *F);

  /// Target-aware GPU occupancy tier function: achievable waves/warps per SIMD
  /// for a given per-thread vector register count.
  static unsigned estimateWavesPerSIMD(int VGPRs, const Function *F = nullptr);

  /// Legacy alias for estimateWavesPerSIMD(VGPRs, nullptr) (GCN/gfx906 default).
  static unsigned estimateAMDGPUWavesPerSIMD(int VGPRs);

  /// Estimate divergent 32-bit VGPR slots live across DivergentBB (defined
  /// dominating DivergentBB and still needed after or inside the merge).
  static int estimateLiveAcrossVGPR(BasicBlock *DivergentBB, BasicBlock *LeftBB,
                                    BasicBlock *RightBB,
                                    const DominatorTree *DT,
                                    const GPUDivergenceAnalysis *GPUDA,
                                    const LoopInfo *LI = nullptr);

  /// Estimate peak divergent VGPR usage across all hot-loop blocks in F.
  static int estimateHotLoopPeakVGPR(Function &F, const DominatorTree *DT,
                                     const LoopInfo *LI,
                                     const GPUDivergenceAnalysis *GPUDA);

  /// Returns true if F contains at least one loop and BB is outside all loops
  /// (cold prologue/epilogue whose VGPR inflation would hurt hot-loop occupancy).
  static bool isColdPathInHotLoopKernel(BasicBlock *BB, const LoopInfo *LI);

  /// Returns true if transforming a cold (LoopDepth==0) block BB in a hot-loop
  /// kernel with an estimated VGPR increase would risk lowering the kernel's
  /// occupancy below the hot loop's occupancy tier.
  /// If CachedHotPeak is non-null, reuses/populates *CachedHotPeak (>= 0) to
  /// avoid recomputing function-wide hot-loop VGPR peak on every candidate.
  static bool shouldProtectColdPathOccupancy(
      BasicBlock *BB, int LocalPeakNew, int LocalPeakOrig,
      const DominatorTree *DT, const LoopInfo *LI,
      const GPUDivergenceAnalysis *GPUDA, int *CachedHotPeak = nullptr);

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

  /// Expose normalized GPU cost-model parameters so multi-way and region CFG
  /// transforms stay consistent with B2B cost-model CLI flags.
  static double getCostSelectUnit();
  static double getCostSplit1Way();
  static double getCostSplit2Way();
  static double getCostSpecFactor();
  static double getMinNetGainThreshold();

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
  /// When ExplicitMergeBB is provided (used by MultiWayMelder), MergeBB PHIs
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
                                            const DARMPairCounts &PairC,
                                            bool IsCanonicalDiamond,
                                            BasicBlock *MergeBB,
                                            double OuterBrCredit) const;

  /// Emit ultra-clean 3-state IR directly for a canonical diamond plan.
  /// Returns true if IR was transformed.
  bool emitCanonicalDiamond(const B2BPlan &Plan);

  /// Emit ultra-clean 3-state IR for merging a single pair of blocks
  /// (Plan.LeftBB and Plan.RightBB) under Cond (true -> LeftBB, false -> RightBB)
  /// into pre-created TargetBB, using and updating cross-block value maps
  /// MapL / MapR. Leaves OutExitBB without a terminator so callers (both
  /// single-BB and multi-block region-arm melding) can attach the appropriate
  /// outgoing branch and PHI updates.
  bool emitMergedBlockBody(const B2BPlan &Plan, Value *Cond,
                           BasicBlock *TargetBB, BasicBlock *InsertBeforeBB,
                           DenseMap<Value *, Value *> &MapL,
                           DenseMap<Value *, Value *> &MapR,
                           BasicBlock *&OutExitBB);

  /// Emit ultra-clean 3-state IR for merging two single-successor leaf blocks
  /// (Plan.LeftBB and Plan.RightBB) that both jump to JoinBB under Cond
  /// (true -> LeftBB, false -> RightBB). Updates JoinBB PHIs and returns the
  /// created (OutEntryBB, OutExitBB) pair without touching DivergentBB or
  /// erasing LeftBB/RightBB (caller rewires predecessors and erases them).
  bool emitMergedClusterPair(const B2BPlan &Plan, Value *Cond,
                             BasicBlock *JoinBB, BasicBlock *&OutEntryBB,
                             BasicBlock *&OutExitBB);

  /// Convert a DDG plan into an AlignedSeq<Value *> so RegionMelder can also
  /// leverage DDG alignment for basic blocks inside multi-block regions.
  AlignedSeq<Value *> toAlignedSeq(const B2BPlan &Plan) const;

  /// Helper used by RegionMelder in DDG mode to check if an unmatched inst
  /// can stay in the shared block (speculated) instead of splitting CFG.
  bool shouldSpeculateUnmatched(Instruction *I) const;

  /// Invalidate cached VGPR estimates after IR mutation.
  void invalidateCaches() {
    CachedLiveAcrossBB.clear();
    CachedHotLoopPeakVGPR = -1;
    CachedHotLoopFunc = nullptr;
  }

  /// Register a freshly synthesized divergent block (e.g., created by
  /// MultiWayMelder between rounds) so stale GPUDivergenceAnalysis does not
  /// misclassify its new instructions as uniform.
  void markFreshDivergentBlock(const BasicBlock *BB) {
    if (BB) {
      FreshDivergentBBs.insert(BB);
      invalidateCaches();
    }
  }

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

  /// Bottom-up GPU cost-modeled flattening of divergent side-effect-free
  /// diamonds, triangles, and multi-way if/else-if ladders (e.g., shared-memory
  /// boundary GEP/ALU ladders) into branchless select + CSE straight-line code.
  static bool flattenDivergentPureDiamonds(Function &F, DominatorTree &DT,
                                           PostDominatorTree &PDT, LoopInfo &LI,
                                           const TargetTransformInfo &TTI,
                                           bool ForceMerging,
                                           DARMProfileInfo *Profile = nullptr);

  /// Attach dynamic wavefront profile info (owned by CFMelder pass).
  void setProfile(DARMProfileInfo *P) { Profile = P; }

  /// Suppress audit logging & JSON dumping during dry-run Tree DP scoring.
  /// Optional OrigFnName preserves FNV-1a plan lookup on cloned sandbox functions.
  void setSilentDryRun(bool S, StringRef OrigFnName = "") {
    SilentDryRun = S;
    HashFnNameOverride = OrigFnName.str();
  }

  /// Reset the deterministic per-function ILP LP-iteration budget counter at
  /// the start of processing a function in CFMelder.
  static void resetFunctionILPBudget(StringRef FnName);

private:
  const TargetTransformInfo *TTI;
  const GPUDivergenceAnalysis *GPUDA;
  AAResults *AA;
  const DominatorTree *DT;
  const LoopInfo *LI;
  DARMProfileInfo *Profile = nullptr;
  bool SilentDryRun = false;
  std::string HashFnNameOverride;
  SmallPtrSet<const BasicBlock *, 16> FreshDivergentBBs;
  using LiveAcrossKey =
      std::pair<const BasicBlock *,
                std::pair<const BasicBlock *, const BasicBlock *>>;
  mutable DenseMap<LiveAcrossKey, int> CachedLiveAcrossBB;
  mutable int CachedHotLoopPeakVGPR = -1;
  mutable const Function *CachedHotLoopFunc = nullptr;

  int getCachedHotLoopPeakVGPR(Function &F) const;
  double getCoalescingBonus(const Instruction *L, const Instruction *R) const;
  bool canSafelySpeculate(const Instruction *I) const;
};

} // namespace llvm

#endif
