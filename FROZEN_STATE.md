# Frozen State — `v4.0-measured-objective` (`exp/unified-objective`)

**Frozen Tag:** `v4.0-measured-objective` (on branch `exp/unified-objective`)  
**Untouched Baselines:** `release/lagrangian-stage1` / `v2.0-lagrangian-stage1` (`443bbf7bf`), `v3.0-unified-pipeline` (`123cb571b`)  
**Freeze Policy:** Model, cost table, and optimization pipeline are frozen at `v4.0-measured-objective`; no further model changes are permitted based on these 33 configurations.

---

## 1. Unified Objective & Pipeline Architecture

All four optimization layers (**Stage-1 HiGHS 2-way MILP**, **Stage-2 B2B schedule evaluation**, **Region-level B2B/R2R/B2R**, and **MultiWayMelder integrated inside TreeDP**) optimize a single physically measurable quantity — **total dynamic wavefront instructions saved across all wavefronts** — via **`DARMCostModel::evaluate(DARMCostTerms)`** in [DARMCostModel.h](llvm/lib/Transforms/CFMelder/DARMCostModel.h):

$$\text{evaluate}(T) = \underbrace{\sum_{(u,v)} n_{\text{both}} \cdot W_{u,v}}_{\text{MergedBenefit}} - \underbrace{\sum_{s} n_{\text{merged}} \cdot \sigma(s)}_{\text{SelectCost}} - \underbrace{\sum_{g} n_{\text{merged}} \cdot \kappa_g}_{\text{GuardSegmentCost}} - \underbrace{\sum_{u \in \text{spec}_L} (n_{\text{merged}} - n_L) W_u - \sum_{v \in \text{spec}_R} (n_{\text{merged}} - n_R) W_v}_{\text{SpeculationCost}} - \text{FlipXorCost} + \text{EliminatedBranchCredit}$$

| Term | Empirical / Measured Basis (Zero Benchmark-Specific Tuning) |
|---|---|
| Wavefront counts $(n_L, n_R, n_{\text{both}}, n_{\text{merged}}, n_{\text{br}}, n_{\text{br,both}})$ | Dynamic wavefront counts collected from unmerged IR on **separate train inputs** via `llvm.amdgcn.ballot` + atomic counters (`experiments/div_profiler/instrument_u2_profile.py`), loaded via `-darm-profile=<file>` into `DARMProfileInfo` and propagated across all synthetic blocks (`DDGB2BMelder`, `MultiWayMelder`, `RegionMelder`, `RegionReplicator`). Profile-free fallback parameterizes all counts via `-darm-default-div-prob=p` (default `0.75`). |
| `MergedBenefit` ($W$) | $\min(W_u, W_v) + \text{CoalesceBonus}$ from LLVM `TTI::getUserCost` + AMDGPU `div`/`rem` lowering weights (`+3.0` same-base memory coalescing). |
| `SelectCost` ($\sigma$) | Per-target `SelectSigmaTable::forGFX906()` empirically measured on `gfx906` (`ROCm 6.3.4 opt -O3 + llc -O3`, 108 kernel pairs in `experiments/sigma_microbench/measure_gfx906_sigma.py`): `i1(var,var)=5.0` (feeding `br`/`select`; `3.0` for `zext`), `i1(var,const)=1.0`, `i1(const,const)=0.0`; non-`i1` = `Diff32bWords + NonInline32bConstWords`; `ptr32(var,const_gep)=2.0`. NVPTX retains unmeasured legacy fallback. |
| `GuardSegmentCost` & `EliminatedBranchCredit` ($\kappa_1, \kappa_2$) | $\kappa_1 = 4.0$ (1-way EXEC-mask guard), $\kappa_2 = 7.0$ (2-way EXEC-mask guard / R2R exit mismatch), measured on `gfx906` (`experiments/sigma_microbench/measure_gfx906_r2r_b2r.py`). Eliminated outer 2-way divergent branch credited at $n_{\text{both}}\kappa_2 + (n_{\text{br}}-n_{\text{both}})\kappa_1$ (coherent wavefronts pay 1-way `s_cbranch_execz`). B2R `SafeRMWStore` priced at `3.0 * words + sigma(val)` (`4.0` i32 / `8.0` i64 vs measured `+4`/`+9` ISA). |
| `FlipXorCost` & MultiWay predicates | `0.0` when `CmpInst`/const (folded into `v_cmp`), `1.0` (`NonFoldableFlipXorCost`) per synthesized scalar boolean op (`s_xor_b64`, `mw.cl.or`, `mw.pref`, `mw.arm`, `mw.ft`, `mw.def`, `mw.not`). |
| `MultiWayMelder` unified inside `TreeDP` | `MultiWayMelder` (`hasCandidateAt` / `evaluateAt` / `applyAt`) runs as a first-class candidate inside `TreeDP`'s SESE nesting forest (Options `(a)/(b)/(c)`), pricing residual `mw.disp` branches globally (`OrigDispatchCost - ResidualDispCost`) plus cluster predicates and hoisted dispatch speculation in a read-only sandbox clone with exact pair memoization + admissible UB pruning. |
| Profitability & Exact Alignment | Strict `evaluate() > 0` (`MinNetGainThreshold = 0.0`, no `similarity >= 0.2` gate in DDG mode); exact B2R `MergeableBlocks` enumeration with admissible UB pruning; exhaustive $2^k$ R2R flip orientation enumeration ($k \le 6$). |

**Deleted constants & heuristic gates (U1–U3):**
- All continuous register-pressure terms (`CostRegWeight`, `VGPRDelta`, `OccDropWeight`, `TailSlope`, `0.75` scaling, `HighPressureFloor`, `HotPeak + 4`, `4.0x`/`8.0x` cliffs)
- All 8 ablated register/speculation gates (`-darm-max-block-vgpr-peak`, `-darm-spec-vgpr-cap`, `-darm-max-spec-cost`, `-darm-protect-hot-loop-cold-path`, `-darm-reg-delta-thresh`, `HighPressureSplitCliff`, `SplitFragmentationReject`, `MultiTierOccDropReject`)
- Static `CostSpecFactor = 0.25·W` (replaced by dynamic $(n_{\text{merged}} - n_{\text{side}}) \cdot W$), B2R double-charged `-κ1·TotalSplits`, B2R `0.5·ExtraBlocks`, R2R `-3.0` exit constant, R2R `TotalSplits>=2 && SubPlanNetSum<=0`, arbitrary `2.0` loop multiplier, `MinNetGainThreshold=1.0`, DDG `similarity >= 0.2`, heuristic `i1=0.5` / `+0.75` select constants, and MultiWay per-pair `OuterBranchCredit` double-counting.

---

## 2. U3a Hardware Counter Validation (`rocprof`, `gfx906`, ROCm 6.3.4)

Collected 8 supported SQ counters in 2 passes across all 33 configs × `{Base, New_LG, v3_Main, U2_Prof}` (`101/101` unique binaries **100% bit-exact deterministic** across 3 runs; `SQ_INSTS_FLAT_LDS_ONLY == 0` everywhere). Note: `SQ_INSTS_BRANCH` is unsupported on `gfx906` (EXEC-mask scalar ops are counted in `SQ_INSTS_SALU`, while SOPP branch ops `s_cbranch_*`/`s_branch` are uncounted).

**Primary model-fidelity evidence (relative `% of Base` metrics & sign-agreement rate; raw absolute Pearson $r$ is dominated by scale across 5 orders of magnitude and is not used as primary evidence):**

| Validation Metric (Test-Profile Prediction vs `rocprof` Measured) | Value | Interpretation |
|---|---:|---|
| Control-flow `SALU` vs `(ElimBranch − GuardCost)` (99 pts) | **Spearman $\rho = 0.8513$**, median ratio **`0.714`** (IQR `[0.474, 1.177]`) | Matches expected `4/7 = 0.571` (`SALU` share of $\kappa_2=7$; exact `0.571` on `athena_hlld` and `dct_bs4/8/16`). |
| Sign agreement (`pred Δ > 0` vs `meas Δ > 0`, 93 non-zero pts) | **$W$-weighted: `61/93` (`65.6%`)** vs $W=1$: `41/93` (`44.1%`) | On `U2_Prof` (32 non-zero configs): **`22/32` (`68.8%`)** for $W$-weighted vs `14/32` (`43.8%`) for $W=1$. |
| Relative total-instruction correlation (`% of Base`, 99 pts) | Pearson $r = 0.07\text{–}0.31$, Spearman $\rho = 0.10\text{–}0.26$ | Weak relative correlation driven by downstream `opt -O3`/`llc -O3` VALU effects (LDS static-offset folding loss on `pcm_bs32/64`, `smin`/`smax` & select-folding on `ms`/`dct`/`bit`/`quantlib`; documented in [KNOWN_ISSUES.md](KNOWN_ISSUES.md)). |

![U3a Predicted vs Measured Instruction Savings on gfx906](experiments/u3a/u3a_pred_vs_meas_gfx906.png)

---

## 3. Correctness, Determinism, Compile Time & Certified Rate (All 33 Configs)

| Metric | `v3.0-unified-pipeline` | `U2d` (`e15085ce1`) | `U3b` (`04a453ade`) | **`v4.0` (`c995c6acf`)** |
|---|---:|---:|---:|---:|
| Unit tests (`test_b2b/*.ll`, 3 DDG modes) | 78 / 78 | 78 / 78 | 78 / 78 | **78 / 78 PASS** |
| `opt -verify` (all 33 configs) | 33 / 33 | 33 / 33 | 33 / 33 | **33 / 33 PASS** |
| B3 DDG/ILP audit errors | 0 | 0 | 0 | **0** |
| Unique ILP solves Certified | 435 / 448 (97.10%) | 485 / 494 (98.18%) | 566 / 576 (98.26%) | **529 / 537 (98.51%)** |
| Determinism (5× seq + 8-way concurrent) | PASS | PASS | PASS | **PASS (0 diffs)** |
| Sequential 33-config compile time (solo) | 86.43 s | ~106 s | 120.11 s | **108.90 s** (max `lud_bs32` 21.3 s) |

---

## 4. Real-GPU Summary on `z390` (AMD Radeon VII `gfx906`, ROCm 6.3.4, All 33 Configs)

Statistical verdict rule across all tables: `|median - 1| > 0.5%`, 95% Bootstrap CI (10,000 resamples) excludes `1.0`, exact two-sided Wilcoxon signed-rank `p < 0.05`. Numerical verification: **33 / 33 PASS**.

### 4.1 Geomean Speedup & Win / Tie / Loss Across All 33 Configs

| Variant | Geomean vs `Base` (W/T/L) | Geomean vs `New_LG` (W/T/L) | Geomean vs `v3_Main` (W/T/L) | Geomean vs `U2_Prof` (W/T/L) |
|---|---:|---:|---:|---:|
| `New_LG` (`v2.0`) | `1.1272x` (23W / 9T / 1L) | `1.0000x` | `0.9981x` (1W / 30T / 2L) | — |
| `v3_Main` (`v3.0`) | `1.1295x` (26W / 6T / 1L) | `1.0019x` (2W / 30T / 1L) | `1.0000x` | — |
| `U2_Prof` (`e15085ce1`) | `1.1293x` (24W / 7T / 2L) | `1.0030x` (7W / 22T / 4L) | `1.0009x` (8W / 20T / 5L) | `1.0000x` |
| `U3b` (`04a453ade`) | `1.1346x` (24W / 7T / 2L) | `1.0074x` (8W / 22T / 3L) | `1.0053x` (9W / 20T / 4L) | `1.0047x` (2W / 30T / 1L) |
| **`v4.0` (train profile)** | **`1.1352x` (25W / 6T / 2L)** | **`1.0082x` (11W / 18T / 4L)** | **`1.0061x` (12W / 16T / 5L)** | **`1.0062x` (7W / 22T / 4L)** |
| `v4.0` no-profile `p = 0.00` | `1.0036x` (6W / 22T / 5L) | — | — | — |
| `v4.0` no-profile `p = 0.25` | `1.0443x` (12W / 15T / 6L) | — | — | — |
| `v4.0` no-profile `p = 0.50` | `1.1138x` (15W / 14T / 4L) | — | — | — |
| **`v4.0` no-profile `p = 0.75`** | **`1.1326x` (25W / 6T / 2L)** | — | — | — |
| `v4.0` no-profile `p = 1.00` | `1.1271x` (25W / 6T / 2L) | — | — | — |

### 4.2 Per-Config Speedups vs `Base` (All 33 Configs)

| Config | `New_LG` | `v3_Main` | `U2_Prof` | **`v4.0`** | `v4.0 / v3_Main` | `v4 p=0.0` | `v4 p=0.25` | `v4 p=0.50` | `v4 p=0.75` | `v4 p=1.00` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `athena_hlld` | 1.0117x | 1.0117x | 1.0051x | **1.0129x** | 1.0013x (NOISE) | 1.0000x | 1.0000x | 1.0000x | 0.9937x | 1.0252x |
| `bit_bs32` | 1.0138x | 1.0138x | 1.0186x | **1.0186x** | 1.0046x (NOISE) | 0.9962x | 0.9999x | 0.9996x | 1.0138x | 1.0138x |
| `bit_bs64` | 1.0449x | 1.0449x | 1.0729x | **1.0729x** | 1.0281x (FASTER) | 1.0004x | 1.0000x | 1.0032x | 1.0449x | 1.0449x |
| `bit_bs128` | 1.0707x | 1.0707x | 1.0872x | **1.0872x** | 1.0159x (FASTER) | 0.9950x | 0.9970x | 1.0000x | 1.0707x | 1.0707x |
| `bit_bs256` | 1.1076x | 1.1076x | 1.1225x | **1.1225x** | 1.0099x (FASTER) | 0.9993x | 0.9985x | 0.9966x | 1.1076x | 1.1076x |
| `cholla_exact` | 1.1434x | 1.1447x | 1.1735x | **1.1757x** | 1.0274x (FASTER) | 1.0000x | 1.0000x | 1.0066x | 1.1451x | 1.1757x |
| `cholla_hlld` | 1.1031x | 1.0983x | 1.0983x | **1.0705x** | 0.9741x (SLOWER) | 0.9993x | 1.1019x | 1.1028x | 1.1021x | 1.0705x |
| `dct_bs4` | 1.0001x | 1.0001x | 1.0001x | **1.0001x** | 1.0000x (NOISE) | 1.0000x | 1.0001x | 1.0001x | 1.0001x | 1.0001x |
| `dct_bs8` | 0.9999x | 0.9999x | 0.9999x | **0.9999x** | 1.0000x (NOISE) | 1.0001x | 0.9999x | 0.9999x | 0.9999x | 0.9999x |
| `dct_bs16` | 1.0402x | 1.0402x | 1.0402x | **1.0402x** | 1.0000x (NOISE) | 1.0009x | 1.0402x | 1.0402x | 1.0402x | 1.0402x |
| `hydro_cal` | 1.3113x | 1.3118x | 1.2442x | **1.3052x** | 0.9936x (SLOWER) | 1.0652x | 1.3082x | 1.3085x | 1.3086x | 1.0859x |
| `lud_bs8` | 1.0104x | 1.0135x | 1.0047x | **1.0047x** | 0.9954x (NOISE) | 1.0004x | 1.0047x | 1.0047x | 1.0047x | 1.0047x |
| `lud_bs16` | 1.0135x | 1.0122x | 1.0113x | **1.0113x** | 1.0023x (NOISE) | 0.9996x | 1.0101x | 1.0093x | 1.0111x | 1.0113x |
| `lud_bs32` | 1.0022x | 1.0071x | 1.0071x | **1.0071x** | 1.0000x (NOISE) | 1.0011x | 1.0071x | 1.0071x | 1.0071x | 1.0071x |
| `lud_bs64` | 1.0024x | 1.0024x | 1.0005x | **1.0005x** | 1.0011x (NOISE) | 1.0005x | 1.0024x | 1.0024x | 1.0024x | 1.0024x |
| `ms_bs32` | 1.2512x | 1.2512x | 1.2522x | **1.2522x** | 0.9989x (NOISE) | 0.9927x | 1.2522x | 1.2522x | 1.2522x | 1.2522x |
| `ms_bs64` | 1.2523x | 1.2523x | 1.2519x | **1.2519x** | 1.0006x (NOISE) | 0.9967x | 1.2519x | 1.2519x | 1.2519x | 1.2519x |
| `ms_bs128` | 1.2436x | 1.2436x | 1.2452x | **1.2452x** | 1.0042x (NOISE) | 0.9945x | 1.2452x | 1.2452x | 1.2452x | 1.2452x |
| `ms_bs256` | 1.2369x | 1.2369x | 1.2378x | **1.2378x** | 1.0010x (NOISE) | 0.9930x | 1.2378x | 1.2378x | 1.2378x | 1.2378x |
| `nqu_bs64` | 1.0134x | 1.0134x | 1.0134x | **1.0308x** | 1.0192x (FASTER) | 1.0334x | 0.9931x | 0.9931x | 1.0168x | 1.0168x |
| `nqu_bs96` | 1.0099x | 1.0099x | 1.0099x | **1.0257x** | 1.0169x (FASTER) | 1.0266x | 0.9869x | 0.9869x | 1.0174x | 1.0174x |
| `nqu_bs128` | 1.0136x | 1.0136x | 1.0136x | **1.0293x** | 1.0174x (FASTER) | 1.0301x | 0.9892x | 0.9892x | 1.0182x | 1.0182x |
| `nqu_bs256` | 1.0043x | 1.0043x | 1.0043x | **1.0204x** | 1.0152x (FASTER) | 1.0177x | 0.9867x | 0.9867x | 1.0144x | 1.0144x |
| `opencv_hsv_lab` | 1.0876x | 1.0876x | 1.0932x | **1.0288x** | 0.9709x (SLOWER) | 1.0181x | 0.9927x | 0.9927x | 1.0860x | 1.0810x |
| `pcm_bs32` | 1.4341x | 1.4182x | 1.4341x | **1.4341x** | 1.0111x (FASTER) | 1.0001x | 1.0001x | 1.4354x | 1.4354x | 1.4354x |
| `pcm_bs64` | 1.3439x | 1.3532x | 1.3440x | **1.3439x** | 0.9932x (SLOWER) | 1.0000x | 1.0000x | 1.3448x | 1.3448x | 1.3448x |
| `pcm_bs128` | 1.8862x | 1.8862x | 2.0230x | **2.0034x** | 1.0617x (FASTER) | 0.9703x | 0.9703x | 2.0009x | 1.9992x | 2.0007x |
| `pcm_bs256` | 1.7188x | 1.7188x | 1.7188x | **1.7187x** | 1.0000x (NOISE) | 1.0043x | 1.0043x | 1.7187x | 1.7180x | 1.7187x |
| `quantlib_ivol` | 1.2178x | 1.2178x | 1.2143x | **1.2155x** | 0.9985x (NOISE) | 1.0001x | 1.2173x | 1.2173x | 1.2178x | 1.2178x |
| `rsbench_faddeeva` | 0.9998x | 1.0684x | 1.0893x | **1.0893x** | 1.0198x (FASTER) | 0.9998x | 0.9998x | 1.0893x | 1.0893x | 1.0893x |
| `srad_bs16` | 1.1465x | 1.1465x | 0.9835x | **1.1830x** | 1.0237x (FASTER) | 0.9922x | 1.1585x | 1.1585x | 1.1569x | 1.1617x |
| `srad_bs32` | 0.9712x | 0.9712x | 1.0152x | **0.9757x** | 1.0046x (NOISE) | 0.9956x | 0.9679x | 0.9679x | 0.9693x | 0.9746x |
| `su2_ausm_up` | 1.0001x | 1.0001x | 0.9915x | **0.9915x** | 0.9932x (SLOWER) | 1.0001x | 1.0001x | 1.0001x | 1.0001x | 0.9915x |
| **Geomean (33)** | **1.1272x** | **1.1295x** | **1.1293x** | **1.1352x** | **1.0061x** | **1.0036x** | **1.0443x** | **1.1138x** | **1.1326x** | **1.1271x** |
