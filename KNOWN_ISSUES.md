# Known Objective Discrepancies & Hardcoded Constants (`KNOWN_ISSUES.md`)

This document tracks every cross-layer objective discrepancy, hardcoded constant,
alignment/codegen heuristic, and structural issue identified during `refactor/unified-pipeline`
and the `exp/unified-objective` (`U1a → U1b → U1c → U1d`) unification stage.

Every item is tagged with one of:
- **已解决** — unified or removed with empirical/mathematical basis
- **消融后保留（附理由）** — retained after 33-config `gfx906` ablation with concrete justification
- **仍未解决** — deferred / open

---

## 1. Cross-Layer Objective Discrepancies

| # | Discrepancy | Status | Resolution / Evidence |
|---|---|---|---|
| **1** | **B2R double-charges $\kappa_1 \cdot \text{TotalSplits}$** | **已解决** (`U1c`) | Deleted `- Split1W * TotalSplits` in `RegionMelder.cpp`; B2R now accumulates `Plan.Cost.toCostTerms()` directly into `DARMCostModel::evaluate()`. |
| **2** | **Stage-1 $\alpha_{\text{spec}}=0$ vs Stage-2 `SpecCost = 0.25 * W`** | **已解决** (`U1b`) | Unified to $\alpha_{\text{spec}} = 0$ across Stage-1, Stage-2, and MultiWayMelder (divergent warp executes both arms; uniform branches excluded by `-darm-skip-uniform-branch`). |
| **3** | **Stage-1 omits VGPR / occupancy pressure that Stage-2 & B2R gate on** | **已解决** (`U1b`) | Removed all continuous register-pressure terms (`RegPressureCost`, `VGPRDelta`, `OccDropWeight`, `HighPressureFloor`) and deleted all 8 ablated reg/spec gates (`0` spills across 33 configs; within-block Spearman $\rho(\Delta\text{reg}, \Delta\text{VGPR}) = +0.0253, p = 0.665$ across 294 U0 variants; `0/65` overlap). |
| **4** | **Exit PHI external selects (`UnmodeledExitSel`) only counted in Stage-2** | **已解决** (`U1c`) | Added `Stage1Instance::UnmodeledExitSel` and evaluated Stage-1 `ObjFull` via `DARMCostModel::evaluate()` directly (without `ExitConst` offset), so Stage-1 `ObjFull` === Stage-2 `getNetGain()` to `PosPen` precision (`B3 max_resid = 0.0029`, 0 errors). |
| **5** | **NVPTX `+0.75` non-inline constant select surcharge skipped only in Stage-2** | **已解决** (`U1a`) | Unified into per-target `SelectSigmaTable` in `DARMCostModel::getSelectCost()` (`forGFX906()` empirically measured; `forNVPTXLegacy()` marked unmeasured), shared by Stage-1, Stage-2, and Region layer. |
| **6** | **Stage-1 `PosPen` tie-breaker; Loop-depth weighting only in Region layer** | **已解决** (`U1c`) | `PosPen` ($10^{-4}$ monotone tie-breaker) kept as pure tie-breaker; loop weight centralized in `DARMCostModel::getLoopWeight(BB, LI) = 1 + depth` (ablation across `1+depth`, `1+2*depth`, and constant trip-count showed `0/33` IR diffs, removing the arbitrary `2` factor). |

---

## 2. Hardcoded Constants, Region Layer, Alignment & Codegen Audit

### 2.1 Region-Level Scoring, Alignment & Gating (`RegionMelder.cpp`, `RegionAnalyzer.cpp`)

| Item | Status | Resolution / Evidence |
|---|---|---|
| `LoopW = 1.0 + 2.0 * LoopDepth` | **已解决** (`U1c`) | Replaced with single `DARMCostModel::getLoopWeight(BB, LI) = 1 + depth`; 33-config ablation vs `1 + 2*depth` and trip-count had `0/33` IR diffs. |
| R2R `RegionNetGain -= 3.0` (exit mismatch) | **已解决** (`U1c`) | Replaced with `-DivLoopW * CostSplit2Way` ($-\kappa_2 = -7.0$), matching the real 2-way divergent branch + 2 split blocks emitted by `splitExitTerminators`. |
| R2R internal branch `r2r.cond.sel` & `r2r.flip.cond` omitted | **已解决** (`U1c`) | Accounted via `DARMCostModel::addR2RBranchCondCost()` using `getSelectCost()` (`5.0` for `i1(var,var)`, `1.0` for `i1(var,const)`, `0.0` if merged/same) + empirical `xor` cost (`0.0` for `CmpInst`/const, `1.0` for non-foldable `s_xor_b64`, measured on `gfx906`). |
| R2R `TotalSplits >= 2 && SubPlanNetSum <= 0.0` | **已解决** (`U1c`) | Deleted after 33-config ablation (`0/33` IR diffs). |
| B2R `RepCost`: `0.5 * ExtraBlocks` | **已解决** (`U1c`) | Deleted: `gfx906` microbenchmark (`b2r_extra_empty_block`) measured **`+0` ISA** for empty replicated blocks. |
| B2R `RepCost`: `Split1W * GuardedBBs` | **已解决** (`U1c`) | Kept as `CostSplit1Way` ($\kappa_1 = 4.0$), matching 1-way EXEC-mask guard sequence in `predication.split`. |
| B2R `RepCost`: `0.5 * SafeRMWStores` | **已解决** (`U1c`) | Replaced with empirical `gfx906` lowering cost: `rr.redun.load` (`3.0 * words`) + `rr.store.sel` (`sigma(val)`), giving `4.0` (`i32`) / `8.0` (`i64`) vs measured `+4` / `+9` ISA; also fixed latent soundness bug where `rr.redun.load` was placed inside `predication.split` (writing `undef` on inactive lanes). |
| B2R `RepCost`: `0.5 * ExtraCondBr` | **已解决** (`U1c`) | Replaced with `sigma(i1, var, const) = 1.0` (`s_or_b64`/`s_and_b64`); `gfx906` microbenchmark confirmed `0` extra branch EXEC-mask instructions since the inner branch already existed in `RToRep`. |
| B2R `HighPressureSplitCliff` / `SplitFragmentationReject` / `MultiTierOccDropReject` | **已解决** (`U1b`) | Deleted after 33-config ablation (`0/33`, `0/33`, and `1/33` benign `+1 ISA / 0 spill / 2→2 waves`). |
| Profitability threshold `net >= 1.0` (`MinNetGainThreshold`) | **已解决** (`U1c`) | Changed default to `0.0` (`evaluate() > 0`, comparing directly against "do not merge"). |
| B2R Match-block selection (`findMostSimilarBb` heuristic) | **已解决** (`U1c`) | Replaced in DDG mode with exact enumeration over all `MergeableBlocks` scored by `DARMCostModel::evaluate()` with mathematically admissible upper-bound pruning (`44.3%` pruned across 26 B2R sites). |
| R2R flip-orientation selection (`Budget=64` + similarity) | **已解决** (`U1c`) | Replaced in DDG mode with exhaustive $2^k$ enumeration for $k \le 6$ (`0/110` regions hit $k > 6$ fallback) scored by exact `DARMCostModel::evaluate()` with memoized `planBlockPair`. |
| `similarity >= 0.2` gate (`-cf-merging-similarity-threshold`) | **已解决** (`U1c`) | Bypassed in DDG mode (`evaluate() > 0` decides): 33-config ablation proved `0.2` blocked a genuine `-582 ISA` profitable merge on `hydro_cal`. Retained for legacy SW mode. |

### 2.2 Stage-2 Block-Pair Scoring, Scheduling & Codegen (`DDGB2BMelder.cpp`)

| Item | Status | Resolution / Evidence |
|---|---|---|
| `0.5 * CostSelectUnit` (`i1`) & `+0.75 * CostSelectUnit` (dual non-inline const) | **已解决** (`U1a`) | Replaced with empirically measured `gfx906` `SelectSigmaTable` in `DARMCostModel`. |
| `TailSlope`, `0.75` VGPR scaling, `OccMult`, `4.0x`/`8.0x` pressure penalties, `HotPeak + 4`, `HighPressureFloor` | **已解决** (`U1b`) | All deleted (zero continuous register-pressure terms remain). |
| `SPECULATE_L/R` instruction placement | **已解决** (`U1c`) | Placed immediately before first user in `CurBB` (consistent with `select` placement; `5/33` IR diffs, `0` VGPR/wave/spill changes). |
| Intra-layer low-VGPR scheduling (`LocalRegHeadroom = max(PeakVGPROrig + 12, 16)`) | **消融后保留（附理由）** (`U1c`) | 33-config `gfx906` ablation against naive topological order showed `lud_bs16` regressed from `247 VGPR (0 spill)` to **`256 VGPR + 100B scratch register spill`** (`lud_bs64` `+3 VGPR`). Retained purely as intra-layer codegen tie-breaker (does not enter the objective function). |
| Base instruction weights `getInstructionBenefit()` (`W = 8.0`, `18.0/6.0`, `clamp(TCost, 0.5, 8.0)`) | **消融后保留（附理由）** | Derived from LLVM `TTI::getUserCost` + AMDGPU `div`/`rem` lowering expansion; shared identically by Stage-1, Stage-2, and Region layer. |

### 2.3 TreeDP, Cascade Loop & Stage-1 Solver (`CFMelder.cpp`, `LagrangianFlowMatcher.h`)

| Item | Status | Resolution / Evidence |
|---|---|---|
| TreeDP `(c)` child plan retention `k=1` vs `k=2` | **消融后保留（附理由）** (`U1c`) | 33-config ablation of `k=2` yielded **`0/33` `k=2` wins**, `3.7×` compile time (`299.7s → 1104.2s`), and `+4 ISA` on `pcm_bs256` from sandbox ILP budget exhaustion. Kept `k=1`. |
| Cascade loop termination & safety bound | **已解决** (`U1c`) | Proven terminating via strictly decreasing non-negative measure (total unmerged divergent merge-site branches / compatible instruction pairs) + added explicit safety cap `MaxCascadeIters = max(256, 4 * InitialBBCount)` with warning log (`max = 37` iters across 72 functions on 33 configs; `hit_cap = 0`). |
| `PosPen = 1e-4 * |u/NL - v/NR|` | **消融后保留（附理由）** | Pure $10^{-4}$ tie-breaker favoring monotone instruction indices; never alters non-tied optimal solutions. |
| `CertTol` (`max(1e-3, 1e-4 * |DualUB|)`) & LagFlow primal blending `0.75/0.25` | **消融后保留（附理由）** | Internal LagFlow warm-start / fallback solver numerical tolerances (do not alter the objective function). |

---

## 3. PHI Incoming-Block Nondeterminism Root Causes

| # | Pointer-Ordered Container | Exact Location | Status | Notes |
|---|---|---|---|---|
| **1** | `DenseMap<BasicBlock *, BasicBlock *> Mapping` | `RegionReplicator.cpp:36, 125` | **仍未解决** (mitigated) | Symptom-level `canonicalizePHIIncomingOrder` in `CFMelder.cpp` guarantees 100% byte-identical determinism across 5× sequential & 8-way concurrent runs; underlying container ordering refactor deferred. |
| **2** | `DominanceFrontier DF` (`std::set<BasicBlock *>`) | `RegionReplicator.cpp:302, 336` | **仍未解决** (mitigated) | Mitigated by `canonicalizePHIIncomingOrder`; deferred. |
| **3** | `SmallSet<BasicBlock *, 32>` & `SmallSet<Instruction *, 32>` | `RegionReplicator.cpp:59, 306` | **仍未解决** (mitigated) | Mitigated by `canonicalizePHIIncomingOrder`; deferred. |
| **4** | `SmallPtrSet<BasicBlock *, 32> ErasedBBs` | `MultiWayMelder.cpp:2306` | **仍未解决** (mitigated) | Benign for IR order; deferred. |

---

## 4. Open Modeling Limitation Discovered in U1d Real-GPU Bisection

| # | Limitation | Status | Real-GPU Evidence (`z390`, `gfx906`) |
|---|---|---|---|
| **1** | **Dynamic wavefront coherence (`s_cbranch_execz` fast-path skip) vs static $\alpha_{\text{spec}} = 0$ & unrestricted asymmetric merging** | **仍未解决** (new finding from U1d) | The unified static objective assumes every branch not proven statically uniform by `GPUDivergenceAnalysis` executes both arms on every wavefront ($\alpha_{\text{spec}} = 0$, no similarity floor). Real-GPU bisection showed that on spatially coherent physics kernels (`hydro_cal` `−17.07%` from `U1c` `sim=0` + `−1.20%` from `U1b`; `athena_hlld` `−3.28%` from `U1b`; `su2_ausm_up` `−0.78%` from `U1b`), dynamically coherent wavefronts previously skipped the untaken arm via `s_cbranch_execz`, so speculating large asymmetric unmatched bodies increases dynamic wavefront work even while reducing static ISA. Addressing this requires a principled dynamic-coherence / expected-divergence probability model ($p_{\text{div}} < 1$, where unmatched speculation costs $(1 - p_{\text{div}})\cdot W$ rather than $0$). |
