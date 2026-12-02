//===- DARMCostModel.cpp - Centralized GPU Cost Model Options ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "DARMCostModel.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/Type.h"

using namespace llvm;

namespace {

// --- Core per-operation / CFG-split cost constants ---
cl::opt<double> OptCostSelectUnit(
    "darm-cost-select", cl::init(1.0), cl::Hidden,
    cl::desc("Normalized cost per 32-bit divergent select (v_cndmask_b32)"));

cl::opt<double> OptCostSplit1Way(
    "darm-cost-split-1way", cl::init(4.0), cl::Hidden,
    cl::desc("Normalized AMDGPU EXEC mask + branch cost for a 1-way if split"));

cl::opt<double> OptCostSplit2Way(
    "darm-cost-split-2way", cl::init(7.0), cl::Hidden,
    cl::desc("Normalized AMDGPU EXEC mask + branch cost for a 2-way if-else split"));

cl::opt<double> OptCostSpecFactor(
    "darm-cost-spec-factor", cl::init(0.25), cl::Hidden,
    cl::desc("Resource overhead factor for speculating safe pure I-G insts"));

cl::opt<double> OptCostRegWeight(
    "darm-cost-reg-weight", cl::init(0.5), cl::Hidden,
    cl::desc("Per-VGPR penalty weight for peak live register pressure delta"));

cl::opt<int> OptRegDeltaThreshold(
    "darm-reg-delta-thresh", cl::init(4), cl::Hidden,
    cl::desc("VGPR delta above which steep occupancy penalty applies"));

cl::opt<double> OptMinNetGainThreshold(
    "darm-min-net-gain", cl::init(1.0), cl::Hidden,
    cl::desc("Minimum GPU NetGain required to commit a B2B merge"));

// --- Pure diamond / ladder branchless flattening knobs ---
cl::opt<bool> OptEnablePureDiamondFlatten(
    "darm-enable-pure-diamond-flatten", cl::init(true), cl::Hidden,
    cl::desc("Enable bottom-up branchless flattening of divergent pure "
             "diamonds and multi-way GEP/ALU ladders in DDG mode"));

cl::opt<unsigned> OptPureFlatMaxBlockInsts(
    "darm-pure-flat-max-insts", cl::init(96), cl::Hidden,
    cl::desc("Maximum non-terminator instructions in a block after pure "
             "diamond/ladder flattening"));

cl::opt<unsigned> OptPureFlatMaxSelects(
    "darm-pure-flat-max-selects", cl::init(8), cl::Hidden,
    cl::desc("Maximum non-trivial PHI selects per flattened pure branch"));

cl::opt<double> OptPureFlatBranchBenefit(
    "darm-pure-flat-branch-benefit", cl::init(8.0), cl::Hidden,
    cl::desc("AMDGPU EXEC-mask + branch elimination benefit for pure "
             "diamond/ladder flattening"));

// --- Coalescing, speculation, VGPR occupancy & scheduler knobs ---
cl::opt<double> OptCoalesceBonusWeight(
    "darm-coalesce-bonus", cl::init(3.0), cl::Hidden,
    cl::desc("Bonus for merging memory ops on the same underlying object"));

cl::opt<double> OptMaxSpecPureCost(
    "darm-max-spec-cost", cl::init(4.0), cl::Hidden,
    cl::desc("Max base cost of a pure instruction eligible for speculation"));

cl::opt<int> OptSpecVGPRCap(
    "darm-spec-vgpr-cap", cl::init(64), cl::Hidden,
    cl::desc("Live VGPR cap above which consumer-first scheduling throttles new defs"));

cl::opt<int> OptMaxBlockVGPRPeak(
    "darm-max-block-vgpr-peak", cl::init(64), cl::Hidden,
    cl::desc("AMDGPU VGPR occupancy cliff threshold for legacy fallback"));

cl::opt<bool> OptEnableOccupancyAwareCost(
    "darm-enable-occupancy-cost", cl::init(true), cl::Hidden,
    cl::desc("Enable function-wide live-in VGPR + AMDGPU occupancy-tier drop "
             "penalty in DDG NetGain model"));

cl::opt<double> OptOccDropWeight(
    "darm-occ-drop-weight", cl::init(80.0), cl::Hidden,
    cl::desc("Penalty multiplier for fractional AMDGPU waves/SIMD occupancy drop"));

cl::opt<bool> OptProtectHotLoopColdPath(
    "darm-protect-hot-loop-cold-path", cl::init(true), cl::Hidden,
    cl::desc("Guard cold LoopDepth==0 merges in kernels containing hot loops "
             "from inflating global VGPR allocation and hurting loop occupancy"));

cl::opt<unsigned> OptMaxBranchSplitsPerBlock(
    "darm-max-branch-splits", cl::init(16), cl::Hidden,
    cl::desc("Reject a single B2B merge if it shatters 1 divergent branch "
             "into more than this many EXEC-mask branch splits"));

cl::opt<bool> OptEnableBranchCoalescing(
    "darm-coalesce-branches", cl::init(true), cl::Hidden,
    cl::desc("Coalesce legally reorderable fragmented BRANCH segments using "
             "exact DDG reachability partitioning"));

cl::opt<unsigned> OptLagrangianMaxIters(
    "darm-lag-iters", cl::init(50), cl::Hidden,
    cl::desc("Max Polyak subgradient iterations in LagrangianFlowMatcher"));

// --- Experimental / ablation overrides ---
cl::opt<double> OptSpecAlpha(
    "darm-lag-spec-alpha", cl::init(0.0), cl::Hidden,
    cl::desc("SpecCost coefficient alpha_spec in Stage-1 objective (frozen 0.0)"));

cl::opt<int> OptMaxBlockVGPRDelta(
    "darm-max-block-vgpr-delta", cl::init(0), cl::Hidden,
    cl::desc("If >0, reject B2B merges whose Stage-2 VGPR peak delta exceeds "
             "this cap (used by kernel-level llc occupancy selector)"));

} // namespace

const DARMCostModel &llvm::getDARMCostModel() {
  static DARMCostModel M;
  M.CostSelectUnit = OptCostSelectUnit;
  M.CostSplit1Way = OptCostSplit1Way;
  M.CostSplit2Way = OptCostSplit2Way;
  M.CostSpecFactor = OptCostSpecFactor;
  M.CostRegWeight = OptCostRegWeight;
  M.RegDeltaThreshold = OptRegDeltaThreshold;
  M.MinNetGainThreshold = OptMinNetGainThreshold;
  M.EnablePureDiamondFlatten = OptEnablePureDiamondFlatten;
  M.PureFlatMaxBlockInsts = OptPureFlatMaxBlockInsts;
  M.PureFlatMaxSelects = OptPureFlatMaxSelects;
  M.PureFlatBranchBenefit = OptPureFlatBranchBenefit;
  M.CoalesceBonusWeight = OptCoalesceBonusWeight;
  M.MaxSpecPureCost = OptMaxSpecPureCost;
  M.SpecVGPRCap = OptSpecVGPRCap;
  M.MaxBlockVGPRPeak = OptMaxBlockVGPRPeak;
  M.EnableOccupancyAwareCost = OptEnableOccupancyAwareCost;
  M.OccDropWeight = OptOccDropWeight;
  M.ProtectHotLoopColdPath = OptProtectHotLoopColdPath;
  M.MaxBranchSplitsPerBlock = OptMaxBranchSplitsPerBlock;
  M.EnableBranchCoalescing = OptEnableBranchCoalescing;
  M.LagrangianMaxIters = OptLagrangianMaxIters;
  M.SpecAlpha = OptSpecAlpha;
  M.MaxBlockVGPRDelta = OptMaxBlockVGPRDelta;
  return M;
}

bool DARMCostModel::isAMDGPUInline32bWord(uint32_t W) {
  int32_t SW = static_cast<int32_t>(W);
  if (SW >= -16 && SW <= 64)
    return true;
  // AMDGPU 32-bit inline FP literals: +-0.5, +-1.0, +-2.0, +-4.0
  uint32_t AbsW = W & 0x7FFFFFFFu;
  return AbsW == 0x3F000000u || AbsW == 0x3F800000u ||
         AbsW == 0x40000000u || AbsW == 0x40800000u;
}

static int getTypeVGPRSlots(Type *Ty, const DataLayout &DL) {
  if (!Ty || Ty->isVoidTy() || Ty->isMetadataTy() || Ty->isLabelTy() ||
      Ty->isIntegerTy(1))
    return 0;
  if (auto *PT = dyn_cast<PointerType>(Ty)) {
    unsigned Bits = DL.getPointerSizeInBits(PT->getAddressSpace());
    return std::max(1, static_cast<int>((Bits + 31) / 32));
  }
  unsigned Bits = static_cast<unsigned>(DL.getTypeSizeInBits(Ty));
  if (Bits == 0)
    return 1;
  return std::max(1, static_cast<int>((Bits + 31) / 32));
}

static bool extractConst32bWords(const Value *V, int Slots,
                                 SmallVectorImpl<uint32_t> &Words) {
  if (auto *CI = dyn_cast<ConstantInt>(V)) {
    if (CI->getBitWidth() <= 64) {
      uint64_t U = CI->getZExtValue();
      for (int K = 0; K < Slots; ++K)
        Words.push_back(static_cast<uint32_t>((U >> (32 * K)) & 0xFFFFFFFFu));
      return true;
    }
  } else if (auto *CFP = dyn_cast<ConstantFP>(V)) {
    APInt AI = CFP->getValueAPF().bitcastToAPInt();
    if (AI.getBitWidth() <= 64) {
      uint64_t U = AI.getZExtValue();
      for (int K = 0; K < Slots; ++K)
        Words.push_back(static_cast<uint32_t>((U >> (32 * K)) & 0xFFFFFFFFu));
      return true;
    }
  } else if (isa<ConstantPointerNull>(V)) {
    for (int K = 0; K < Slots; ++K)
      Words.push_back(0u);
    return true;
  }
  return false;
}

double DARMCostModel::getSelectCost(const Value *A, const Value *B,
                                    const DataLayout &DL,
                                    bool IsNVPTX) const {
  if (!A || !B)
    return 0.0;
  Type *Ty = A->getType();
  SelectSigmaTable Tbl = IsNVPTX ? SelectSigmaTable::forNVPTXLegacy()
                                 : SelectSigmaTable::forGFX906();

  if (Ty->isIntegerTy(1)) {
    if (Tbl.UseLegacyNVPTX)
      return Tbl.I1VarVar * CostSelectUnit; // NVPTX: unmeasured legacy (0.5)
    bool CA = isa<Constant>(A);
    bool CB = isa<Constant>(B);
    if (CA && CB)
      return Tbl.I1ConstConst * CostSelectUnit; // 0.0
    if (CA || CB)
      return Tbl.I1VarConst * CostSelectUnit;   // 1.0
    // 5.0 when feeding br/select (2x v_cndmask(0,1) + v_cndmask + v_and +
    // v_cmp_eq); note: 3.0 if sole consumer is zext.
    return Tbl.I1VarVar * CostSelectUnit;
  }

  int Slots = std::max(1, getTypeVGPRSlots(Ty, DL));
  if (Tbl.UseLegacyNVPTX)
    return Slots * Tbl.PerDiffering32bWord * CostSelectUnit;

  bool CA = isa<Constant>(A);
  bool CB = isa<Constant>(B);
  SmallVector<uint32_t, 4> WA, WB;
  bool HasA = CA && extractConst32bWords(A, Slots, WA);
  bool HasB = CB && extractConst32bWords(B, Slots, WB);

  if (HasA && HasB) {
    int DiffWords = 0;
    int NonInlWords = 0;
    for (int K = 0; K < Slots; ++K) {
      if (WA[K] != WB[K]) {
        ++DiffWords;
        if (!isAMDGPUInline32bWord(WA[K]))
          ++NonInlWords;
        if (!isAMDGPUInline32bWord(WB[K]))
          ++NonInlWords;
      }
    }
    return (DiffWords * Tbl.PerDiffering32bWord +
            NonInlWords * Tbl.PerNonInline32bConstWord) *
           CostSelectUnit;
  }

  if (HasA || HasB) {
    const auto &W = HasA ? WA : WB;
    int NonInlWords = 0;
    for (int K = 0; K < Slots; ++K)
      if (!isAMDGPUInline32bWord(W[K]))
        ++NonInlWords;
    return (Slots * Tbl.PerDiffering32bWord +
            NonInlWords * Tbl.PerNonInline32bConstWord) *
           CostSelectUnit;
  }

  // Non-null pointer ConstantExpr (e.g. static LDS GEP):
  //   - (var, const_ptr): v_mov_b32 + v_cndmask_b32 (measured +2 on gfx906)
  //   - (const_ptr, const_ptr): ds_read2 + v_cndmask_b32 (measured +1 on gfx906)
  if (Ty->isPointerTy() && (CA ^ CB))
    return (Slots * Tbl.PerDiffering32bWord + Tbl.PtrVarConstExtra) *
           CostSelectUnit;

  return Slots * Tbl.PerDiffering32bWord * CostSelectUnit;
}
