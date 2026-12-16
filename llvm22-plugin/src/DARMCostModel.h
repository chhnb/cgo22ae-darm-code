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

class DominatorTree;
class PostDominatorTree;

/// Target `select` lowering cost table normalized so that
/// `select i32 (var, var)` = 1.0 (one `v_cndmask_b32` on gfx906).
struct SelectSigmaTable {
  // i1 select costs: var/var, var/const, const/const.
  double I1VarVar = 5.0;
  double I1VarConst = 1.0;
  double I1ConstConst = 0.0;

  // Non-i1 select costs per 32-bit word and non-inline constant materialization.
  double PerDiffering32bWord = 1.0;
  double PerNonInline32bConstWord = 1.0;
  double PtrVarConstExtra = 1.0;

  static SelectSigmaTable forGFX906() { return SelectSigmaTable{}; }
};

/// Target instruction weight table W (machine instruction count per wavefront
/// execution, used in `-darm-cost-mode=insts`).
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

  static InstWeightTable forGFX906() { return InstWeightTable{}; }
};

/// Unified IR-level cost terms shared across Stage-1 ILP, Stage-2 B2B, and
/// Region/Multi-way evaluation.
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
/// throughput unit).
enum class DARMCostMode { Cycles, Insts };
enum class GlobalLoadTier { L2, L1, HBM };
enum class TargetProfile { GFX906, GFX1100 };

struct DARMCostModel {
  // --- Active mode & model occupancy ---
  DARMCostMode Mode = DARMCostMode::Cycles;
  GlobalLoadTier LoadTier = GlobalLoadTier::L2;
  TargetProfile Profile = TargetProfile::GFX906;
  double ActiveOccupancy = 2.0; // Fixed gfx906 model occupancy waves/SIMD in [1.0, 8.5333]

  // --- Core per-operation / CFG-split cost constants ---
  double CostSelectUnit = 1.0;        // Cost per 32-bit divergent select (v_cndmask_b32)
  double CostSplit1Way = 4.0;         // AMDGPU EXEC-mask + branch cost for a 1-way if split (kappa1)
  double CostSplit2Way = 7.0;         // AMDGPU EXEC-mask + branch cost for a 2-way if-else split (kappa2)
  // Cost of a segment whose payload is expected to keep an EXECZ skip.
  double CostRetainedSplit1Way = 4.0;
  double CostRetainedSplit2Way = 7.0;
  static constexpr unsigned GuardSkipThreshold = 12;

  /// Add per-instruction scores for the payload of one guard segment.
  /// A score of at least GuardSkipThreshold predicts a retained EXECZ skip.
  static unsigned guardInstructionScore(const Instruction &I);

  double guardSegmentCost(unsigned Score, bool TwoWay) const {
    if (Score >= GuardSkipThreshold)
      return TwoWay ? CostRetainedSplit2Way : CostRetainedSplit1Way;
    return TwoWay ? CostSplit2Way : CostSplit1Way;
  }

  /// Credit for eliminating a 2-way divergent branch whose arms are LeftBB and
  /// RightBB (canonical B2B diamond), symmetric with guardSegmentCost().
  double outerDiamondCredit(const BasicBlock *LeftBB,
                            const BasicBlock *RightBB) const;

  /// Credit for eliminating a 2-way divergent branch at DivBB, symmetric with
  /// guardSegmentCost() over the blocks strictly inside [DivBB, IPDom).
  double outerBranchCredit(const BasicBlock *DivBB, const DominatorTree *DT,
                           const PostDominatorTree *PDT) const;

  double MinNetGainThreshold = 0.0;   // Minimum GPU NetGain required to commit (strict > 0 when 0.0)
  // Scratch load overhead per 32-bit word for B2R predicated RMW.
  double SafeRMWLoadPer32bWord = 3.0;
  // Cost for non-foldable `xor i1 %c, true` (`s_xor_b64`).
  double NonFoldableFlipXorCost = 1.0;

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

  /// Scratch/LDS load cost for B2R predicated RMW (`rr.redun.load`).
  double getSafeRMWLoadCost(Type *ValTy, const DataLayout &DL,
                            unsigned AS = 5) const;

  /// Select cost for B2R predicated RMW (`rr.store.sel`).
  double getSafeRMWSelectCost(const Value *NewVal, const DataLayout &DL) const;

  /// Cost of `r2r.cond.sel` and `r2r.flip.cond` emitted by
  /// `RegionMelder::setOperendsForBr` for an internal conditional branch.
  void addR2RBranchCondCost(const Value *LeftCond, const Value *RightCond,
                            bool IsFlipped, bool CondsMerged,
                            const DataLayout &DL, double &OutSelectCost,
                            double &OutFlipXorCost) const;

  /// Select lowering cost sigma(A, B).
  double getSelectCost(const Value *A, const Value *B,
                       const DataLayout &DL) const;

  /// Per-instruction weight W(I) in cycles or instruction counts.
  double getInstructionWeight(const Instruction *I, const DataLayout &DL) const;

  /// Helper: returns true iff 32-bit word W can be encoded directly as an
  /// AMDGPU inline constant operand in v_cndmask_b32 (int [-16, 64] or IEEE-754
  /// f32 +-0.5, +-1.0, +-2.0, +-4.0).
  static bool isAMDGPUInline32bWord(uint32_t W);
};

/// Returns a DARMCostModel snapshot populated from CLI options.
DARMCostModel getDARMCostModel();

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_DARMCOSTMODEL_H
