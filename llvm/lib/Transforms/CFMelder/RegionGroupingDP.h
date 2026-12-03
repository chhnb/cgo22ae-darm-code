//===- RegionGroupingDP.h - Unified Region-Level Interval DP ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Unified exact interval DP for region-level arm grouping (v4.1b), replacing
// both MultiWayMelder's Auto-mode agglomerative greedy search (for n <= 16)
// and CFMelder's separate 2-way (a)/(b)/(c) comparison.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_REGIONGROUPINGDP_H
#define LLVM_TRANSFORMS_CFMELDER_REGIONGROUPINGDP_H

#include "DARMProfile.h"
#include "MultiWayMelder.h"
#include "SpillChecker.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/DivergenceAnalysis.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include <string>
#include <utility>

namespace llvm {

enum class TreeStepKind {
  TwoWay,         // RegionMelder::merge() (n = 2: B2B / R2R / B2R / R2B)
  IntervalGroup,  // MultiWayMelder::applyIntervalGrouping() (3 <= n <= 16)
  OpaqueTail,     // MultiWayMelder::applyOpaqueTailAt()
  GreedyFallback  // MultiWayMelder::applyGreedyFallbackAt() (n > 16)
};

struct TreePlanStep {
  BasicBlock *BB = nullptr;
  TreeStepKind Kind = TreeStepKind::TwoWay;
  SmallVector<IntervalGroupSpec, 8> Groups;
  SmallVector<std::pair<unsigned, unsigned>, 16> GreedyReplayPairs;
};

struct RegionGroupingDPStats {
  unsigned TotalNodes = 0;
  unsigned Sandboxes = 0;
  unsigned OpCalls = 0;
  unsigned Reevals = 0;
  unsigned Reused = 0;
  unsigned ChoicesA = 0;
  unsigned ChoicesB = 0;
  unsigned ChoicesC = 0;
  unsigned MultiWayNodes = 0;
  unsigned GreedyFallbacks = 0;
  unsigned ElseIfCompetes = 0;
  unsigned ElseIfDiffs = 0;
  double TotalEvalMs = 0.0;
  DenseMap<unsigned, unsigned> ArmCountHist;
};

struct RegionGroupingCandidate {
  double Gain = 0.0;
  SmallVector<TreePlanStep, 16> Plan;
  bool MergedAtNode = false;
  char ChoiceChar = 'a'; // 'a' = skip/children, 'b' = orig, 'c' = best, 'm' = multiway DP
};

struct RegionGroupingNodeResult {
  double BestGain = 0.0;
  SmallVector<TreePlanStep, 16> BestPlan;
  bool MergedAtNode = false;
  char ChoiceChar = 'a'; // 'a' = skip, 'b' = orig, 'c' = best, 'm' = multiway DP
  /// Remaining feasible/untested candidates sorted descending by Gain
  /// (RankedCandidates[0] matches the selected BestPlan when non-empty).
  SmallVector<RegionGroupingCandidate, 8> RankedCandidates;
};

/// Unified region-level interval DP invoked by CFMelder's TreeDP on every
/// merge point U (both n = 2 two-way branches and 3 <= n <= 16 multi-way
/// switches / else-if ladders, with greedy fallback for n > 16).
class RegionGroupingDP {
public:
  /// Solve a single merge point U bottom-up using its children's already-solved
  /// optimal DP values and plans. When SpillCheck is active (v4.2c), candidate
  /// options at U are sorted descending by Gain and verified in-place in a
  /// sandbox llc run ("candidate + U's subtree plan", all other regions
  /// untouched); the first non-spilling candidate becomes U's choice.
  static RegionGroupingNodeResult solveNode(
      Function &F, BasicBlock *NodeBB, DominatorTree &DT,
      PostDominatorTree &PDT, LoopInfo &LI, const TargetTransformInfo &TTI,
      GPUDivergenceAnalysis *GPUDA, AAResults *AA, DARMProfileInfo *Profile,
      bool ForceMerging, bool SkipUniformBranch, bool NoSimplifyCFG,
      bool EmitAudit,
      const DenseMap<BasicBlock *, double> &NodeDP,
      const DenseMap<BasicBlock *, SmallVector<TreePlanStep, 16>> &NodeBestPlan,
      const SmallVectorImpl<BasicBlock *> &DirectChildren,
      const DenseMap<BasicBlock *, SmallVector<BasicBlock *, 4>> &AllChildren,
      RegionGroupingDPStats &Stats, SpillChecker *SpillCheck = nullptr);

  /// Execute Plan in an isolated sandbox clone of F and verify
  /// Spill(sandbox) <= SpillCheck.getBaselineSpill().
  static bool checkPlanFeasibleInSandbox(
      Function &F, ArrayRef<TreePlanStep> Plan, const TargetTransformInfo &TTI,
      DARMProfileInfo *Profile, bool ForceMerging, bool SkipUniformBranch,
      bool NoSimplifyCFG, SpillChecker &SpillCheck,
      uint64_t *OutSpill = nullptr);

  /// Execute a single TreePlanStep inside TargetF (real function or sandbox
  /// clone), updating DT/PDT/LI and optionally running SimplifyCFG.
  static bool applyStep(Function &TargetF, const TreePlanStep &Step,
                        BasicBlock *MappedBB, DominatorTree &TDT,
                        PostDominatorTree &TPDT, LoopInfo &TLI,
                        const TargetTransformInfo &TTI,
                        GPUDivergenceAnalysis *TGPUDA, AAResults *TAA,
                        DARMProfileInfo *TProfile, bool ForceMerging,
                        bool SkipUniformBranch, bool NoSimplifyCFG,
                        bool IsSandbox, StringRef OrigFnName);
};

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_REGIONGROUPINGDP_H
