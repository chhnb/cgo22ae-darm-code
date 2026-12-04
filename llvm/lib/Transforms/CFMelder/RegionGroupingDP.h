//===- RegionGroupingDP.h - Unified Region-Level Interval DP ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Unified exact interval DP for region-level arm grouping, replacing
// both MultiWayMelder's Auto-mode agglomerative greedy search (for n <= 16)
// and CFMelder's separate 2-way (a)/(b)/(c) comparison.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_REGIONGROUPINGDP_H
#define LLVM_TRANSFORMS_CFMELDER_REGIONGROUPINGDP_H

#include "MultiWayMelder.h"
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

struct RegionGroupingNodeResult {
  double BestGain = 0.0;
  SmallVector<TreePlanStep, 16> BestPlan;
  bool MergedAtNode = false;
  char ChoiceChar = 'a'; // 'a' = skip, 'b' = orig, 'c' = best, 'm' = multiway DP
};

/// Unified region-level interval DP invoked by CFMelder's TreeDP on every
/// merge point U (both n = 2 two-way branches and 3 <= n <= 16 multi-way
/// switches / else-if ladders, with greedy fallback for n > 16).
class RegionGroupingDP {
public:
  /// Solve a single merge point U bottom-up using its children's already-solved
  /// optimal DP values and plans.
  static RegionGroupingNodeResult solveNode(
      Function &F, BasicBlock *NodeBB, DominatorTree &DT,
      PostDominatorTree &PDT, LoopInfo &LI, const TargetTransformInfo &TTI,
      GPUDivergenceAnalysis *GPUDA, AAResults *AA,
      bool ForceMerging, bool SkipUniformBranch, bool NoSimplifyCFG,
      bool EmitAudit,
      const DenseMap<BasicBlock *, double> &NodeDP,
      const DenseMap<BasicBlock *, SmallVector<TreePlanStep, 16>> &NodeBestPlan,
      const SmallVectorImpl<BasicBlock *> &DirectChildren,
      const DenseMap<BasicBlock *, SmallVector<BasicBlock *, 4>> &AllChildren,
      RegionGroupingDPStats &Stats, DDGPassState *PassState = nullptr);

  /// Execute a single TreePlanStep inside TargetF (real function or sandbox
  /// clone), updating DT/PDT/LI and optionally running SimplifyCFG.
  static bool applyStep(Function &TargetF, const TreePlanStep &Step,
                        BasicBlock *MappedBB, DominatorTree &TDT,
                        PostDominatorTree &TPDT, LoopInfo &TLI,
                        const TargetTransformInfo &TTI,
                        GPUDivergenceAnalysis *TGPUDA, AAResults *TAA,
                        bool ForceMerging,
                        bool SkipUniformBranch, bool NoSimplifyCFG,
                        bool IsSandbox, StringRef OrigFnName,
                        DDGPassState *PassState = nullptr);
};

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_REGIONGROUPINGDP_H
