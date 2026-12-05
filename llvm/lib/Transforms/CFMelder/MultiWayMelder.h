#ifndef LLVM_LIB_TRANSFORMS_MULTIWAY_MELDER_H
#define LLVM_LIB_TRANSFORMS_MULTIWAY_MELDER_H

#include "DDGB2BMelder.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/CommandLine.h"
#include <string>

namespace llvm {

enum class MultiWayOrderMode {
  Off,  // Disable Multi-Way Melder (pure 2-way CFMelder only)
  Auto  // Unified interval DP (n <= 16) with greedy fallback (n > 16)
};

extern cl::opt<MultiWayOrderMode> MultiWayMode;

/// One arm of a recognized multi-way `else-if` ladder or `switch` pattern.
struct MultiWayArm {
  BasicBlock *LeafBB = nullptr; // Entry BB of arm (nullptr if direct edge -> JoinBB)
  BasicBlock *ParentDispatchBB = nullptr; // Dispatch BB jumping to this arm
  SmallVector<BasicBlock *, 8> RegionBlocks; // SESE blocks in RPO (empty if stub)
  SmallVector<ConstantInt *, 4> SwitchCases; // Case values (switch only)
  bool IsSwitchDefault = false;
};

/// Recognized N-way (N >= 3) multi-way control-flow pattern rooted at EntryBB.
/// Arm ordering:
///   - else-if ladder: condition evaluation order (DispatchBBs[0..N-2]);
///   - switch: non-default arms sorted by ascending minimum signed case value,
///     default arm placed last (index N-1). Note: restricting a switch to
///     contiguous interval grouping is an approximation because arbitrary
///     case subsets could be merged into one cluster.
struct MultiWayPattern {
  bool IsSwitch = false;
  bool IsMonotonicLadder = false;
  bool ExceededMaxArms = false; // True if N > MultiWayMaxArms (fallback to greedy)
  BasicBlock *EntryBB = nullptr;
  BasicBlock *JoinBB = nullptr;
  Value *SwitchKey = nullptr;
  SmallVector<BasicBlock *, 16> DispatchBBs;
  SmallVector<Value *, 16> TakeLeftRawCond;
  SmallVector<bool, 16> TakeLeftOnTrue;
  SmallVector<MultiWayArm, 16> Arms;
};

/// Specification of one contiguous interval cluster [Start..End] produced by
/// multi-way interval grouping.
struct IntervalGroupSpec {
  unsigned Start = 0; // Inclusive arm index
  unsigned End = 0;   // Inclusive arm index
  SmallVector<std::string, 8> OpKinds; // Per-step op ("B2B"/"B2R"/"R2B"/"R2R")
};

/// Result of incrementally merging contiguous arms [Start..End] inside a
/// sandbox for one arm version (orig or best).
struct IntervalRowResult {
  // Entry [j] corresponds to merging arms [Start..j] (j > Start).
  SmallVector<double, 16> CumOpGain; // Sum of intrinsic (+) gains (excl. outer branch)
  SmallVector<bool, 16> Feasible;
  SmallVector<SmallVector<std::string, 8>, 16> StepKinds;
  unsigned NumOpCalls = 0;
};

/// GPU-aware Multi-Way (N >= 3) Control-Flow Melder.
///
/// Recognizes divergent multi-way `if - else if - else` ladders and `switch`
/// statements converging at a single JoinBB, computes exact sequential
/// interval dispatch costs, evaluates incremental `⊕` merges (B2B/B2R/R2B/R2R),
/// and executes interval grouping plans chosen by RegionGroupingDP.
/// Retains the agglomerative greedy search solely as a fallback when N > 16.
class MultiWayMelder {
public:
  /// Return the configured arm-count limit for exact interval DP (default 16).
  static unsigned getMaxIntervalDPArms();

  /// Fast read-only structural check for whether BB is the entry of a
  /// multi-way switch, maximal else-if ladder, or opaque-tail else-if pair.
  /// If true, writes the pattern's post-dominating exit block to OutExitBB.
  static bool hasCandidateAt(BasicBlock *BB, const DominatorTree &DT,
                             PostDominatorTree &PDT, const LoopInfo &LI,
                             const GPUDivergenceAnalysis *GPUDA,
                             bool ForceMerging, BasicBlock *&OutExitBB);

  /// Recognize a switch or maximal else-if ladder pattern rooted at EntryBB.
  /// Sets OutPat.ExceededMaxArms if N > getMaxIntervalDPArms().
  static bool recognizePatternAt(BasicBlock *EntryBB, const DominatorTree &DT,
                                 PostDominatorTree &PDT, const LoopInfo &LI,
                                 const GPUDivergenceAnalysis *GPUDA,
                                 bool ForceMerging, MultiWayPattern &OutPat,
                                 bool AllowOverMaxArms = true);

  /// Compute the exact original dispatch cost and additive per-interval
  /// sequential dispatch cost table Disp[l][r] (0 <= l <= r < N) for Pat:
  ///   Disp[l][r] = BrDisp(l..r) + PredDisp(l..r) + HoistDisp(l..r).
  /// All singletons sum identically to OutOrigDispatchCost; all-in-one [0..N-1]
  /// has BrDisp = 0 (capturing full eliminated outer branch credit once).
  static void computeIntervalDispatchTable(
      const MultiWayPattern &Pat,
      const DataLayout &DL, double &OutOrigDispatchCost,
      SmallVectorImpl<SmallVector<double, 16>> &OutDisp);

  /// In a caller-owned sandbox clone where Pat has already been re-recognized
  /// (and inner arm plans already applied if UseBestVersion), incrementally
  /// evaluate `Cluster(Start..j-1) ⊕ A_j` for j = Start+1 .. N-1 using the
  /// unified `⊕` operator (B2B / B2R / R2B / R2R). Stops at the first
  /// infeasible step (-inf). Mutates the sandbox function in place.
  static IntervalRowResult evaluateIntervalRowInSandbox(
      MultiWayPattern &SandboxPat, unsigned StartIdx, DominatorTree &DT,
      PostDominatorTree &PDT, LoopInfo &LI, const TargetTransformInfo &TTI,
      AAResults *AA, StringRef OrigFnName = "",
      DDGPassState *PassState = nullptr);

  /// Evaluate exact 1D interval grouping DP for a multi-way pattern at NodeBB
  /// (3 <= N <= getMaxIntervalDPArms()) on the current IR.
  static bool evaluateIntervalGroupingAt(
      Function &F, BasicBlock *NodeBB, DominatorTree &DT,
      PostDominatorTree &PDT, LoopInfo &LI, const TargetTransformInfo &TTI,
      const GPUDivergenceAnalysis *GPUDA, AAResults *AA, bool ForceMerging,
      double &OutGain, SmallVectorImpl<IntervalGroupSpec> &OutGroups,
      DDGPassState *PassState = nullptr);

  /// Execute a chosen contiguous interval grouping plan Groups on Pat's
  /// function in place: runs left-to-right `⊕` merges for every group with
  /// End > Start, emits the sequential interval dispatch CFG matching
  /// computeIntervalDispatchTable 1:1, and recalculates DT/PDT/LI.
  static bool applyIntervalGrouping(
      MultiWayPattern &Pat, const SmallVectorImpl<IntervalGroupSpec> &Groups,
      DominatorTree &DT, PostDominatorTree &PDT, LoopInfo &LI,
      const TargetTransformInfo &TTI, const GPUDivergenceAnalysis *GPUDA,
      AAResults *AA, bool ForceMerging,
      bool IsSandbox = false, StringRef OrigFnName = "",
      DDGPassState *PassState = nullptr);

  /// Read-only evaluation of an opaque-tail else-if pair at BB (where the
  /// trailing dispatch block has non-hoistable loads/side effects).
  static bool evaluateOpaqueTailAt(BasicBlock *BB, const DominatorTree &DT,
                                   const LoopInfo &LI,
                                   const TargetTransformInfo &TTI,
                                   const GPUDivergenceAnalysis *GPUDA,
                                   AAResults *AA, bool ForceMerging,
                                   double &OutGain,
                                   StringRef OrigFnName = "",
                                   DDGPassState *PassState = nullptr);

  /// Apply an opaque-tail else-if pair merge at BB.
  static bool applyOpaqueTailAt(BasicBlock *BB, DominatorTree &DT,
                                PostDominatorTree &PDT, LoopInfo &LI,
                                const TargetTransformInfo &TTI,
                                const GPUDivergenceAnalysis *GPUDA,
                                AAResults *AA, bool ForceMerging,
                                bool IsSandbox = false,
                                StringRef OrigFnName = "",
                                DDGPassState *PassState = nullptr);

  /// Fallback greedy trajectory planner & applier for patterns with
  /// N > getMaxIntervalDPArms().
  static bool
  evaluateGreedyFallbackAt(BasicBlock *BB, DominatorTree &DT,
                           PostDominatorTree &PDT, LoopInfo &LI,
                           const TargetTransformInfo &TTI,
                           const GPUDivergenceAnalysis *GPUDA, AAResults *AA,
                           bool ForceMerging,
                           double &OutGain,
                           SmallVectorImpl<std::pair<unsigned, unsigned>>
                               *OutWinPairs = nullptr,
                           StringRef OrigFnName = "",
                           DDGPassState *PassState = nullptr);

  static bool
  applyGreedyFallbackAt(
      BasicBlock *BB, DominatorTree &DT, PostDominatorTree &PDT, LoopInfo &LI,
      const TargetTransformInfo &TTI, const GPUDivergenceAnalysis *GPUDA,
      AAResults *AA, bool ForceMerging,
      const SmallVectorImpl<std::pair<unsigned, unsigned>> *ReplayPairs =
          nullptr,
      bool IsSandbox = false, StringRef OrigFnName = "",
      DDGPassState *PassState = nullptr);
};

} // namespace llvm

#endif
