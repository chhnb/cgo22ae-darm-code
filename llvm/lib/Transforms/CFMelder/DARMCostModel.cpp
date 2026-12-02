//===- DARMCostModel.cpp - Centralized GPU Cost Model Options ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "DARMCostModel.h"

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
