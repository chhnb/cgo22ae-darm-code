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

#include "llvm/IR/DataLayout.h"
#include "llvm/IR/Value.h"
#include "llvm/Support/CommandLine.h"

namespace llvm {

/// Per-target empirical `select` lowering cost table (normalized so that
/// select i32 (var, var) = 1.0, i.e. 1x v_cndmask_b32 on gfx906).
///
/// AMDGPU (gfx906) values are derived directly from hardware instruction
/// expansion via `experiments/sigma_microbench/measure_gfx906_sigma.py`
/// (ROCm 6.3.4 `opt -O3 + llc -O3 -mcpu=gfx906`, 108 straight-line &
/// divergent-branch kernel pairs; raw results in
/// `experiments/sigma_microbench/gfx906_sigma_results.json`).
///
/// NVPTX values preserve the pre-U1a legacy heuristic and are explicitly
/// marked UNMEASURED on NVPTX hardware.
struct SelectSigmaTable {
  // i1 select costs (measured identical outside and inside divergent branches):
  //   - I1VarVar = 5.0 when feeding br/select (2x v_cndmask(0,1) + v_cndmask +
  //     v_and(1) + v_cmp_eq(1)); note: 3.0 if the sole consumer is zext.
  //   - I1VarConst = 1.0 (1x s_or_b64 or s_and_b64).
  //   - I1ConstConst = 0.0 (folds into %cond or predicate flip).
  double I1VarVar = 5.0;
  double I1VarConst = 1.0;
  double I1ConstConst = 0.0;

  // Non-i1 select costs (verified on i8/i16/i32/half/float/ptr32/<2xhalf> = 1
  // slot, i64/double/ptr64/<2xi32>/<2xf32> = 2 slots, <4xi32>/<4xf32>/<2xf64>
  // = 4 slots):
  //   - PerDiffering32bWord = 1.0 (1x v_cndmask_b32 per differing 32-bit word).
  //   - PerNonInline32bConstWord = 1.0 (1x v_mov_b32 per non-32b-inline const).
  //   - PtrVarConstExtra = 1.0 (1x v_mov_b32 for non-inline static LDS offset).
  double PerDiffering32bWord = 1.0;
  double PerNonInline32bConstWord = 1.0;
  double PtrVarConstExtra = 1.0;

  // True only for the unmeasured NVPTX legacy fallback.
  bool UseLegacyNVPTX = false;

  static SelectSigmaTable forGFX906() { return SelectSigmaTable{}; }

  // NVPTX: legacy values, unmeasured on hardware.
  static SelectSigmaTable forNVPTXLegacy() {
    SelectSigmaTable T;
    T.I1VarVar = 0.5;
    T.I1VarConst = 0.5;
    T.I1ConstConst = 0.5;
    T.PerDiffering32bWord = 1.0;
    T.PerNonInline32bConstWord = 0.0;
    T.PtrVarConstExtra = 0.0;
    T.UseLegacyNVPTX = true;
    return T;
  }
};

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

  /// Single canonical select cost sigma(A, B) shared by ILP (Stage-1),
  /// Stage-2 breakdown, and B3 audit. Uses the empirically derived gfx906
  /// table on AMDGPU and the unmeasured legacy fallback on NVPTX.
  double getSelectCost(const Value *A, const Value *B, const DataLayout &DL,
                       bool IsNVPTX = false) const;

  /// Helper: returns true iff 32-bit word W can be encoded directly as an
  /// AMDGPU inline constant operand in v_cndmask_b32 (int [-16, 64] or IEEE-754
  /// f32 +-0.5, +-1.0, +-2.0, +-4.0).
  static bool isAMDGPUInline32bWord(uint32_t W);
};

/// Returns the active DARMCostModel populated from CLI options (all defaults
/// match the frozen constants in DARMCostModel).
const DARMCostModel &getDARMCostModel();

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_DARMCOSTMODEL_H
