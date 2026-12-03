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

#include "llvm/Analysis/LoopInfo.h"
#include "llvm/IR/BasicBlock.h"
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
/// Why we retain this empirical table instead of calling AMDGPU TTI
/// `getCmpSelInstrCost` directly (verified across all 54 select cases in
/// `experiments/sigma_microbench/compare_tti_vs_sigma.py` &
/// `tti_vs_direct_sigma.json` on BOTH in-tree LLVM 11 and ROCm 6.3.4 LLVM 18):
///   - `TCK_CodeSize` disagrees on 35/54 cases: falls back to `TCC_Basic = 1`
///     for EVERY select regardless of type, vector width, or constant operands.
///   - `TCK_RecipThroughput` disagrees on 33/54 cases:
///       * `i1 (var, var)`: TTI returns 1 vs real gfx906 lowering 5 (3 for zext)
///       * `i1 (const, const)`: TTI returns 1 vs real 0 (folds away)
///       * 64-bit scalars (`i64`, `double`, 64-bit ptr): TTI returns 1 vs real
///         2-3 (gfx906 only has 32-bit `v_cndmask_b32`)
///       * Non-inline literal constants (`var/lit`, `lit/lit`): TTI is operand-
///         blind (returns 1) vs real 2-5 (`v_mov_b32` materializations)
///       * Float vectors: `<2xf32>` TTI=1 vs real 2; `<4xf32>` TTI=1 vs real 4;
///         `<2xf64>` TTI=2 vs real 4 (only `<2xi32>`/`<4xi32>` match).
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
  // Note on raw kernel-delta reconciliation vs gfx906_sigma_results.json:
  //   * ptr_global_64 (var, var): DARMCostModel uses 2.0 (exact 2x
  //     v_cndmask_b32); raw kernel delta +3 includes +1 s_nop 0 hazard pad.
  //   * double (var, 1.0): DARMCostModel uses 3.0 (v_mov_b32 0x3ff00000 +
  //     2x v_cndmask_b32, since 0x3ff00000 is not a 32-bit inline literal);
  //     raw kernel delta +4 includes +1 s_waitcnt scheduling split.
  //   * ptr_priv_32 (var, var): DARMCostModel uses 1.0 (1x v_cndmask_b32);
  //     straight-line raw delta +2 includes +1 split s_waitcnt (in_div_br = +1).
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

/// Per-target empirical instruction weight table W (machine instruction count
/// per wavefront execution, 1:1 aligned with rocprof TOTAL_INSTS and the
/// measured SelectSigmaTable / kappa constants).
///
/// AMDGPU (gfx906) values are derived directly from hardware instruction
/// expansion via `experiments/w_microbench/measure_gfx906_w.py`
/// (ROCm 6.3.4 `opt -O3 + llc -O3 -mcpu=gfx906` + `ocml.bc`, 418 straight-line
/// & divergent-branch kernel pairs; raw results in
/// `experiments/w_microbench/gfx906_w_results.json`).
///
/// Key measurement notes:
///   - Uniform SALU/SMEM instructions execute once per wavefront and increment
///     rocprof TOTAL_INSTS by 1 (identical to VALU/VMEM), so no uniform 0.2x
///     discount is applied.
///   - No CoalesceBonus: memory-transaction coalescing is not an instruction
///     count; the saved load/store instruction is already counted by W.
///   - Instructions with internal branches/loops (i64 div/rem, frem, OCML
///     sin/cos/pow/pown, system-scope global atomicrmw max) use their measured
///     static ISA count as an approximation (documented in KNOWN_ISSUES.md).
///   - Context folding: constant-offset GEPs feeding only load/store/atomic
///     pointer operands fold to 0; fneg/fabs feeding only FP arithmetic/compare
///     instructions supporting AMDGPU source modifiers fold to 0.
///
/// NVPTX values preserve the pre-v4.1 heuristic and are explicitly marked
/// UNMEASURED on NVPTX hardware.
struct InstWeightTable {
  // Load / store (non-scratch per <=128-bit op; scratch per 32-bit word)
  double MemOpGlobalFlatLDSConst = 1.0;
  double MemOpScratchPer32b = 1.0;

  // Atomics (LDS & native global ops; system-scope global max/min CAS loop)
  double AtomicNative = 1.0;
  double AtomicGlobalSysMax32 = 11.0;
  double AtomicGlobalSysMax64 = 14.0;

  // Integer ALU
  double IntAlu32 = 1.0;
  double IntAlu64 = 2.0;
  double IntShift64 = 1.0; // native v_lshlrev/lshrrev/ashrrev_b64
  double IntMul32 = 1.0;   // v_mul_lo_u32
  double IntMul64 = 4.0;   // v_mad_u64_u32 + 2*v_mul_lo_u32 + v_add3_u32
  double IntUDiv32 = 19.0;
  double IntSDiv32 = 28.0;
  double IntURem32 = 17.0;
  double IntSRem32 = 25.0;
  double IntUDiv64 = 123.0;
  double IntSDiv64 = 138.0;
  double IntURem64 = 120.0;
  double IntSRem64 = 134.0;

  // Floating-point ALU & div/rem
  double FPAlu = 1.0; // f16/f32/f64 add/sub/mul/standalone-fneg
  double FPDiv16 = 4.0;
  double FPDiv32 = 11.0;
  double FPDiv64 = 11.0;
  double FPRem32 = 59.0; // OCML fmod_f32
  double FPRem64 = 72.0; // OCML fmod_f64

  // Compare
  double Cmp = 1.0;

  // Casts
  double ZExtSExt = 1.0;
  double TruncToI1 = 2.0; // v_and_b32 + v_cmp_eq_u32
  double TruncOther = 0.0;
  double FPToInt32 = 1.0;
  double FP32ToInt64 = 13.0;
  double FP64ToInt64 = 9.0;
  double Int32ToFP = 1.0;
  double Int64ToFP32 = 12.0;
  double Int64ToFP64 = 4.0;
  double FPExtTrunc = 1.0;
  double ZeroCostCast = 0.0; // bitcast, ptrtoint, inttoptr
  double AscScratchToFlat = 1.0;
  double AscFlatToLDSOrScratch = 2.0;

  // GEP
  double GepConstFolded = 0.0;
  double GepConst32 = 1.0;
  double GepConst64 = 2.0;
  double GepVar32 = 1.0;
  double GepVar64 = 3.0;
  double GepVarConstAS = 4.0;

  // Intrinsics & OCML device math
  double Fma = 1.0;
  double FabsStandalone = 1.0;
  double Copysign = 2.0;
  double MinMaxNNan = 1.0;
  double MinMaxIEEE = 3.0;
  double SqrtIntr32 = 18.0;
  double SqrtOCML32 = 20.0;
  double Sqrt64 = 23.0;
  double Exp2F32 = 9.0;
  double Exp2F64 = 52.0;
  double Log2F32 = 9.0;
  double Log2F64 = 96.0;
  double ExpF32 = 17.0;
  double ExpF64 = 54.0;
  double LogF32 = 17.0;
  double LogF64 = 105.0;
  double SinF32 = 138.0;
  double SinF64 = 180.0;
  double CosF32 = 136.0;
  double CosF64 = 180.0;
  double PownF32 = 166.0;
  double PownF64 = 230.0;
  double PowF32 = 178.0;
  double PowF64 = 257.0;
  double GenericIntrinsic = 1.0;
  double GenericCall = 10.0;

  bool UseLegacyNVPTX = false;

  static InstWeightTable forGFX906() { return InstWeightTable{}; }

  // NVPTX: unmeasured legacy fallback.
  static InstWeightTable forNVPTXLegacy() {
    InstWeightTable T;
    T.UseLegacyNVPTX = true;
    return T;
  }
};

/// Unified IR-level cost terms shared across all three optimization layers
/// (Stage-1 ILP, Stage-2 B2B, and Region-level B2B/R2R/B2R).
///
/// Every term is priced in normalized 32-bit VALU units (1.0 = one 32-bit
/// VALU / v_cndmask_b32 on gfx906) and derived from hardware instruction
/// lowering measurements (`experiments/sigma_microbench/`):
///   - MergedBenefit:          sum of merged instruction weights W (measured ISA)
///   - SelectCost:             sum of sigma(A, B) for data, exit-PHI, & branch
///                             selects (r2r.cond.sel / B2R ExtraCondBr / RMW)
///   - GuardSegmentCost:       kappa1 * Num1Way + kappa2 * Num2Way (including
///                             B2R GuardedBBs & R2R exit mismatch) + B2R
///                             SafeRMW scratch-load overhead
///   - FlipXorCost:            non-foldable r2r.flip.cond xor cost (0.0 for
///                             CmpInst/Constant, 1.0 for s_xor_b64)
///   - EliminatedBranchCredit: kappa2 when an outer 2-way divergent branch is
///                             eliminated (canonical diamond B2B, R2R, B2R)
struct DARMCostTerms {
  double MergedBenefit = 0.0;
  double SpecCost = 0.0;
  double SelectCost = 0.0;
  double GuardSegmentCost = 0.0;
  double FlipXorCost = 0.0;
  double EliminatedBranchCredit = 0.0;

  void addScaled(const DARMCostTerms &Other, double Scale) {
    MergedBenefit += Scale * Other.MergedBenefit;
    SpecCost += Scale * Other.SpecCost;
    SelectCost += Scale * Other.SelectCost;
    GuardSegmentCost += Scale * Other.GuardSegmentCost;
    FlipXorCost += Scale * Other.FlipXorCost;
    EliminatedBranchCredit += Scale * Other.EliminatedBranchCredit;
  }
};

/// GPU cost-model parameters (all units normalized to 1.0 = one 32-bit VALU
/// throughput unit). Continuous register-pressure terms, SpecCost, and all 8
/// ablated register/speculation gates were removed in U1b after empirical
/// ablation across all 33 configs.
enum class DARMCostMode { Cycles, Insts };
enum class GlobalLoadTier { L2, L1, HBM };

struct DARMCostModel {
  // --- Active mode & per-function occupancy (v4.3 cycle model) ---
  DARMCostMode Mode = DARMCostMode::Cycles;
  GlobalLoadTier LoadTier = GlobalLoadTier::L2;
  double ActiveOccupancy = 4.0; // Effective gfx906 waves/SIMD in [1.0, 8.5333]

  // --- Core per-operation / CFG-split cost constants ---
  double CostSelectUnit = 1.0;        // Cost per 32-bit divergent select (v_cndmask_b32)
  double CostSplit1Way = 4.0;         // AMDGPU EXEC-mask + branch cost for a 1-way if split (kappa1)
  double CostSplit2Way = 7.0;         // AMDGPU EXEC-mask + branch cost for a 2-way if-else split (kappa2)
  double MinNetGainThreshold = 0.0;   // Minimum GPU NetGain required to commit (strict > 0 when 0.0)
  // Empirically measured gfx906 scratch load overhead per 32-bit word for B2R
  // SafeRMWStore (`rr.redun.load`: buffer_load_dword + s_waitcnt + hazard = 3.0;
  // plus rr.store.sel sigma = 1.0 -> 4.0 total for i32, 8.0 for i64 vs measured +4/+9).
  double SafeRMWLoadPer32bWord = 3.0;
  // Empirically measured gfx906 cost for non-foldable `xor i1 %c, true`
  // (s_xor_b64 = 1.0; 0.0 when operand is CmpInst or Constant).
  double NonFoldableFlipXorCost = 1.0;

  // --- Pure diamond / ladder branchless flattening knobs ---
  bool EnablePureDiamondFlatten = true; // Enable bottom-up branchless flattening of pure diamonds
  unsigned PureFlatMaxBlockInsts = 96;  // Max non-terminator insts in a block after flattening
  unsigned PureFlatMaxSelects = 8;      // Max non-trivial PHI selects per flattened pure branch
  double PureFlatBranchBenefit = 8.0;   // EXEC-mask + branch elimination benefit for pure flattening

  // --- Solver structural knobs ---
  unsigned MaxBranchSplitsPerBlock = 16;// Max guarded branch segments HMAX per B2B merge
  bool EnableBranchCoalescing = true;   // Coalesce legally reorderable fragmented BRANCH segments
  unsigned LagrangianMaxIters = 50;     // Max Polyak subgradient iterations in LagFlow solver

  /// Single canonical objective function shared by Stage-1 ILP, Stage-2 B2B,
  /// and Region-level B2B/R2R/B2R evaluation (in dynamic wavefront-count units):
  ///   MergedBenefit - SpecCost - SelectCost - GuardSegmentCost - FlipXorCost
  ///   + EliminatedBranchCredit
  double evaluate(const DARMCostTerms &T) const {
    return T.MergedBenefit - T.SpecCost - T.SelectCost - T.GuardSegmentCost -
           T.FlipXorCost + T.EliminatedBranchCredit;
  }

  /// Profitability predicate against "do not merge" (0.0 when threshold == 0.0,
  /// or >= MinNetGainThreshold when an explicit positive margin is configured).
  bool isProfitableGain(double Gain) const {
    if (MinNetGainThreshold <= 0.0)
      return Gain > 1e-9;
    return Gain >= MinNetGainThreshold;
  }

  /// Empirical scratch-load cost for B2R predicated RMW (`rr.redun.load`).
  double getSafeRMWLoadCost(Type *ValTy, const DataLayout &DL,
                            bool IsNVPTX = false) const;

  /// Empirical select cost for B2R predicated RMW (`rr.store.sel`:
  /// select i1 %div, T %old_var, T %new_val).
  double getSafeRMWSelectCost(const Value *NewVal, const DataLayout &DL,
                              bool IsNVPTX = false) const;

  /// Empirical cost of `r2r.cond.sel` and `r2r.flip.cond` emitted by
  /// `RegionMelder::setOperendsForBr` for an internal conditional branch.
  /// Adds select cost to OutSelectCost and non-foldable xor cost to OutFlipXorCost.
  void addR2RBranchCondCost(const Value *LeftCond, const Value *RightCond,
                            bool IsFlipped, bool CondsMerged,
                            const DataLayout &DL, bool IsNVPTX,
                            double &OutSelectCost,
                            double &OutFlipXorCost) const;

  /// Single canonical select cost sigma(A, B) shared by ILP (Stage-1),
  /// Stage-2 breakdown, Region layer, and B3 audit. Uses the empirically
  /// derived gfx906 table on AMDGPU and the unmeasured legacy fallback on NVPTX.
  double getSelectCost(const Value *A, const Value *B, const DataLayout &DL,
                       bool IsNVPTX = false) const;

  /// Single canonical instruction weight W(I) shared by Stage-1 ILP, Stage-2
  /// B2B, pure-diamond flattening, MultiWay hoisting, and upper-bound pruning.
  /// Measured in gfx906 machine instruction counts via
  /// `experiments/w_microbench/measure_gfx906_w.py` (unmeasured legacy fallback
  /// on NVPTX).
  double getInstructionWeight(const Instruction *I, const DataLayout &DL,
                              bool IsNVPTX = false) const;

  /// Helper: returns true iff 32-bit word W can be encoded directly as an
  /// AMDGPU inline constant operand in v_cndmask_b32 (int [-16, 64] or IEEE-754
  /// f32 +-0.5, +-1.0, +-2.0, +-4.0).
  static bool isAMDGPUInline32bWord(uint32_t W);
};

/// Set / query the active function's baseline gfx906 occupancy (waves/SIMD in
/// [1.0, 8.5333]) used by v4.3 cycle-mode latency & branch cost lookup.
void setActiveFunctionOccupancy(double Occ);
double getActiveFunctionOccupancy();

/// Returns the active DARMCostModel populated from CLI options and active
/// function occupancy.
const DARMCostModel &getDARMCostModel();

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_DARMCOSTMODEL_H
