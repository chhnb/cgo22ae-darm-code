# Frozen State — `v4.1-final` (`exp/v4.1`)

**Frozen Tag:** `v4.1-final` (on branch `exp/v4.1`)  
**Commits on `exp/v4.1`:** `64e640984` (`v4.1a`: measured $W$ table), `c3ff00ae9` (`v4.1b`: `RegionGroupingDP` unified interval DP), plus this freeze commit  
**Untouched Baselines & Ablations:**
- `v2.0-lagrangian-stage1` / `release/lagrangian-stage1` (`443bbf7bf`)
- `v3.0-unified-pipeline` (`123cb571b`)
- `v4.0-measured-objective` (`7c68d1df3`, retained as hand-weighted-$W$ / greedy-MultiWay ablation)

**Freeze Policy:** Paper main method is **`v4.1-final`**, frozen unconditionally before out-of-distribution (`E2`) evaluation. No model coefficients, tables, or heuristics are tuned based on the 32 development configurations (`hydro_cal` permanently dropped; all summaries below cover the **32 configs** across **14 kernels**).

---

## 1. Unified Measured Objective & Pipeline Architecture

Every optimization layer — **Stage-1 HiGHS 2-way MILP**, **Stage-2 B2B schedule evaluation**, **Region-level B2B/R2R/B2R**, and **Region-level multi-way + 2-way grouping (`RegionGroupingDP`)** — optimizes a single physically measurable quantity (**total dynamic wavefront ISA instructions saved across all wavefronts**) via **`DARMCostModel::evaluate(DARMCostTerms)`** in [DARMCostModel.h](llvm/lib/Transforms/CFMelder/DARMCostModel.h), with **zero hand-authored weight tables and zero benchmark-specific tuning**:

$$\text{evaluate}(T) = \underbrace{\sum_{(u,v)} n_{\text{both}} \cdot W_{u,v}}_{\text{MergedBenefit}} - \underbrace{\sum_{s} n_{\text{merged}} \cdot \sigma(s)}_{\text{SelectCost}} - \underbrace{\sum_{g} n_{\text{merged}} \cdot \kappa_g}_{\text{GuardSegmentCost}} - \underbrace{\sum_{u \in \text{spec}_L} (n_{\text{merged}} - n_L) W_u - \sum_{v \in \text{spec}_R} (n_{\text{merged}} - n_R) W_v}_{\text{SpeculationCost}} - \text{FlipXorCost} + \text{EliminatedBranchCredit}$$

| Component | Empirical / Measured Basis (`gfx906`, ROCm 6.3.4) |
|---|---|
| **Instruction Weight ($W$)** (`v4.1a`) | **`InstWeightTable::forGFX906()`** in [DARMCostModel.cpp](llvm/lib/Transforms/CFMelder/DARMCostModel.cpp), empirically measured across **418 / 418** isolated microbenchmark pairs (`experiments/w_microbench/measure_gfx906_w.py`, `gfx906_w_results.json`): ALU/VALU=1, load/store=1, uniform SALU=1 (deleted `W *= 0.2` and `CoalesceBonus`), `atomicrmw` by IR `syncscope` (`agent=1`, `system=11/14`), `minnum`/`maxnum` by `nnan` (`1` vs `3`), static ISA count for branchy/loopy ops (`i64` div/rem, `frem`, OCML `__ocml_*` transcendentals), and context folding (`W=0`) for constant-offset GEP feeding load/store/atomic and `fneg`/`fabs` feeding FP source-modifier ops. Shared identically across all callsites (including pure-diamond flattening). NVPTX retains unmeasured legacy fallback. |
| **Select Cost ($\sigma$)** (`U1a`) | **`SelectSigmaTable::forGFX906()`**, empirically measured across 108 kernel pairs (`experiments/sigma_microbench/measure_gfx906_sigma.py`): `i1(var,var)=5.0` (feeding `br`/`select`; `3.0` for `zext`), `i1(var,const)=1.0`, `i1(const,const)=0.0`; non-`i1` = `Diff32bWords + NonInline32bConstWords`; `ptr32(var,const_gep)=2.0`. |
| **Guard & Branch Cost ($\kappa_1, \kappa_2$)** (`U1c`) | $\kappa_1 = 4.0$ (1-way EXEC-mask guard), $\kappa_2 = 7.0$ (2-way EXEC-mask guard / R2R exit mismatch), measured on `gfx906` (`experiments/sigma_microbench/measure_gfx906_r2r_b2r.py`). Outer 2-way divergent branch credited at $n_{\text{both}}\kappa_2 + (n_{\text{br}} - n_{\text{both}})\kappa_1$. B2R `SafeRMWStore` priced at `3.0 * words + sigma(val)`. Non-foldable boolean ops (`s_xor_b64`, dispatch predicates) = `1.0`. |
| **Dynamic Wavefront Counts** (`U2a–U2d`) | Wavefront counts $(n_L, n_R, n_{\text{both}}, n_{\text{merged}}, n_{\text{br}}, n_{\text{br,both}})$ profiled on unmerged IR using **separate train inputs** via `llvm.amdgcn.ballot` + atomic counters (`experiments/div_profiler/instrument_u2_profile.py`), loaded via `-darm-profile=<file>` into `DARMProfileInfo` and propagated across all synthetic blocks. Profile-free static mode uses `-darm-default-div-prob=p` (`p = 1.0` for `v4.1_static`). |
| **Unified Region Grouping (`RegionGroupingDP`)** (`v4.1b`) | Standalone [RegionGroupingDP.h](llvm/lib/Transforms/CFMelder/RegionGroupingDP.h) / [RegionGroupingDP.cpp](llvm/lib/Transforms/CFMelder/RegionGroupingDP.cpp) unifying $n=2$ (`(a)/(b)/(c)`) and $n \ge 3$ multi-way regions in TreeDP: exact 1D interval DP for $3 \le n \le 16$ (`-darm-interval-dp-max-arms=16`, greedy fallback for $n > 16$) over `orig`/`best` arm versions using incremental per-`(i, version)` sandboxes, unified `⊕` (`B2B`/`B2R`/`R2B`/`R2R`) via `DDGB2BMelder` + `RegionMelder`, 100% additive sequential interval dispatch (per-interval hoisting, zero `mw.arm`/`mw.ft`), and flattened-vs-nested competition (`AUDIT_ELSEIF_COMPETE`) on every `else-if` ladder. |

---

## 2. U3a Hardware Counter Validation (`rocprof`, `gfx906`, 32 Configs)

Measured across all **32 configs** (excluding `hydro_cal`) with 8 supported SQ counters in 2 passes (`32/32` configs × `3` runs **100% bit-exact deterministic**; `SQ_INSTS_FLAT_LDS_ONLY == 0` everywhere). Replacing the hand-authored $W$ table (`v4.0`) with the `gfx906`-measured ISA $W$ table (`v4.1`) **triples** relative dynamic-instruction correlation against hardware counters:

| Model / Variant (32 Configs, Test-Profile Pred vs `rocprof`) | Rel. Pearson $r$ (`% Base`) | Rel. Spearman $\rho$ (`% Base`) | Sign Agreement (`pred != 0`) | Control-Flow `SALU` $\rho$ (Med. Ratio) |
|---|---:|---:|---:|---:|
| `v4.0` All 3 variants (96 pts, hand $W$) | `+0.0642` | `+0.2347` | `60/92` (`65.2%`) | `+0.8382` (`0.648`) |
| `v4.0` `U2_Prof` (32 pts, hand $W$) | `+0.1156` | `+0.2154` | `21/31` (`67.7%`) | `+0.8304` (`0.714`) |
| `v4.0` `U2_Prof` ($W=1$ unweighted ablation) | `+0.3054` | `-0.0324` | `13/31` (`41.9%`) | `+0.8304` (`0.714`) |
| **`v4.1_PGO` (`reprice`, measured ISA $W$)** | **`+0.6926`** | **`+0.6990`** | **`17/23` (`73.9%`)** (`23/32` all) | **`+0.9271` (`0.783`)** |
| **`v4.1_PGO` (`direct_test`, measured ISA $W$)** | **`+0.7695`** | **`+0.6524`** | **`17/26` (`65.4%`)** | — |
| **`v4.1_static` (`reprice`, measured ISA $W$)** | **`+0.6303`** | **`+0.5197`** | `18/31` (`58.1%`) | **`+0.8697`** |
| **`v4.1_static` (`direct_test`, measured ISA $W$)** | **`+0.6830`** | **`+0.5572`** | **`20/26` (`76.9%`)** | — |

---

## 3. Correctness, Determinism, ILP Certification & Compile Time (32 Configs)

| Metric | `v3.0` | `v4.0` (`c995c6acf`) | `v4.1a` (`64e640984`) | **`v4.1b / v4.1-final` (`c3ff00ae9`)** |
|---|---:|---:|---:|---:|
| Unit tests (`test_b2b/*.ll`, 3 DDG modes) | 78 / 78 | 78 / 78 | 78 / 78 | **78 / 78 PASS** |
| `opt -verify` (32 × 2 PGO/static) | 64 / 64 | 64 / 64 | 64 / 64 | **64 / 64 PASS** |
| B3 DDG/ILP audit errors | 0 | 0 | 0 / 978 | **0 / 992** |
| Unique ILP solves Certified (PGO / All) | 97.10% | 98.51% | — | **446/456 (97.81%) / 734/746 (98.39%)** |
| Determinism (5× seq + 8-way concurrent) | PASS | PASS | PASS | **PASS (0 diffs)** |
| `n = 2` equivalence vs `v4.1a` | — | — | — | **25 / 25 non-multiway 100% byte-identical** |
| Sequential 32-cfg solo compile time | 86.43 s (33) | 108.90 s (33) | 154.26 s (audit) | **146.29 s** (max `lud_bs32` 38.06 s) |

**`RegionGroupingDP` telemetry (32 PGO configs):** `n_hist = {2: 871, 3: 23, 4: 2, 6: 1, 7: 1, 9: 2}`, `op_calls = 1037`, `sandboxes = 123`, `greedy_fallback = 0`, `elseif_compete = 28` (`13` where flattened and nested differed). Note: the extra `~37 s` solo compile time vs `v4.0` comes from `v4.1a`'s flatter `W(load)=1` objective in HiGHS B&B on `lud_bs32` (`21.3 s → 38.1 s`), while `RegionGroupingDP` itself adds `< 0.1 s`.

---

## 4. Real-GPU Summary on `z390` (AMD Radeon VII `gfx906`, ROCm 6.3.4, 32 Configs / 14 Kernels)

Statistical verdict rule: `|median - 1| > 0.5%`, 95% Bootstrap CI excludes `1.0`, exact two-sided Wilcoxon signed-rank `p < 0.05`. Numerical verification: **32 / 32 PASS**. `DARM_orig` is the faithful standalone upstream artifact built from `e9bc05403` (`/tmp/darm_cgo22_orig_build/bin/opt`; times out `> 60 s` on `lud_bs32`).

### 4.1 8-Variant Aggregate Speedup vs `Base`

| Variant | 32-Config Geomean | 31-Config (excl. `lud_bs32`) | 14-Kernel Geomean | vs `Base` (W / T / L) |
|---|---:|---:|---:|---|
| `Base` (`opt -O3`) | `1.0000x` | `1.0000x` | `1.0000x` | — |
| `DARM_orig` (`e9bc05403`) | — (`lud_bs32` TIMEOUT) | `1.0610x` | `1.0356x` | 21W / 6T / 4L (31 cfg) |
| `New_LG` (`v2.0`) | `1.1217x` | `1.1256x` | `1.0998x` | 23W / 8T / 1L |
| `v3_Main` (`v3.0`) | `1.1238x` | `1.1278x` | `1.1048x` | 25W / 6T / 1L |
| `v4.0_static` (`p=1.0`, ablation) | `1.1276x` | `1.1316x` | `1.1082x` | 27W / 3T / 2L |
| `v4.0_PGO` (train prof, ablation) | `1.1303x` | `1.1344x` | `1.1080x` | 26W / 4T / 2L |
| **`v4.1_static` (`p=1.0`, main)** | **`1.0885x`** | **`1.0910x`** | **`1.0811x`** | **18W / 12T / 2L** |
| **`v4.1_PGO` (train prof, main)** | **`1.0653x`** | **`1.0670x`** | **`1.0659x`** | **15W / 12T / 5L** |

- **`v4.1_PGO` vs `v4.0_PGO`**: `0.9420x` geomean (`4W / 15T / 13L` under strict Wilcoxon + Bootstrap; `+1.54%` median on `opencv_hsv_lab` is `p = 0.123` NOISE). Dynamic hardware instructions (`TOTAL_INSTS`) are `-9.50%` vs `Base` (`v4.0_PGO`: `-9.69%`), with `v4.1_PGO` executing **fewer** dynamic instructions than `v4.0_PGO` on **15 / 32** configs (same on 8, more on 9).
- **`v4.1_PGO` vs `DARM_orig`**: `v4.1_PGO` outperforms `DARM_orig` on both 31-config (`1.0670x` vs `1.0610x`) and 14-kernel (`1.0659x` vs `1.0356x`) geomean while completing `lud_bs32` cleanly (`38.1 s` vs TIMEOUT).
- The GPU-time gap between `v4.1` and `v4.0` is analyzed in [KNOWN_ISSUES.md](KNOWN_ISSUES.md) (memory coalescing on `bit`/`ms`/`srad_bs16`, VGPR ceiling/scratch spill on `pcm_bs128`/`ms_bs128`, and instruction scheduling on `cholla_hlld`/`athena_hlld`/`rsbench_faddeeva`).

### 4.2 Per-Kernel Geomean Speedups vs `Base` (14 Kernels)

| Kernel | #cfg | `DARM_orig` | `New_LG` | `v3_Main` | `v4.0_static` | `v4.0_PGO` | **`v4.1_static`** | **`v4.1_PGO`** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `athena_hlld` | 1 | 0.9922x | 1.0116x | 1.0116x | 1.0246x | 1.0121x | **1.0450x** | **1.0053x** |
| `bit` | 4 | 1.0601x | 1.0583x | 1.0583x | 1.0586x | 1.0734x | **0.9993x** | **0.9984x** |
| `cholla_exact` | 1 | 1.1078x | 1.1433x | 1.1445x | 1.1758x | 1.1758x | **1.1722x** | **1.1722x** |
| `cholla_hlld` | 1 | 0.8364x | 1.1015x | 1.0976x | 1.0694x | 1.0694x | **1.0249x** | **1.0249x** |
| `dct` | 3 | 1.0125x | 1.0114x | 1.0114x | 1.0124x | 1.0124x | **1.0123x** | **1.0123x** |
| `lud` | 4 | 1.0059x* | 1.0099x | 1.0101x | 1.0098x | 1.0084x | **1.0088x** | **1.0081x** |
| `ms` | 4 | 1.1489x | 1.2475x | 1.2475x | 1.2438x | 1.2438x | **1.0770x** | **0.9086x** |
| `nqu` | 4 | 1.0413x | 1.0099x | 1.0099x | 1.0155x | 1.0264x | **1.0262x** | **1.0262x** |
| `opencv_hsv_lab` | 1 | 1.0228x | 1.0756x | 1.0756x | 1.0680x | 1.0445x | **1.0597x** | **1.0597x** |
| `pcm` | 4 | 1.2391x | 1.5811x | 1.5795x | 1.6052x | 1.6050x | **1.5362x** | **1.5431x** |
| `quantlib_ivol` | 1 | 1.1351x | 1.2172x | 1.2172x | 1.2175x | 1.2154x | **1.2123x** | **1.2112x** |
| `rsbench_faddeeva` | 1 | 1.0000x | 1.0004x | 1.0695x | 1.0898x | 1.0898x | **1.0815x** | **1.0815x** |
| `srad` | 2 | 0.9542x | 1.0551x | 1.0551x | 1.0602x | 1.0708x | **0.9862x** | **0.9954x** |
| `su2_ausm_up` | 1 | 1.0005x | 0.9991x | 0.9991x | 0.9922x | 0.9922x | **0.9993x** | **0.9993x** |
| **14-Kernel Geomean** | **32** | **1.0356x** | **1.0998x** | **1.1048x** | **1.1082x** | **1.1080x** | **1.0811x** | **1.0659x** |

*\*`DARM_orig` `lud` geomean is over 3 configs (`lud_bs8`, `lud_bs16`, `lud_bs64`) because `lud_bs32` times out `> 60 s`.*

### 4.3 Per-Config Speedups vs `Base` (All 32 Configs)

| Config | `DARM_orig` | `New_LG` | `v3_Main` | `v4.0_static` | `v4.0_PGO` | **`v4.1_static`** | **`v4.1_PGO`** | `v4.1_PGO / v4.0_PGO` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `athena_hlld` | 0.9922x | 1.0116x | 1.0116x | 1.0246x | 1.0121x | **1.0450x** | **1.0053x** | 0.9935x (SLOWER) |
| `bit_bs32` | 1.0152x | 1.0166x | 1.0166x | 1.0166x | 1.0198x | **1.0005x** | **1.0005x** | 0.9804x (SLOWER) |
| `bit_bs64` | 1.0424x | 1.0423x | 1.0423x | 1.0439x | 1.0741x | **1.0011x** | **0.9989x** | 0.9297x (SLOWER) |
| `bit_bs128` | 1.0677x | 1.0669x | 1.0669x | 1.0653x | 1.0852x | **0.9991x** | **0.9972x** | 0.9198x (SLOWER) |
| `bit_bs256` | 1.1177x | 1.1094x | 1.1094x | 1.1108x | 1.1170x | **0.9966x** | **0.9971x** | 0.8914x (SLOWER) |
| `cholla_exact` | 1.1078x | 1.1433x | 1.1445x | 1.1758x | 1.1758x | **1.1722x** | **1.1722x** | 0.9969x (NOISE) |
| `cholla_hlld` | 0.8364x | 1.1015x | 1.0976x | 1.0694x | 1.0694x | **1.0249x** | **1.0249x** | 0.9588x (SLOWER) |
| `dct_bs4` | 0.9998x | 0.9998x | 0.9998x | 1.0002x | 1.0002x | **1.0002x** | **1.0002x** | 1.0000x (NOISE) |
| `dct_bs8` | 0.9994x | 0.9996x | 0.9996x | 1.0007x | 1.0007x | **1.0000x** | **1.0000x** | 1.0002x (NOISE) |
| `dct_bs16` | 1.0388x | 1.0352x | 1.0352x | 1.0365x | 1.0365x | **1.0373x** | **1.0373x** | 1.0007x (NOISE) |
| `lud_bs8` | 1.0130x | 1.0178x | 1.0180x | 1.0147x | 1.0147x | **1.0093x** | **1.0093x** | 0.9975x (NOISE) |
| `lud_bs16` | 1.0091x | 1.0118x | 1.0125x | 1.0104x | 1.0104x | **1.0082x** | **1.0082x** | 0.9992x (NOISE) |
| `lud_bs32` | TIMEOUT | 1.0072x | 1.0069x | 1.0084x | 1.0084x | **1.0141x** | **1.0141x** | 0.9944x (NOISE) |
| `lud_bs64` | 0.9956x | 1.0030x | 1.0030x | 1.0057x | 1.0002x | **1.0036x** | **1.0008x** | 1.0007x (NOISE) |
| `ms_bs32` | 1.1558x | 1.2530x | 1.2530x | 1.2518x | 1.2518x | **1.2549x** | **0.9921x** | 0.7926x (SLOWER) |
| `ms_bs64` | 1.1478x | 1.2520x | 1.2520x | 1.2474x | 1.2474x | **1.2453x** | **0.9917x** | 0.7962x (SLOWER) |
| `ms_bs128` | 1.1492x | 1.2418x | 1.2418x | 1.2370x | 1.2370x | **0.6975x** | **0.6975x** | 0.5605x (SLOWER) |
| `ms_bs256` | 1.1431x | 1.2434x | 1.2434x | 1.2390x | 1.2390x | **1.2343x** | **0.9930x** | 0.8029x (SLOWER) |
| `nqu_bs64` | 1.0459x | 1.0143x | 1.0143x | 1.0192x | 1.0312x | **1.0331x** | **1.0331x** | 1.0003x (NOISE) |
| `nqu_bs96` | 1.0403x | 1.0092x | 1.0092x | 1.0153x | 1.0266x | **1.0265x** | **1.0265x** | 1.0014x (NOISE) |
| `nqu_bs128` | 1.0451x | 1.0103x | 1.0103x | 1.0144x | 1.0277x | **1.0292x** | **1.0292x** | 0.9999x (NOISE) |
| `nqu_bs256` | 1.0339x | 1.0059x | 1.0059x | 1.0131x | 1.0202x | **1.0159x** | **1.0159x** | 0.9944x (NOISE) |
| `opencv_hsv_lab` | 1.0228x | 1.0756x | 1.0756x | 1.0680x | 1.0445x | **1.0597x** | **1.0597x** | 1.0154x (NOISE) |
| `pcm_bs32` | 1.2918x | 1.4340x | 1.4182x | 1.4355x | 1.4340x | **1.4164x** | **1.4299x** | 0.9972x (NOISE) |
| `pcm_bs64` | 1.2448x | 1.3439x | 1.3532x | 1.3448x | 1.3439x | **1.3494x** | **1.3589x** | 1.0111x (FASTER) |
| `pcm_bs128` | 1.2685x | 1.8869x | 1.8869x | 2.0010x | 2.0034x | **1.5912x** | **1.5932x** | 0.7952x (SLOWER) |
| `pcm_bs256` | 1.1555x | 1.7187x | 1.7187x | 1.7188x | 1.7188x | **1.8313x** | **1.8315x** | 1.0656x (FASTER) |
| `quantlib_ivol` | 1.1351x | 1.2172x | 1.2172x | 1.2175x | 1.2154x | **1.2123x** | **1.2112x** | 0.9966x (NOISE) |
| `rsbench_faddeeva` | 1.0000x | 1.0004x | 1.0695x | 1.0898x | 1.0898x | **1.0815x** | **1.0815x** | 0.9921x (SLOWER) |
| `srad_bs16` | 0.9408x | 1.1465x | 1.1465x | 1.1591x | 1.1721x | **0.9769x** | **0.9850x** | 0.8364x (SLOWER) |
| `srad_bs32` | 0.9677x | 0.9709x | 0.9709x | 0.9698x | 0.9783x | **0.9956x** | **1.0059x** | 1.0263x (FASTER) |
| `su2_ausm_up` | 1.0005x | 0.9991x | 0.9991x | 0.9922x | 0.9922x | **0.9993x** | **0.9993x** | 1.0075x (FASTER) |
| **Geomean (32)** | — | **1.1217x** | **1.1238x** | **1.1276x** | **1.1303x** | **1.0885x** | **1.0653x** | **0.9420x** |
| **Geomean (31)** | **1.0610x** | **1.1256x** | **1.1278x** | **1.1316x** | **1.1344x** | **1.0910x** | **1.0670x** | — |
