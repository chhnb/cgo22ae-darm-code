# Known Objective Discrepancies, Backend Effects & Open Issues (`KNOWN_ISSUES.md`)

This document tracks every cross-layer objective discrepancy, hardcoded constant,
alignment/codegen heuristic, backend interaction, and structural issue identified
across `refactor/unified-pipeline` and `exp/unified-objective` (`U1 → U2 → U3 → v4.0-measured-objective`).

Every item is tagged with one of:
- **已解决** — unified, fixed, or removed with empirical/mathematical basis
- **消融后保留（附理由）** — retained after 33-config `gfx906` ablation with concrete justification
- **仍未解决 / 已知后端局限** — open limitation or downstream backend effect (documented honestly; model frozen at `v4.0`)

---

## 1. Cross-Layer Objective Discrepancies

| # | Discrepancy | Status | Resolution / Evidence |
|---|---|---|---|
| **1** | **B2R double-charges $\kappa_1 \cdot \text{TotalSplits}$** | **已解决** (`U1c`) | Deleted `- Split1W * TotalSplits` in `RegionMelder.cpp`; B2R accumulates `Plan.Cost.toCostTerms()` into `DARMCostModel::evaluate()`. |
| **2** | **Static $\alpha_{\text{spec}}=0$ vs coherent wavefront `s_cbranch_execz` fast-path skip** | **已解决** (`U2a–U2d`) | Replaced static divergence assumption with dynamic wavefront execution counts (`DARMProfileInfo`): merged benefit weighted by $n_{\text{both}}$, unmatched speculation priced at $(n_{\text{merged}} - n_{\text{side}}) \cdot W$, selects/guards by $n_{\text{merged}}$, and outer 2-way branch credit by $n_{\text{both}}\kappa_2 + (n_{\text{br}}-n_{\text{both}})\kappa_1$. Profile-free fallback parameterizes all counts via `-darm-default-div-prob=p`. |
| **3** | **Stage-1 omits VGPR / occupancy pressure that Stage-2 & B2R gate on** | **已解决** (`U1b`) | Removed all continuous register-pressure terms and deleted all 8 ablated reg/spec gates (`0` spills across 33 configs; within-block Spearman $\rho(\Delta\text{reg}, \Delta\text{VGPR}) = +0.0253, p = 0.665$ across 294 U0 variants). |
| **4** | **Exit PHI external selects (`UnmodeledExitSel`) only counted in Stage-2** | **已解决** (`U1c`) | Added `Stage1Instance::UnmodeledExitSel` and evaluated Stage-1 `ObjFull` via `DARMCostModel::evaluate()` directly (`0` B3 audit errors across 33 configs). |
| **5** | **NVPTX `+0.75` non-inline constant select surcharge skipped only in Stage-2** | **已解决** (`U1a`) | Unified into per-target `SelectSigmaTable` in `DARMCostModel::getSelectCost()` (`forGFX906()` empirically measured; `forNVPTXLegacy()` marked unmeasured), shared across Stage-1, Stage-2, Region layer, and MultiWayMelder. |
| **6** | **MultiWayMelder unpriced residual `mw.disp` / `mw.cl.or` & double-counted `EliminatedBranchCredit`** | **已解决** (`U3b`) | `MultiWayMelder` Auto mode plans trajectories on a read-only sandbox clone using `TotalEval = SumIntrinsicNet - HoistSpecCost + OrigDispatchCost - (ResidualDispCost + PredCost)` (zero new coefficients; strips per-pair `OuterBranchCredit`, prices `mw.disp` 1-way/2-way branches and `mw.cl.or`/`mw.pref`/`mw.arm`/`mw.ft`/`mw.def`/`mw.not`). Fixed `srad_bs16` (`0.9839x → 1.1594x` in U3b, `1.1830x` in U3c). |
| **7** | **Synthetic blocks (`mw.disp*`, `mw.stub*`, `replicated.bb`, `predication.*`, etc.) missing `DARMProfileInfo` counts** | **已解决** (`U3b`) | Added `setBranchProf`/`clearBranchProf`/`setJointCount` and `JointCounts` propagation in `DARMProfile`, and registered all synthetic blocks across `MultiWayMelder`, `DDGB2BMelder`, `RegionMelder`, and `RegionReplicator`. |
| **8** | **MultiWayMelder standalone pre-pass conflicting with outer `TreeDP` R2R/B2R** | **已解决** (`U3c`) | Integrated `MultiWayMelder` (`hasCandidateAt`/`evaluateAt`/`applyAt`) directly into `CFMelder`'s `TreeDP` SESE forest so multi-way clusterings compete with `B2B`/`R2R`/`B2R` across Options `(a)/(b)/(c)` under the single `evaluate()` objective (resolved `hydro_cal` `#71` R2R cleanly without any benchmark-specific heuristic). |

---

## 2. Hardcoded Constants, Region Layer, Alignment & Codegen Audit

| Item | Status | Resolution / Evidence |
|---|---|---|
| `LoopW = 1 + 2·depth` & R2R `-3.0` / B2R `0.5·ExtraBlocks` / `0.5·SafeRMWStores` / `0.5·ExtraCondBr` / `net >= 1.0` / `sim >= 0.2` | **已解决** (`U1c`, `U2b`) | Replaced with dynamic wavefront counts (loop weighting subsumed naturally by profile counts; `1 + depth` fallback when no profile), exact `gfx906` microbenchmark costs ($\kappa_1=4$, $\kappa_2=7$, `SafeRMWStore` = `3*words + sigma(val)`, `ExtraCondBr = 1.0`), `evaluate() > 0`, and exact B2R/R2R enumeration. |
| Intra-layer low-VGPR scheduling (`LocalRegHeadroom`) | **消融后保留（附理由）** (`U1c`) | Ablation against naive topological order caused `lud_bs16` to regress from `247 VGPR (0 spill)` to `256 VGPR + 100B scratch spill`. Pure intra-layer codegen tie-breaker (does not enter the objective). |
| Base instruction weights `getInstructionBenefit()` (`W`) | **消融后保留（附理由）** | Derived from LLVM `TTI::getUserCost` + AMDGPU `div`/`rem` expansion; shared identically across all layers. U3a `rocprof` sign agreement confirmed $W$-weighted (`65.6%` overall, `68.8%` on `U2_Prof`) substantially outperforms unweighted $W=1$ (`44.1%` / `43.8%`). |
| TreeDP `(c)` child plan retention `k=1` vs `k=2` | **消融后保留（附理由）** (`U1c`) | Ablation of `k=2` yielded `0/33` wins at `3.7×` compile time. |
| `PosPen = 1e-4 * |u/NL - v/NR|` & `CertTol` | **消融后保留（附理由）** | Pure monotone tie-breaker ($10^{-4}$) and internal solver tolerances; never alters non-tied optima. |

---

## 3. Known Downstream Backend & Modeling Limitations (Observed in U3a–U3c, Model Frozen at `v4.0`)

Per the freeze discipline, the items below are **documented honestly rather than patched with benchmark-specific heuristics**:

| # | Limitation / Backend Effect | Status | Empirical Evidence (`z390`, `gfx906`, ROCm 6.3.4) |
|---|---|---|---|
| **1** | **Merging disrupts backend addressing & pattern-matching (LDS static offsets, `smin`/`smax` folding)** | **已知后端局限** (`U3a`) | IR-level `evaluate()` cannot predict downstream `opt -O3`/`llc -O3` addressing or peephole interactions: (a) On `pcm_bs32`/`pcm_bs64`, inserting a `select` on an LDS pointer (`ptr addrspace(3)`) prevents `llc` from folding constant offsets into `ds_read_b32 offset:N`, inflating VALU address arithmetic (`-1.41B` VALU gap between IR prediction and hardware counters on `pcm_bs32`/`64`); (b) on `ms_bs*`, `dct_bs*`, `bit_bs*`, and `quantlib_ivol`, merging disrupts or enables `v_min`/`v_max` (`smin`/`smax`) and select-folding / CSE opportunities. |
| **2** | **Control-flow (`SALU`) vs datapath (`VALU`) backend variance in U3a `rocprof` validation** | **已知后端局限** (`U3a`) | Across 99 `(config × variant)` points on `gfx906`, control-flow `SALU` tracks `(ElimBranch - GuardCost)` tightly ($\rho = 0.8513$, median ratio `0.714` matching `4/7 = 0.571` since `SQ_INSTS_BRANCH` is unsupported on `gfx906` and SOPP branches are uncounted), whereas relative total-instruction changes (`% of Base`) exhibit weak correlation ($r = 0.07\text{–}0.31$, $\rho = 0.10\text{–}0.26$; sign agreement `61/93 = 65.6%` overall, `22/32 = 68.8%` on `U2_Prof`) dominated by downstream `opt -O3`/`llc -O3` VALU transformations. |
| **3** | **Train-vs-test input shift on `su2_ausm_up` (`%cmp132`)** | **已知局限** (`U2d`) | On `su2_ausm_up`, `%cmp132` exhibits `p_both = 0.036` on the train grid vs `0.000` on the test grid; because `0.036` clears break-even, `v4.0` merges `%cmp132`, causing `-0.83%` vs `Base`/`v3_Main` (`0.9917x`) on the coherent test grid. |
| **4** | **VGPR occupancy tier & backend instruction scheduling sensitivity (`pcm_bs64`, `cholla_hlld`, `opencv_hsv_lab`, `srad_bs32`, `hydro_cal` vs `v3`)** | **已知后端局限** (`U1a–U3c`) | Because `v4.0` intentionally omits any IR-level register pressure or latency/scheduling model (delegating register allocation & scheduling to `llc`), individual configs can exhibit small GPU-time deltas even when dynamic instructions decrease: `cholla_hlld` (`-6.70%` dynamic insts in `v4.0` vs `v3_Main`, yet `0.9741x` GPU time vs `v3_Main`, `1.0705x` vs `Base`); `pcm_bs64` (`0.9932x` vs `v3`, `1.0007x` parity with `New_LG`); `hydro_cal` (`1.3052x` vs `Base`, `+4.78%` vs `U2d`, `0.9936x` vs `v3_Main` due to `v3`'s extra cold-switch merges); `opencv_hsv_lab` (`1.0288x` vs `Base`, `0.9709x` vs `v3_Main`); `srad_bs32` (`0.9757x` vs `Base`, `1.0046x` NOISE vs `v3_Main`). |
| **5** | **PHI incoming-block pointer-ordered containers (mitigated)** | **仍未解决（已缓解）** | `RegionReplicator.cpp` (`DenseMap`/`SmallSet`/`DominanceFrontier`) and `MultiWayMelder.cpp` (`SmallPtrSet ErasedBBs`) still use pointer-ordered containers internally, fully mitigated by `canonicalizePHIIncomingOrder` in `CFMelder.cpp` (0 diffs across 5× sequential & 8-way concurrent determinism checks). |
| **6** | **NVPTX `SelectSigmaTable` unmeasured** | **仍未解决** (`U1a`) | `SelectSigmaTable::forGFX906()` is empirically measured on `gfx906`; `forNVPTXLegacy()` retains unmeasured legacy estimates. |
