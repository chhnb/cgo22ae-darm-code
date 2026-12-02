//===- DARMCostModel.h - Centralized GPU Cost Model Constants ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Centralizes all normalized GPU cost-model constants and tuning knobs for
// DDG-mode control-flow melding (normalized to 1.0 = one 32-bit VALU unit).
// Defaults are frozen; do NOT tune constants during structural refactors.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_DARMCOSTMODEL_H
#define LLVM_TRANSFORMS_CFMELDER_DARMCOSTMODEL_H

#include "llvm/Support/CommandLine.h"

namespace llvm {

/// Frozen GPU cost-model parameters and tuning knobs (D-group constants).
/// All cost units are normalized to 1.0 = one 32-bit VALU throughput unit.
struct DARMCostModel {
  // --- Core per-operation / CFG-split cost constants ---
  double CostSelectUnit = 1.0;        // Cost per 32-bit divergent select (v_cndmask_b32)
  double CostSplit1Way = 4.0;         // AMDGPU EXEC-mask + branch cost for a 1-way if split (kappa1)
  double CostSplit2Way = 7.0;         // AMDGPU EXEC-mask + branch cost for a 2-way if-else split (kappa2)
  double CostSpecFactor = 0.25;       // Resource overhead factor for speculating safe pure I-G insts
  double CostRegWeight = 0.5;         // Per-VGPR penalty weight for peak live register pressure delta
  int RegDeltaThreshold = 4;          // VGPR delta above which steep tail slope (2x/3x) applies
  double MinNetGainThreshold = 1.0;   // Minimum GPU NetGain required to commit a B2B/R2R/B2R merge

  // --- Pure diamond / ladder branchless flattening knobs ---
  bool EnablePureDiamondFlatten = true; // Enable bottom-up branchless flattening of pure diamonds
  unsigned PureFlatMaxBlockInsts = 96;  // Max non-terminator insts in a block after flattening
  unsigned PureFlatMaxSelects = 8;      // Max non-trivial PHI selects per flattened pure branch
  double PureFlatBranchBenefit = 8.0;   // EXEC-mask + branch elimination benefit for pure flattening

  // --- Coalescing, speculation, VGPR occupancy & scheduler knobs ---
  double CoalesceBonusWeight = 3.0;     // Bonus for merging memory ops on same underlying object
  double MaxSpecPureCost = 4.0;         // Max base cost of a pure inst eligible for speculation
  int SpecVGPRCap = 64;                 // Live VGPR cap above which consumer-first scheduling throttles
  int MaxBlockVGPRPeak = 64;            // Legacy VGPR occupancy cliff threshold (non-occupancy fallback)
  bool EnableOccupancyAwareCost = true; // Enable function-wide LiveAcrossVGPR + occupancy-drop penalty
  double OccDropWeight = 80.0;          // Penalty multiplier for fractional waves/SIMD occupancy drop
  bool ProtectHotLoopColdPath = true;   // Guard LoopDepth==0 cold paths in kernels with hot loops
  unsigned MaxBranchSplitsPerBlock = 16;// Max guarded branch segments HMAX per B2B merge
  bool EnableBranchCoalescing = true;   // Coalesce legally reorderable fragmented BRANCH segments
  unsigned LagrangianMaxIters = 50;     // Max Polyak subgradient iterations in LagFlow solver

  // --- Experimental / ablation overrides (not part of default main path) ---
  double SpecAlpha = 0.0;               // Stage-1 SpecCost coefficient alpha_spec (frozen at 0.0)
  int MaxBlockVGPRDelta = 0;            // If >0, hard cap on Stage-2 VGPR peak delta
};

/// Returns the active DARMCostModel populated from CLI options (all defaults
/// match the frozen constants in DARMCostModel).
const DARMCostModel &getDARMCostModel();

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_DARMCOSTMODEL_H
