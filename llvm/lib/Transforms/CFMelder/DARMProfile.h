//===- DARMProfile.h - Wavefront Execution Profile for CFMelder -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Stores per-function dynamic wavefront execution profiles collected from
// unmerged AMDGPU IR (via `experiments/div_profiler/instrument_u2_profile.py`):
//   - Per-basic-block wavefront execution count n(B) (entries with EXEC != 0)
//   - Per-branch divergence counts (only_T, only_F, both)
//   - Joint wavefront execution counts n_both(B1, B2) for B2R/R2R pairs
//
// Also provides profile-free fallback counts derived from a uniform default
// divergence probability p (-darm-default-div-prob).
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_DARMPROFILE_H
#define LLVM_TRANSFORMS_CFMELDER_DARMPROFILE_H

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/ValueHandle.h"
#include "llvm/Transforms/Utils/ValueMapper.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

namespace llvm {

struct DARMBranchProf {
  double OnlyT = 0.0;
  double OnlyF = 0.0;
  double Both = 0.0;
  double total() const { return OnlyT + OnlyF + Both; }
  double nL() const { return OnlyT + Both; }
  double nR() const { return OnlyF + Both; }
};

/// Dynamic wavefront execution counts for a candidate merge pair (L, R) under
/// an outer divergent branch DivBB.
struct DARMPairCounts {
  double NL = 1.0;        // Wavefronts executing Left block L
  double NR = 1.0;        // Wavefronts executing Right block R
  double NBoth = 1.0;     // Wavefronts executing BOTH L and R in same instance
  double NMerged = 1.0;   // Wavefronts executing merged block = NL + NR - NBoth
  double NBr = 1.0;       // Wavefronts executing outer branch DivBB
  double NBrBoth = 1.0;   // Wavefronts diverging at outer branch DivBB
  bool HasProfile = false;

  /// True when neither block executes dynamically (or merged count is zero).
  bool isZeroExec() const { return HasProfile && (NL <= 0.0 || NR <= 0.0); }

  /// True when both blocks have zero dynamic wavefront executions.
  bool isBothZero() const { return HasProfile && (NL <= 0.0 && NR <= 0.0); }

  /// Eliminated outer 2-way divergent branch execution cost:
  ///   NBrBoth * Kappa2 + (NBr - NBrBoth) * Kappa1
  /// (coherent wavefronts still execute 1-way EXEC mask + s_cbranch_execz).
  double outerBranchCost(double Kappa1, double Kappa2) const {
    double Coherent = std::max(0.0, NBr - NBrBoth);
    return NBrBoth * Kappa2 + Coherent * Kappa1;
  }

  /// Create default profile-free counts from uniform divergence probability p
  /// (with symmetric arms: n_L = n_R = (1+p)/2, n_both = p, n_merged = 1.0).
  /// Optional ReachL / ReachR scale factors model nested B2R/R2R depth.
  static DARMPairCounts fromDefaultProb(double P, double ReachL = 1.0,
                                        double ReachR = 1.0) {
    P = std::min(1.0, std::max(0.0, P));
    double ArmP = 0.5 * (1.0 + P);
    DARMPairCounts C;
    C.HasProfile = false;
    C.NBr = 1.0;
    C.NBrBoth = P;
    C.NL = ArmP * ReachL;
    C.NR = ArmP * ReachR;
    C.NBoth = std::min({P * ReachL * ReachR, C.NL, C.NR});
    C.NMerged = std::max(1e-9, C.NL + C.NR - C.NBoth);
    return C;
  }
};

/// Per-function live wavefront profile table keyed by BasicBlock pointers.
/// Loaded once at pass entry before CFMelder mutates CFG, projected through
/// VMap on TreeDP clones, and updated monotonically when blocks merge/split.
/// Uses LLVM CallbackVH watchers so deleted BasicBlocks (including inside
/// SimplifyCFG) are automatically purged — preventing heap address reuse
/// aliasing and guaranteeing 100% deterministic profile lookups.
class DARMProfileInfo {
  struct BBWatcher final : public CallbackVH {
    DARMProfileInfo *Owner = nullptr;
    const BasicBlock *Key = nullptr;
    BBWatcher(DARMProfileInfo *O, const BasicBlock *BB)
        : CallbackVH(const_cast<BasicBlock *>(BB)), Owner(O), Key(BB) {}
    void deleted() override;
    void allUsesReplacedWith(Value *NewV) override;
  };

  bool Loaded = false;
  DenseMap<const BasicBlock *, double> BBCounts;
  DenseMap<const BasicBlock *, DARMBranchProf> BranchCounts;
  DenseMap<std::pair<const BasicBlock *, const BasicBlock *>, double>
      JointCounts;
  DenseMap<const BasicBlock *, std::unique_ptr<BBWatcher>> Watchers;

  void watchBB(const BasicBlock *BB);
  void onBlockDeleted(const BasicBlock *BB);
  void onBlockRAUW(const BasicBlock *OldBB, const BasicBlock *NewBB);

  static std::pair<const BasicBlock *, const BasicBlock *>
  canonPair(const BasicBlock *A, const BasicBlock *B) {
    return (A < B) ? std::make_pair(A, B) : std::make_pair(B, A);
  }

public:
  DARMProfileInfo() = default;
  ~DARMProfileInfo();
  DARMProfileInfo(const DARMProfileInfo &) = delete;
  DARMProfileInfo &operator=(const DARMProfileInfo &) = delete;
  DARMProfileInfo(DARMProfileInfo &&Other) noexcept;
  DARMProfileInfo &operator=(DARMProfileInfo &&Other) noexcept;

  bool hasProfile() const { return Loaded; }

  /// Load profile for function F from the JSON file specified by -darm-profile.
  /// Returns true iff a matching function entry was loaded.
  bool loadForFunction(const Function &F);

  /// Load profile for function F from an explicit JSON file path (used by tests).
  bool loadForFunctionFromFile(const Function &F, StringRef Path);

  /// Stable block key: BB->getName() if non-empty, else "#<0-based index>".
  static std::string getStableBBKey(const BasicBlock &BB, unsigned BBIndex);

  /// Query dynamic wavefront execution count n(BB). Returns Fallback if missing.
  double getBBCount(const BasicBlock *BB, double Fallback = 1.0) const;
  bool hasBBCount(const BasicBlock *BB) const { return BBCounts.count(BB) > 0; }

  /// Query branch divergence counts at DivBB.
  bool getBranchProf(const BasicBlock *DivBB, DARMBranchProf &Out) const;

  /// Query joint wavefront count n_both(L, R). Returns false if not recorded.
  bool getJointCount(const BasicBlock *L, const BasicBlock *R,
                     double &Out) const;

  /// Query full DARMPairCounts for merging (L, R) under divergent block DivBB.
  /// When no profile is loaded, uses uniform default divergence probability
  /// (-darm-default-div-prob).
  DARMPairCounts getPairCounts(const BasicBlock *DivBB, const BasicBlock *L,
                               const BasicBlock *R, bool IsB2B,
                               unsigned NestedDepthL = 0,
                               unsigned NestedDepthR = 0) const;

  /// Query outer divergent branch counts (NBr, NBrBoth) for DivBB.
  std::pair<double, double> getOuterBranchCounts(const BasicBlock *DivBB) const;

  /// Project this profile onto a cloned function using CloneFunction's VMap.
  DARMProfileInfo cloneViaVMap(const ValueToValueMapTy &VMap) const;

  /// Propagate execution counts when (L, R) are merged into MergedBB.
  void recordMergedBlock(const BasicBlock *MergedBB, const BasicBlock *L,
                         const BasicBlock *R, double NMerged);

  /// Propagate execution count when a split/guard block is derived from OrigBB.
  void setBBCount(const BasicBlock *BB, double Count);
  void copyBBProfile(const BasicBlock *Dst, const BasicBlock *Src);

  /// Set or clear branch divergence counts for a newly emitted or rewritten
  /// dispatch/guard terminator block (e.g. mw.disp, EntryBB, predication split).
  void setBranchProf(const BasicBlock *DivBB, double OnlyT, double OnlyF,
                     double Both);
  void clearBranchProf(const BasicBlock *DivBB);
  void setJointCount(const BasicBlock *L, const BasicBlock *R, double Joint);

  /// Diagnostic summary sizes.
  size_t numBBs() const { return BBCounts.size(); }
  size_t numBranches() const { return BranchCounts.size(); }
  size_t numJoints() const { return JointCounts.size(); }
};

/// Returns true iff -darm-profile=<file> is non-empty.
bool hasDARMProfilePath();

/// Returns the configured default divergence probability (-darm-default-div-prob).
double getDARMDefaultDivProb();

/// Returns true iff -darm-audit-profile is enabled.
bool isDARMProfileAuditEnabled();

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_DARMPROFILE_H
