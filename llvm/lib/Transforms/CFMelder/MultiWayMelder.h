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

namespace llvm {

enum class MultiWayOrderMode {
  Off,      // Disable Multi-Way Melder (pure 2-way CFMelder only)
  Chain,    // Bottom-up right-to-left sequential chain merge (depth N-1)
  Balanced, // Balanced binary tree adjacent/level merge (depth ceil(log2 N))
  Auto      // Cost-guided round-by-round Max-Weight Matching + Early Stop
};

extern cl::opt<MultiWayOrderMode> MultiWayMode;

/// GPU-aware Multi-Way (N >= 3) Control-Flow Melder.
///
/// Recognizes divergent multi-way `if - else if - else` ladders and `switch`
/// statements converging at a single JoinBB, and merges arms using:
///  - Monotonic range ladder certification (zero-overhead balanced binary tree
///    reusing the exact N-1 original comparisons, 100% NaN-exact), and
///  - Cost-guided round-by-round Maximum-Weight Matching powered by
///    DDGB2BMelder's GPU NetGain model with automatic Early Stop for
///    heterogeneous arms.
class MultiWayMelder {
public:
  /// Run multi-way melding across function F. Returns true if IR was modified.
  static bool run(Function &F, DominatorTree &DT, PostDominatorTree &PDT,
                  LoopInfo &LI, const TargetTransformInfo &TTI,
                  AAResults *AA, bool ForceMerging = false,
                  DARMProfileInfo *Profile = nullptr);
};

} // namespace llvm

#endif
