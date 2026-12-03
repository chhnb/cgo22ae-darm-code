//===- SpillChecker.h - Sandbox llc Scratch-Spill Constraint ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Runs the target backend (opt -O3 + llc -O3, optionally linked with ROCm
// device bitcode) on an isolated single-function sandbox module to measure
// exact AMDGPU scratch spill bytes (.amdhsa_private_segment_fixed_size /
// ScratchSize). Any candidate merge plan whose post-merge scratch spill
// strictly exceeds the function's pre-merge baseline spill is infeasible.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_SPILLCHECKER_H
#define LLVM_TRANSFORMS_CFMELDER_SPILLCHECKER_H

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/Optional.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/IR/Function.h"
#include <cstdint>
#include <string>

namespace llvm {

struct SpillCheckStats {
  uint64_t BaselineSpill = 0;
  unsigned BaselineVGPR = 0;
  unsigned BaselineSGPR = 0;
  unsigned BaselineStaticLDS = 0;
  unsigned BaselineWGSize = 256;
  bool BaselineHasBarrier = false;
  double BaselineOccupancy = 4.0; // Effective waves/SIMD on gfx906 ([1.0, 8.5333])
  unsigned Calls = 0;
  unsigned CacheHits = 0;
  unsigned RejectedPlans = 0;
  unsigned InfeasibleCands = 0;
  unsigned RootOverrides = 0;
  unsigned MonotonicityViolations = 0;
  double TotalMs = 0.0;
};

struct LlcAsmMetrics {
  uint64_t ScratchBytes = 0;
  unsigned NumVGPRs = 0;
  unsigned NumSGPRs = 0;
  unsigned StaticLDSBytes = 0;
};

class SpillChecker {
public:
  SpillChecker() = default;

  /// Initialize for function F (records baseline scratch spill bytes).
  /// Returns true if spill checking is enabled and active for F.
  bool initForFunction(Function &F);

  bool isActive() const { return Active; }
  uint64_t getBaselineSpill() const { return Stats.BaselineSpill; }
  double getBaselineOccupancy() const { return Stats.BaselineOccupancy; }
  const SpillCheckStats &getStats() const { return Stats; }

  /// Compute effective gfx906 occupancy (waves/SIMD in [1.0, 8.5333]) from
  /// baseline VGPR, SGPR, static LDS, workgroup size, and barrier presence.
  static double computeGFX906Occupancy(unsigned NumVGPRs, unsigned NumSGPRs,
                                       unsigned StaticLDSBytes,
                                       unsigned WGSize, bool HasBarrier);

  /// Measure scratch spill bytes (and optionally VGPR/SGPR/LDS metrics) of
  /// function F in an isolated single-function module.
  Optional<uint64_t> measureScratchSpill(Function &F,
                                         StringRef LogicalFnName = "",
                                         LlcAsmMetrics *OutMetrics = nullptr);

  /// Check whether F satisfies Spill(F) <= BaselineSpill.
  /// If llc invocation fails unexpectedly, returns true (fail-open).
  bool isFeasible(Function &F, StringRef LogicalFnName = "",
                  uint64_t *OutSpill = nullptr);

  void recordRejection(unsigned Count = 1) { Stats.RejectedPlans += Count; }
  void recordInfeasibleCand(unsigned Count = 1) {
    Stats.InfeasibleCands += Count;
  }
  void recordRootOverride(unsigned Count = 1) { Stats.RootOverrides += Count; }
  void recordMonotonicityViolation(unsigned Count = 1) {
    Stats.MonotonicityViolations += Count;
  }

  static bool isEnabledByFlag();
  static bool isAuditEnabledByFlag();

private:
  bool Active = false;
  std::string TargetTriple;
  std::string TargetCPU;
  std::string OptBin;
  std::string LlcBin;
  std::string LlvmLinkBin;
  std::string BitcodeDir;
  SpillCheckStats Stats;
  DenseMap<uint64_t, LlcAsmMetrics> IRHashCache;

  void resolveTools(const Function &F);
};

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_SPILLCHECKER_H
