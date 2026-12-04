//===- BaselineOccupancy.h - Baseline gfx906 Occupancy Probe ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Measures pre-merge baseline AMDGPU VGPR/SGPR/LDS/scratch usage via the shared
// ROCm 6.3.4 production pipeline (scripts/rocm_compile_asm.sh: llvm-link
// device-libs -> opt -O3 -> llc -O3 -mattr=-xnack) to compute effective gfx906
// baseline occupancy O_f in [1.0, 8.5333] waves/SIMD for DARMCostModel.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_BASELINEOCCUPANCY_H
#define LLVM_TRANSFORMS_CFMELDER_BASELINEOCCUPANCY_H

#include "llvm/IR/Function.h"
#include <cstdint>

namespace llvm {

struct BaselineOccupancyInfo {
  unsigned NumVGPRs = 0;
  unsigned NumSGPRs = 0;
  unsigned StaticLDSBytes = 0;
  uint64_t ScratchBytes = 0;
  unsigned WGSize = 0;
  bool HasBarrier = false;
  double Occupancy = 0.0; // Effective waves/SIMD on gfx906 ([1.0, 8.5333])
  double TotalMs = 0.0;
};

class BaselineOccupancy {
public:
  /// Measure baseline VGPR/SGPR/LDS/scratch via the shared ROCm 6.3.4 pipeline
  /// and compute gfx906 occupancy O_f. Calls report_fatal_error on failure,
  /// unknown workgroup size, or non-gfx906 target under -darm-cost-mode=cycles.
  static BaselineOccupancyInfo measureForFunction(Function &F);

  /// Compute effective gfx906 occupancy (waves/SIMD in [1.0, 8.5333]) from
  /// baseline VGPR, SGPR, static LDS, workgroup size, and barrier presence.
  static double computeGFX906Occupancy(unsigned NumVGPRs, unsigned NumSGPRs,
                                       unsigned StaticLDSBytes,
                                       unsigned WGSize, bool HasBarrier);

  static bool isAuditEnabledByFlag();
};

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_BASELINEOCCUPANCY_H
