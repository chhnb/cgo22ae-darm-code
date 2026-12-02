# Frozen State — `exp/unified-objective` (`U1a → U1b → U1c → U1d`)

**Branch:** `exp/unified-objective` (based on untouched tag `v3.0-unified-pipeline`, `123cb571b`)  
**Untouched Baselines:** `release/lagrangian-stage1` / `v2.0-lagrangian-stage1` (`443bbf7bf`), `v3.0-unified-pipeline` (`123cb571b`)

---

## 1. Unified Objective & Pipeline Architecture

All three optimization layers (Stage-1 HiGHS 2-way MILP, Stage-2 B2B breakdown, and Region-level B2B/R2R/B2R evaluation) call the single canonical objective **`DARMCostModel::evaluate(DARMCostTerms)`** in [DARMCostModel.h](llvm/lib/Transforms/CFMelder/DARMCostModel.h):

$$\text{evaluate}(T) = \text{MergedBenefit} - \text{SelectCost} - \text{GuardSegmentCost} - \text{FlipXorCost} + \text{EliminatedBranchCredit}$$

| Term | Empirical / Model Basis |
|---|---|
| `MergedBenefit` | $\sum_{(u,v)} (\min(W_u, W_v) + \text{CoalesceBonus})$ (`TTI::getUserCost` + AMDGPU `div`/`rem` weights, `+3.0` same-base memory coalescing) |
| `SelectCost` | Per-target `SelectSigmaTable` measured on `gfx906` (`ROCm 6.3.4 opt -O3 + llc -O3`, 108 kernel pairs in `experiments/sigma_microbench/measure_gfx906_sigma.py`): `i1(var,var)=5.0` (feeding `br`/`select`; `3.0` for `zext`), `i1(var,const)=1.0`, `i1(const,const)=0.0`; non-`i1` = `Diff32bWords + NonInline32bConstWords`; `ptr32(var,const_gep)=2.0`. NVPTX retains unmeasured legacy fallback. Covers B2B data & exit-PHI selects (including `UnmodeledExitSel`), R2R `r2r.cond.sel`, B2R `ExtraCondBr` (`1.0`), and B2R `rr.store.sel`. |
| `GuardSegmentCost` | $\kappa_1 = 4.0$ (1-way guard: `s_and_saveexec_b64 + s_cbranch_execz + s_or_b64` + wait/CF overhead), $\kappa_2 = 7.0$ (2-way guard & R2R exit mismatch: exact 7 EXEC-mask/branch ops measured on `gfx906`), plus B2R `SafeRMWStore` scratch load (`3.0` per 32-bit word, measured `+4` total for `i32` / `+9` for `i64` in `experiments/sigma_microbench/measure_gfx906_r2r_b2r.py`). |
| `FlipXorCost` | `0.0` when `RightCond` is `CmpInst`/constant (`v_cmp` inverts in-place on `gfx906`), `1.0` (`s_xor_b64`) otherwise. |
| `EliminatedBranchCredit` | $\kappa_2 = 7.0$ when an outer 2-way divergent branch is eliminated (canonical diamond B2B, R2R, B2R). |
| Loop weighting | Single canonical `DARMCostModel::getLoopWeight(BB, LI) = 1 + depth` (`0/33` IR diffs vs `1+2·depth` and trip-count). |
| Profitability | Strict `evaluate() > 0` (`MinNetGainThreshold = 0.0`, no `similarity >= 0.2` gate in DDG mode). |
| Exact Alignment | B2R enumerates all `MergeableBlocks` with admissible UB pruning (`44.3%` pruned across 26 sites); R2R exhaustively enumerates all $2^k$ flip orientations for $k \le 6$ (`0/110` hit fallback) with memoized `planBlockPair`. |
| Codegen & Safety | `SPECULATE_L/R` placed right before first user; intra-layer low-VGPR tie-breaker retained after ablation (`lud_bs16` avoids `247→256 VGPR` + `100B` scratch spill); cascade safety cap `max(256, 4·InitialBBs)` (`max = 37` iters, `0` cap hits); fixed `rr.redun.load` B2R predication soundness bug. |

**Deleted constants & gates (U1a–U1c):**
- All continuous register-pressure terms (`CostRegWeight`, `VGPRDelta`, `OccDropWeight`, `TailSlope`, `0.75` scaling, `HighPressureFloor`, `HotPeak + 4`, `4.0x`/`8.0x` cliffs)
- `CostSpecFactor` (`0.25·W` → $\alpha_{\text{spec}}=0$)
- All 8 ablated reg/spec gates (`-darm-max-block-vgpr-peak`, `-darm-spec-vgpr-cap`, `-darm-max-spec-cost`, `-darm-protect-hot-loop-cold-path`, `-darm-reg-delta-thresh`, `HighPressureSplitCliff`, `SplitFragmentationReject`, `MultiTierOccDropReject`)
- B2R double-charged `-κ1·TotalSplits`, B2R `0.5·ExtraBlocks` (`+0` ISA on `gfx906`), R2R `-3.0` exit constant, R2R `TotalSplits>=2 && SubPlanNetSum<=0` gate, arbitrary `2.0` loop multiplier, arbitrary `MinNetGainThreshold=1.0`, DDG `similarity >= 0.2` gate, and heuristic `i1=0.5` / `+0.75` select constants.

---

## 2. Correctness, Determinism & Compile-Time Matrix (All 33 Configs)

| Metric | `v3.0-unified-pipeline` | `U1` (`exp/unified-objective`) |
|---|---|---|
| Unit tests (`test_b2b/*.ll`, 3 DDG modes) | **26 / 26 PASS** | **26 / 26 PASS** (78 / 78 runs) |
| `opt -verify` (all 33 configs) | **33 / 33 PASS** | **33 / 33 PASS** |
| Direct B3 audit (`obj_full == net`, `exit_const == 0`, `unm == 0`) | 899 emits, 0 errors (with `ExitConst` + `Unm` offsets) | **949 emits, 0 errors, `max_resid = 0.0029`** (zero offset!) |
| Unique ILP blocks & Certified rate | **435 / 448 (97.10%)**, `tl=0`, `max_tl_ratio=0.3225` | **469 / 484 (96.90%)**, `tl=0`, `max_tl_ratio=0.3254` |
| Determinism (5× sequential + 8-way concurrent) | 0 diffs / 0 diffs | **0 diffs (165 runs) / 0 diffs (33 runs)** |
| Cascade loop iterations (72 functions) | uninstrumented | **max = 37** (`bit_bs256`, cap `868`), **`hit_cap = 0`** |
| Sequential 33-config compile time (exact Commit D flags) | **86.43 s** | **173.44 s** (+exact B2R/R2R enumeration & `sim=0` bypass) |

---

## 3. Real-GPU Verification on `z390` (AMD Radeon VII `gfx906`, ROCm 6.3.4)

All **16 / 33 configs** whose IR changed vs `v3.0` (exact Commit D flags; all 17 unchanged configs are byte-identical to `v3.0`). Single warm process + interleaved rounds (19 rounds OSS & `hydro_cal`, 11 rounds PCM/LUD, 15 rounds SRAD). Verdict rule: `|Δ| > 0.5%`, 95% Bootstrap CI (10,000 resamples) excludes `1.0`, exact two-sided Wilcoxon `p < 0.05`. Numerical correctness: **16 / 16 PASS**.

| Config | Attribution | ISA (`LG / v3 / U1`) | VGPR (`LG / v3 / U1`) | `U1 / New_LG` | `U1 / v3_Main` | Verdict |
|---|---|---:|---:|---|---|---|
| `rsbench_faddeeva` | `U1a` | `962 / 936 / 925` | `52 / 126 / 78` | **`1.0893x`** (`+8.93%`) | **`1.0195x`** (`+1.95%`) | **FASTER** (both!) |
| `pcm_bs128` | `U1a → U1b` | `3102 / 3102 / 2599` | `175 / 175 / 175` | **`1.0719x`** (`+7.19%`) | **`1.0712x`** (`+7.12%`) | **FASTER** (both!) |
| `cholla_exact` | `U1a → U1b → U1c` | `3449 / 3387 / 3132` | `125 / 125 / 125` | **`1.0271x`** (`+2.71%`) | **`1.0259x`** (`+2.59%`) | **FASTER** (both!) |
| `pcm_bs32` | `U1a → U1b` | `587 / 613 / 588` | `31 / 32 / 33` | `1.0010x` (NOISE) | **`1.0122x`** (`+1.22%`) | **Fixed `v3`'s −1.1%!** |
| `cholla_hlld` | `U1b` | `964 / 960 / 948` | `132 / 132 / 142` | `1.0010x` (NOISE) | `1.0038x` (NOISE) | NOISE |
| `lud_bs8` | `U1a` | `1307 / 1241 / 1235` | `45 / 70 / 68` | `1.0033x` (NOISE) | `0.9968x` (NOISE) | NOISE |
| `lud_bs16` | `U1a` | `3684 / 3709 / 3632` | `158 / 186 / 184` | `1.0010x` (NOISE) | `1.0021x` (NOISE) | NOISE |
| `quantlib_ivol` | `U1a` | `1402 / 1402 / 1397` | `54 / 54 / 54` | `1.0003x` (NOISE) | `1.0002x` (NOISE) | NOISE |
| `pcm_bs256` | `U1a → U1b` | `1631 / 1631 / 1381` | `100 / 100 / 100` | `1.0000x` (NOISE) | `1.0000x` (NOISE) | NOISE |
| `opencv_hsv_lab` | `U1b → U1c` | `768 / 768 / 768` | `20 / 20 / 20` | `0.9996x` (NOISE) | `0.9904x` (NOISE) | NOISE |
| `srad_bs32` | `U1a → U1b → U1c` | `559 / 559 / 557` | `20 / 20 / 20` | `0.9957x` (NOISE) | `1.0049x` (NOISE) | NOISE |
| `srad_bs16` | `U1a → U1b → U1c` | `557 / 557 / 556` | `20 / 20 / 20` | `0.9931x` (NOISE) | `0.9910x` (NOISE) | NOISE |
| `pcm_bs64` | `U1a → U1b` | `587 / 613 / 588` | `31 / 32 / 33` | `1.0007x` (NOISE) | **`0.9939x`** (`−0.61%`) | **SLOWER vs `v3`** (parity w/ `LG`) |
| `su2_ausm_up` | `U1b` | `490 / 490 / 492` | `82 / 82 / 82` | **`0.9917x`** (`−0.83%`) | **`0.9921x`** (`−0.79%`) | **SLOWER** (`U1b`: `SpecCost=0`) |
| `athena_hlld` | `U1b → U1c` | `889 / 858 / 972` | `153 / 153 / 154` | **`0.9829x`** (`−1.71%`) | **`0.9641x`** (`−3.59%`) | **SLOWER** (`U1b`: `SpecCost=0`) |
| `hydro_cal` | `U1a → U1b → U1c` | `4807 / 4806 / 4180` | `61 / 61 / 62` | **`0.8296x`** (`−17.04%`) | **`0.8293x`** (`−17.07%`) | **SLOWER** (`U1c`: `sim=0` + `U1b`: `SpecCost=0`) |

### Per-Commit Bisection of the 4 Regressions (`v3_Main → U1a → U1b → U1c`)

| Config | `U1a / v3` | `U1b / v3` | `U1c / v3` | Pinpointed Root Cause |
|---|---|---|---|---|
| `hydro_cal` | `0.9998x` (NOISE) | **`0.9880x`** (`−1.20%`) | **`0.8291x`** (`−17.09%`) | `U1b` (`SpecCost=0`, `−1.2%`) + **`U1c` bypassing `sim>=0.2`** (`−16.1%`): merged low-similarity asymmetric boundary branch (`%489`, 2181→416 IR lines) where coherent wavefronts previously skipped the cold arm via `s_cbranch_execz`. |
| `athena_hlld` | `0.9998x` (NOISE) | **`0.9672x`** (`−3.28%`) | **`0.9640x`** (`−3.60%`) | **`U1b` setting `SpecCost=0`**: merged asymmetric `%cmp716` (`if.then717` vs `if.else739`), speculating ~35 FP64 ops (`+105` ISA) onto coherent wavefronts that previously skipped the untaken arm. |
| `su2_ausm_up` | `0.9998x` (NOISE) | **`0.9922x`** (`−0.78%`) | **`0.9904x`** (`−0.96%`) | **`U1b` setting `SpecCost=0`**: merged `%cmp132` (`if.then133` 12 FP64 ops vs `if.else` 1 FP64 op), forcing supersonic wavefronts to execute 11 speculated FP64 ops. |
| `pcm_bs64` | **`0.9932x`** (`−0.68%`) | `0.9939x` | `0.9939x` | **`U1a` empirical `σ(i1)=5`**: reverted `v3`'s accidental `+0.7%` schedule artifact on `for.body25` back to `New_LG`'s clean 587-ISA plan (`U1/LG = 1.0007x` NOISE), while fixing `pcm_bs32` (`+1.22%` vs `v3`). |
