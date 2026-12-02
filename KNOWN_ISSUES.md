# Known Objective Discrepancies & Hardcoded Constants (`KNOWN_ISSUES.md`)

This document inventories all known scoring discrepancies across the three optimization layers
(Stage-1 block-pair objective, Stage-2 `B2BCostBreakdown::getNetGain()`, and Region-level
`RegionMelder::evaluateMergeGain()`) as well as hardcoded magic constants in CFMelder.

> **Policy for `refactor/unified-pipeline`:** None of these discrepancies or constants are modified
> during the structural refactor so that Commit A preserves byte-exact IR equivalence with
> `exp/full-ilp`. They serve as the exact checklist for the next stage (unified cost/objective
> modeling).

---

## 1. Cross-Layer Objective Discrepancies (Unfixed by Design in This Refactor)

| # | Discrepancy | Affected Layers & Exact Locations | Impact / Notes |
|---|---|---|---|
| **1** | **B2R double-charges $\kappa_1 \cdot \text{TotalSplits}$** | `RegionMelder.cpp:969–970` (`B2RNetGain = MatchLoopW * Plan.Cost.getNetGain() + DivLoopW * (Split2W - RepCost) - Split1W * TotalSplits`) vs `DDGB2BMelder.cpp:2622–2626` (`Plan.Cost.SplitCostDelta` already deducts `CostSplit1Way * NumBranch1Way + CostSplit2Way * NumBranch2Way`) | Internal guarded splits inside a B2R block pair are charged once inside `Plan.Cost.getNetGain()` (weighted by `MatchLoopW`) and a second time as `-Split1W * TotalSplits` in `RegionMelder`. |
| **2** | **Stage-1 $\alpha_{\text{spec}}=0$ vs Stage-2 `SpecCost = 0.25 * W`** | `DARMCostModel.h:47` (`SpecAlpha = 0.0`) & `LagrangianFlowMatcher.h:1566` vs `DDGB2BMelder.cpp:2575–2583` (`Cost.SpecCost += CM.CostSpecFactor * getInstructionBenefit(...)`, `CostSpecFactor = 0.25`) | Stage-1 (both Full ILP and LagFlow) does not penalize speculating unmatched pure instructions, whereas Stage-2 `getNetGain()` deducts `0.25 * W_i` per speculated instruction. |
| **3** | **Stage-1 omits VGPR / occupancy pressure that Stage-2 & B2R gate on** | Stage-1 (`LagrangianFlowMatcher.h` / `FullILPSolver.cpp`): no register pressure term; Stage-2 (`DDGB2BMelder.cpp:2629–2703`): piecewise-linear `VGPRDelta`, `LiveAcrossVGPR` occupancy-tier drop, `HighPressureFloor` penalty, and `ProtectHotLoopColdPath`; Region B2R (`RegionMelder.cpp:973–982`): `HighPressureSplitCliff` & `MultiTierOccDropReject` | Offline cost-model fidelity study (21 differing blocks) showed $\rho(\Delta\text{Obj}, \Delta\text{VGPR}) \approx +0.52 \text{ to } +0.66$; Stage-1 rewards aggressive merging that can inflate VGPRs (`+42/+49/+68` on `rsbench`/`lud_bs8`/`lud_bs16`, and `+7` on `pcm_bs32`). |
| **4** | **Exit PHI external selects (`UnmodeledExitSel`) only counted in Stage-2** | Stage-1 (`LagrangianFlowMatcher.h:1553–1554`): only registers `MergePhiSeedSet` (instructions defined inside `LeftBB`/`RightBB`); Stage-2 (`DDGB2BMelder.cpp:2608–2616`): charges `chargeSelect` for all `MergeBB` PHIs including externally defined values and constants | Constant offset (`UnmodeledExitSel`) between Stage-1 objective and Stage-2 `SelectCost` on canonical diamonds; does not affect Stage-1 `argmax`, but shifts profitability margin near `MinNetGainThreshold`. |
| **5** | **NVPTX `+0.75` non-inline constant select surcharge skipped only in Stage-2** | Stage-2 (`DDGB2BMelder.cpp:2464–2466`): `if (!IsNVPTXTarget && ...)` skips `+0.75 * CostSelectUnit` on NVPTX; Stage-1 (`LagrangianFlowMatcher.h:1474–1476`): always applies `+0.75 * CostSelectUnit` regardless of target triple | No effect on AMDGPU (`gfx906`), but creates a target-specific Stage-1/Stage-2 mismatch on NVPTX targets. |
| **6** | **Stage-1 `PosPen` tie-breaker absent in Stage-2; Loop-depth weighting only in Region layer** | Stage-1 (`LagrangianFlowMatcher.h:1564`): `-1e-4 * |u/NL - v/NR|`; Region (`RegionMelder.cpp:849, 873, 963–965`): `w_loop = 1 + 2 * LoopDepth` | `PosPen` is a $10^{-4}$ tie-breaker; `w_loop` scales B2B/R2R/B2R scores at the region level but is not passed into Stage-1/Stage-2 thresholds (`MinNetGainThreshold = 1.0`). |

---

## 2. Inventory of Hardcoded Constants (File & Line Numbers)

All line numbers reflect `refactor/unified-pipeline` (Commit B).

### 2.1 Region-Level Scoring & Gating (`llvm/lib/Transforms/CFMelder/RegionMelder.cpp`)

| Constant / Formula | Location | Purpose |
|---|---|---|
| `LoopW = 1.0 + 2.0 * LoopDepth` | `RegionMelder.cpp:849` (B2B), `:873` (R2R), `:963` (B2R div), `:965` (B2R match) | Loop-depth multiplier weighting block/region NetGain |
| `RegionNetGain -= 3.0` | `RegionMelder.cpp:884` | R2R penalty when exit blocks have multiple successors or mismatched unique successors |
| `TotalSplits >= 2 && SubPlanNetSum <= 0.0` | `RegionMelder.cpp:886` | R2R hard reject when $\ge 2$ inner splits are introduced without positive body gain |
| `RepCost = 0.5 * ExtraBlocks + Split1W * GuardedBBs + 0.5 * SafeRMWStores + 0.5 * ExtraCondBr` | `RegionMelder.cpp:960–961` | B2R region replication cost (`0.5` per extra block, predicated RMW store, extra conditional branch) |
| `TotalSplits > 2` (with `WavesNew <= 1` or `LiveAcrossVGPR >= HighPressureFloor`) | `RegionMelder.cpp:973–976` | B2R `HighPressureSplitCliff` hard reject |
| `TotalSplits >= 2 && DivBenefit < 25.0 * TotalSplits` | `RegionMelder.cpp:977–978` | B2R `SplitFragmentationReject` minimum benefit per split (`25.0`) |
| `WavesNew + 2 <= WavesOrig` | `RegionMelder.cpp:979–981` | B2R `MultiTierOccDropReject` ($\ge 2$ wave-tier occupancy drop) |

### 2.2 Stage-2 Block-Pair Scoring & Register Pressure (`llvm/lib/Transforms/CFMelder/DDGB2BMelder.cpp`)

| Constant / Formula | Location | Purpose |
|---|---|---|
| `W = 8.0` (calls/intrinsics), `18.0 / 6.0` (64-bit / 32-bit div/rem), `clamp(TCost, 0.5, 8.0)` | `DDGB2BMelder.cpp:710, 720, 773, 778` | Base instruction divergence weights `getInstructionBenefit()` |
| `LocalRegHeadroom = min(SpecVGPRCap - 4, max(PeakVGPROrig + 12, 16))` | `DDGB2BMelder.cpp:1561–1562` | Stage-2 scheduler local VGPR headroom bounds (`-4`, `+12`, floor `16`) |
| `0.5 * CostSelectUnit` (`i1` select) & `+0.75 * CostSelectUnit` (dual non-inline constant) | `DDGB2BMelder.cpp:1244, 1249, 2007, 2460, 2466` | Select cost scaling for `i1` predicates and non-inline constant pairs |
| `TailSlope = (EnableOccupancyAwareCost && DT && DivergentBB) ? 2.0 : 3.0` | `DDGB2BMelder.cpp:2630–2631` | Steep slope multiplier above `RegDeltaThreshold` |
| `TotalNew = TotalOrig + (VGPRDelta * 3 + 3) / 4` | `DDGB2BMelder.cpp:2654` | Conservative `0.75` scaling from block-local `VGPRDelta` to kernel-wide VGPRs |
| `OccMult = {1.50, 0.85, 0.50, 0.20}` for `WavesNew <= {1, 2, 4, >4}` | `DDGB2BMelder.cpp:2665–2668` | Occupancy-tier drop severity multiplier |
| `VGPRDelta * (CostRegWeight * 4.0)` | `DDGB2BMelder.cpp:2672` | Extra incremental penalty when `TotalOrig >= HighPressureFloor` |
| `TotalNew + 4 >= HotPeak` & `4.0 * OccDropWeight * max(0.20, Loss)` | `DDGB2BMelder.cpp:2683, 2692–2693` | Hot-loop cold-path VGPR protection margin (`+4`) and penalty (`4.0x`, floor `0.20`) |
| `(PeakVGPRNew - MaxBlockVGPRPeak) * (CostRegWeight * 8.0)` | `DDGB2BMelder.cpp:2700` | Legacy fallback cliff penalty (`8.0x`) when occupancy-aware cost is disabled |
| `HighPressureFloor = 100` (GCN/CDNA1) / `200` (CDNA2+/RDNA/NVPTX) | `DDGB2BMelder.cpp:396, 409, 419, 431, 443` & `DDGB2BMelder.h:111` | Architecture-specific high VGPR pressure floor |

### 2.3 Stage-1 Formulation & LagFlow Solver (`llvm/lib/Transforms/CFMelder/LagrangianFlowMatcher.h`)

| Constant / Formula | Location | Purpose |
|---|---|---|
| `0.5 * CostSelectUnit` & `+0.75 * CostSelectUnit` | `LagrangianFlowMatcher.h:1471, 1476` | Select weight $\sigma_s$ (mirrors Stage-2 except NVPTX guard) |
| `PosPen = 1e-4 * |u/NL - v/NR|` | `LagrangianFlowMatcher.h:1564` | Small positional tie-breaker favoring monotone instruction indices |
| `CertTol = max(1e-3, 1e-4 * |DualUB|)` | `LagrangianFlowMatcher.h:1318` | LagFlow primal-dual optimality certification tolerance |
| `Freq = 0.75 * AvgX[M] + 0.25 * InS` | `LagrangianFlowMatcher.h:1183` | Primal recovery blending weight in LagFlow |

---

## 3. PHI Incoming-Block Nondeterminism Root Causes (Deferred Fix)

`CFMelder.cpp:157` (`canonicalizePHIIncomingOrder`, invoked at the top of `simplifyFunction()` and the end of `runImpl()`) currently restores byte-identical determinism as a **symptom-level** fix. The underlying pointer-order container iterations that introduce nondeterministic CFG/PHI ordering are left unfixed in this refactor stage:

| # | Pointer-Ordered Container | Exact Location | Mechanism |
|---|---|---|---|
| **1** | `DenseMap<BasicBlock *, BasicBlock *> Mapping` | `RegionReplicator.cpp:35, 125` (`for (auto It : Mapping)`) | Rewires replicated branch targets (`setSuccessor`) in pointer-hash order, which randomizes LLVM's `BasicBlock` predecessor `use_list` (`pred_begin..pred_end`). Downstream PHI backfill loops (`RegionReplicator.cpp:345`, `RegionMelder.cpp:738`, `RegionMelder.cpp:1631–1657`) iterate `pred_begin..pred_end` and emit incoming edges in nondeterministic order. When LLVM `SimplifyCFG` calls `EliminateDuplicatePHINodes` (`llvm/lib/Transforms/Utils/Local.cpp:1138`), which hashes/compares incoming `(Value*, BasicBlock*)` pairs position-by-position, duplicate PHIs are folded in some runs and left unfolded in others (observed on `quantlib_ivol`, `srad_bs*`, `nqu_bs*`). |
| **2** | `DominanceFrontier DF` (`std::set<BasicBlock *>`) | `RegionReplicator.cpp:302, 332–336` (`for (auto *BB : It->second)`) | Iterates dominance frontier blocks sorted by heap pointer address when placing `rr.phi` nodes. |
| **3** | `SmallSet<BasicBlock *, 32> WorkList` & `SmallSet<Instruction *, 32> InstrsWithOutsideUses` | `RegionReplicator.cpp:59`, `RegionReplicator.cpp:306, 321` | `SmallSet` falls back to pointer-sorted `std::set` once size exceeds 32, making block replication order and `rr.phi` creation order pointer-dependent on large regions. |
| **4** | `SmallPtrSet<BasicBlock *, 32> ErasedBBs` | `MultiWayMelder.cpp:2306, 2311` | Pointer-order block erasure (benign for final IR order unless erasing triggers order-sensitive use-list updates). |

**Recommended permanent fix (deferred):** Replace `Mapping` iteration in `RegionReplicator.cpp:125` with deterministic BFS/insertion order (`SmallVector<std::pair<BasicBlock*, BasicBlock*>>`), replace `SmallSet` with `SetVector`, and sort `DF` blocks by function BB order before creating `rr.phi` nodes.
