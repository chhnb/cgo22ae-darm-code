# Frozen State — `v4.3-final` (`exp/v4.2`)

**Paper Main Method (Frozen Tag):** `v4.3-final` (on branch `exp/v4.2`, code commit `88cc20af3`) — **Empirical `gfx906` SIMD-Cycle Cost Model** (static `p=1.0` default; PGO as extension)  
**Ablation Tag:** `v4.2d-final` (`6eb8c1212`) — **Instruction-Count Cost Model** (identical pipeline + Stage A R2R fixes + Stage B2 LagFlow dep-aware NW + `v4.2c` `SpillChecker` + `v4.2a` canonicalization; reproduced bit-for-bit in `v4.3-final` via `-darm-cost-mode=insts`)  
**Historical Reference Tag:** `v4.0c-candidate` (`d979b7f09`) — `v4.0-measured-objective` (`7c68d1df3`) + cherry-picked `v4.2a` pre-CFMelder canonicalization (`dfacc97ce`)  
**Untouched Historical Tags:**
- `v2.0-lagrangian-stage1` / `release/lagrangian-stage1` (`443bbf7bf`)
- `v3.0-unified-pipeline` (`123cb571b`)
- `v4.0-measured-objective` (`7c68d1df3`)
- `v4.1-final` (`d15e7e161`)

**Freeze Policy:** Version roles (`v4.3-final` main, `v4.2d-final` instruction-count ablation, `v4.0c-candidate` historical reference) are locked **before** out-of-distribution (`E2`) evaluation and will not be altered afterward. All cycle costs come strictly from `gfx906` microbenchmarks (`experiments/cycle_microbench/`) with **zero fitting on the 32 development configurations**. `hydro_cal` is excluded; all dev summaries cover **32 configurations / 14 kernels**, uniformly pre-canonicalized (`SROA → EarlyCSE → NewGVN → InstCombine`) and compared against canonicalized `Base_c`.

---

## 1. Change Log (`v4.0` → `v4.3-final`)

| Stage / Tag | Commit | Summary |
|---|---|---|
| `v4.0-measured-objective` | `7c68d1df3` | Measured $\sigma$ (`U1a`), $\kappa_1/\kappa_2$ (`U1c`), dynamic profile propagation (`U2`), unified TreeDP + greedy MultiWay (`U3c`), hand-authored $W$. |
| `v4.1-final` | `d15e7e161` | `v4.1a` (`64e640984`): 418-pair measured `gfx906` ISA $W$ table; `v4.1b` (`c3ff00ae9`): exact 1D interval DP `RegionGroupingDP` ($3 \le n \le 16$). |
| `v4.2a` (`v4.0c-candidate`) | `dfacc97ce` (`d979b7f09`) | Built-in pre-CFMelder SSA canonicalization (`SROA → EarlyCSE → NewGVN → InstCombine`) applied uniformly to `Base_c` and all variants; resolves pre-GVN duplicate-SSA select inflation (`ms` `0.993x → 1.206x`). |
| `v4.2b` | `382278158` | Sandbox `llc -O3` hard scratch-spill feasibility constraint (`SpillChecker.{h,cpp}`): rejects any plan increasing `.amdhsa_private_segment_fixed_size` above baseline. |
| `v4.2c` | `25415504c` | Moved `SpillChecker` inside bottom-up `RegionGroupingDP` (with ranked alternative candidates + single whole-function root verification). |
| Stage A (`v4.2d`) | `de9781589` | Fixed two `RegionMelder.cpp` accounting bugs: (1) `ExitMismatch` penalized only when `ExitBlocks.first != ExitBlocks.second`; (2) R2R credits eliminated internal conditional branches (`n_both * κ1/κ2`). Restores `bit_bs32..256` (`1.00x → 1.02–1.13x`). |
| Stage B (`v4.2d-final`) | `6eb8c1212` | B1 audit + B2 `LagrangianFlowMatcher::refineDepAwareMonotoneNW`: iterative dependency-aware monotone NW primal recovery with producer-savings credit & shared-select amortization (`lud_bs16`: `obj 34→282`, `pcm_bs128`: `obj 424→485`, 0B spill, faster solve). |
| Stage C | `c0b17a587` | Complete `gfx906` empirical SIMD-cycle microbenchmark suite (`experiments/cycle_microbench/`): C1 throughput, C2 latency-exposed loads/atomics across $O$, C3 $\sigma / \kappa_1(O) / \kappa_2(O) / \text{FlipXor}$, supplemental ops, and C4 hardware verification (including `HW_REG_HW_ID` + `s_memtime` SE SPI cap discovery). |
| Stage D (`v4.3`) | `a37979a74` | `DARMCostModel` switched to `gfx906` SIMD cycles (`-darm-cost-mode=cycles` default; `insts` preserves exact `v4.2d-final`), per-function baseline occupancy $O_f \in [1.0, 8.533]$ parsed from existing baseline `llc` `.s` (0 extra `llc` calls), linear interpolation on $O$, and `-darm-global-load-tier=l2|l1|hbm` for sensitivity. |
| Stage E4 (`v4.3-final`) | `88cc20af3` | Symmetric audit fixes: (1) retain non-kernel device helpers & synthesize `alwaysinline` opaque inline-asm stubs for unresolved `@__ocml_*`/`@__ockl_*` in `SpillChecker` sandbox when bitcode is unlinked (eliminating fake 16 KB ABI call frames & `+30..+124` VGPR inflation across all 7 OSS kernels); (2) align 1/2/4-issue basic VALU/SALU ops to exact hardware SIMD issue quanta (`4.0 / 8.0 / 16.0` cycles/wave64) to eliminate $\pm 0.1\text{–}0.2$ cycle measurement-jitter sign flips vs `select = 4.0`. |

---

## 2. Empirical `gfx906` Cycle Cost Model (`v4.3-final`)

**Microbenchmark Scripts & Raw Data:**
- [measure_gfx906_cycles.py](experiments/cycle_microbench/measure_gfx906_cycles.py) → [gfx906_cycle_results.json](experiments/cycle_microbench/gfx906_cycle_results.json)
- [measure_gfx906_cycles_supp.py](experiments/cycle_microbench/measure_gfx906_cycles_supp.py) → [gfx906_cycle_supp.json](experiments/cycle_microbench/gfx906_cycle_supp.json)

**Unified Physical Unit & Denominator:** Every throughput (C1), latency-exposed (C2), and control/select (C3) measurement uses the identical metric on AMD Radeon VII (`gfx906`, 60 CUs = 4 SEs × 15 CUs/SE, 240 SIMDs, L1 = 16 KB/CU, L2 = 8 MB, 0B spill):
$$\text{Cost}(\text{op}, O) = \frac{\text{GRBM\_GUI\_ACTIVE}(\text{targ}) - \text{GRBM\_GUI\_ACTIVE}(\text{base})}{O_{\text{eff}} \cdot N}$$
where $O_{\text{eff}} = \text{SQ\_WAVES} / 240$ is resident wavefronts per SIMD and $N$ is operations executed per wavefront. Hardware inspection via `HW_REG_HW_ID` + `s_memtime` verified that each `gfx906` Shader Engine caps concurrent wavefronts at **512 waves/SE** (**2048 waves GPU-wide**), yielding a whole-GPU steady-state occupancy ceiling of $O_{\text{sat}} = 2048 / 240 = 8.533$ waves/SIMD (`grid=512, block=256`). Per-function occupancy $O_f \in [1.0, 8.533]$ is computed from baseline `llc` VGPR, SGPR, static LDS, `amdgpu-flat-work-group-size`, and `s_barrier` presence (8 barrier slots/CU), and latency/branch tables are linearly interpolated on $O \in \{1, 2, 4, 6, 8, 8.533\}$.

### 2.1 Occupancy-Dependent Latency & Control Tables (Cycles / Wave64)

| Operation / Term | $O=1$ | $O=2$ | $O=4$ | $O=6$ | $O=8$ | $O_{\text{sat}}=8.53$ | Notes |
|---|---:|---:|---:|---:|---:|---:|---|
| `load_lds_32` / `atomic_lds_32` | 63.0 | 31.4 | 15.3 | 9.9 | 7.3 | 7.3 | Conflict-free LDS bank chase; `ds_read_b32` issue floor at $O \ge 8$ |
| `load_lds_64` | 63.1 | 31.4 | 15.8 | 15.3 | 15.3 | 15.3 | Hits `ds_read_b64` bandwidth floor at $O \ge 6$ |
| `atomic_lds_64` | 67.0 | 33.4 | 18.2 | 15.3 | 15.3 | 15.3 | — |
| `load_g_l2_32` (**default**) | 301.3 | 146.6 | 75.2 | 50.8 | 39.0 | 36.9 | 2 MB working set (`L2Hit = 99%`, `L1Miss = 99.4%`) |
| `load_g_l2_64` (**default**) | 313.0 | 153.6 | 80.3 | 65.6 | 63.6 | 63.6 | 64-bit L2 bandwidth floor at $O \ge 6$ |
| `atomic_g_l2_32` / `64` | 298.6 / 317.0 | 147.3 / 155.6 | 75.5 / 79.5 | 50.7 / 65.3 | 39.0 / 63.6 | 36.8 / 63.6 | System-scope CAS max/min adds `+40 / +52` VALU cycles |
| `load_g_l1_32` / `64` (E3 `l1`) | 158.6 / 162.6 | 75.0 / 81.0 | 36.7 / 62.7 | 24.0 / 62.6 | 20.5 / 62.6 | 20.4 / 62.6 | 2 KB working set (`L1Hit = 99.9%`) |
| `load_g_hbm_32` / `64` (E3 `hbm`) | 558.3 / 575.7 | 285.8 / 292.6 | 146.8 / 149.3 | 96.2 / 99.4 | 74.2 / 76.8 | 69.6 / 73.2 | 64 MB working set (`L2Hit = 5.7%`) |
| `load_scratch_32` (`SafeRMWLoad`) | 463.6 | 293.9 | 163.0 | 136.4 | 130.0 | 130.0 | Coalesced `buffer_load_dword` (`scr=272, vrd/op=1.00`) |
| **$\kappa_1(O)$ (`br_1way_div`)** | **40.7** | **18.9** | **9.7** | **7.6** | **7.2** | **7.2** | Divergent 1-way `s_and_saveexec + s_cbranch_execz + s_or` |
| **$\kappa_2(O)$ (`br_2way_div`)** | **57.2** | **24.9** | **11.7** | **9.3** | **8.3** | **8.3** | Divergent 2-way `if-else` EXEC-mask split |

### 2.2 Throughput & Select Costs (Flat Across $O$, Cycles / Wave64)

| Class | Operations | Measured ($O=4$) | Model Value |
|---|---|---:|---:|
| 1-issue VALU/SALU | `add/sub/and/or/xor_i32`, `shl_i32`, `fadd/fsub/fmul/fma_f32/f16`, `icmp`, `fcmp_f32`, `cvt_32`, `gep_var_as3`, `sel_i32_vv`, `sel_i1_vc`, `flip_xor`, `salu_add/mul` | 3.81 – 4.11 | **4.0** |
| 2-issue VALU | `add/sub/and/or/xor_i64`, `shl_i64`, `mul_i32`, `min/max_ieee`, `fcmp_f64`, `fpext/fptrunc`, `gep_var_as1`, `sel_i64_vv`, `sel_ptr_vc`, `sel_i32_vc_noninl` | 7.74 – 8.31 | **8.0** |
| 4-issue FP64 | `fadd_f64`, `fmul_f64`, `fma_f64` (Vega20 1/4-rate FP64) | 15.86 – 15.87 | **16.0** |
| `select i1 (var,var)` | 5-op AMDGPU mask sequence (`sel_i1_vv`) | 13.79 | **13.8** |
| Stores (throughput) | `store_lds_32 / 64`, `store_global_32 / 64`, `store_scratch_32` | 15.8 / 23.4, 72.1 / 146.3, 129.1 | **15.8 / 23.4, 72.1 / 146.3, 129.1** |
| Int mul/div/rem | `mul_i64`, `udiv/sdiv/urem/srem_i32`, `udiv/sdiv_i64` | 27.6, 55.8/79.9/47.9/68.0, 139.8/139.6 | **exact measured** |
| FP div/rem/math | `fdiv_f32/f64`, `frem_f32/f64`, `sqrt_f32/f64`, `exp/log/sin/cos/pow_f32/f64` | 60.9/209.6, 118.0/216.2, 80.5/243.8, 68.2–1463.1 | **exact measured** |

---

## 3. Stage E2' Model Validation (`gfx906`, All 32 Configs)

Dynamic test-input predictions (`profiles_test`, exact TreeDP telescoping sum across all committed B2B/R2R/B2R/MultiWay merges; wave-cycles divided by $\min(240, \text{SQ\_WAVES})$ active SIMDs for 1:1 `GRBM_GUI_ACTIVE` units) vs measured `rocprof` counters and wall-clock runtime (`Base_c` baseline):

| Model / Variant | Target HW Counter | Rel. Pearson $r$ (HW) | Rel. Spearman $\rho$ (HW) | Sign (HW) | Rel. Pearson $r$ (**Runtime**) | Rel. Spearman $\rho$ (**Runtime**) | Sign (**Runtime**) |
|---|---|---:|---:|---:|---:|---:|---:|
| **`v4.3_static` (cycles, main)** | `GRBM_GUI_ACTIVE` | `+0.5023` | `+0.2424` | `22/27` (`81.5%`) | **`+0.5396`** | **`+0.3949`** | **`22/25` (`88.0%`)** |
| **`v4.3_PGO` (cycles, ext.)** | `GRBM_GUI_ACTIVE` | **`+0.6076`** | **`+0.3885`** | `20/26` (`76.9%`) | **`+0.6806`** | **`+0.5219`** | **`22/25` (`88.0%`)** |
| `v4.2d_static` (insts, ablation) | `TOTAL_INSTS` | `+0.6954` | `+0.5597` | `20/30` (`66.7%`) | `+0.3191` | `+0.2411` | `24/25` (`96.0%`) |
| `v4.2d_PGO` (insts, ablation) | `TOTAL_INSTS` | `+0.6819` | `+0.6142` | `23/30` (`76.7%`) | `+0.3120` | `+0.1907` | `24/25` (`96.0%`) |

**Key Takeaway:** `v4.2d` accurately predicts dynamic hardware instruction count (`r = +0.695`), but instruction count correlates weakly with wall-clock GPU execution time (`r = +0.312–0.319`). Switching to empirically measured `gfx906` cycles (`v4.3`) **more than doubles** runtime correlation (`r: +0.312 → +0.681` in PGO, `+0.319 → +0.540` in static; Spearman $\rho: +0.191 → +0.522$).

---

## 4. Stage E1 Dev Evaluation & Compile Time (`z390`, `gfx906`, ROCm 6.3.4, 32 Configs / 14 Kernels)

All variants interleaved within the same round with `Base_c` and `v40_static_c`. Paired verdict rule: `|median - 1| > 0.5%`, 95% Bootstrap CI excludes `1.0`, exact two-sided Wilcoxon `p < 0.05`.

### 4.1 Aggregate Summary (vs `Base_c` and vs `v40_static_c`)

| Variant | 32-Config Geomean | 14-Kernel Geomean | vs `Base_c` (F / N / S) | vs `v40_static_c` (F / N / S) | 32-cfg Compile Time (`llc` share) |
|---|---:|---:|---|---|---:|
| `Base_c` (canonicalized) | `1.0000x` | `1.0000x` | — | — | — |
| `v40_static_c` (`v4.0c-candidate`) | `1.1204x` | `1.1004x` | 24 F / 6 N / 2 S | — | ~109 s (no `llc`) |
| `v40_PGO_c` (`v4.0c-candidate`) | `1.1234x` | `1.1010x` | 24 F / 6 N / 2 S | 9 F / 22 N / 1 S | ~109 s (no `llc`) |
| `v42d_static` (`v4.2d-final`, ablation) | `1.1175x` | `1.0974x` | 23 F / 8 N / 1 S | 9 F / 19 N / 4 S | 601.4 s (319.9 s, 53.2%) |
| `v42d_PGO` (`v4.2d-final`, ablation) | `1.1200x` | `1.0967x` | 23 F / 8 N / 1 S | 12 F / 15 N / 5 S | 588.4 s (306.4 s, 52.1%) |
| **`v43_static` (`v4.3-final`, MAIN)** | **`1.1145x`** | **`1.0955x`** | **21 F / 9 N / 2 S** | **6 F / 23 N / 3 S** | **613.0 s (321.3 s, 52.4%, med 1.06 s)** |
| **`v43_PGO` (`v4.3-final`, ext.)** | **`1.1183x`** | **`1.0988x`** | **20 F / 9 N / 3 S** | **8 F / 18 N / 6 S** | **547.5 s (297.2 s, 54.3%, med 0.94 s)** |

### 4.2 Stage E3 Global-Load Cache-Tier Sensitivity (14 Explore Configs, Interleaved)

| Variant | 14-Cfg Geomean (vs `Base_c`) | Identical `.s` vs `L2` | Divergent Config |
|---|---:|---:|---|
| `v43_l1` (`-darm-global-load-tier=l1`) | `1.1176x` | **13 / 14** | `lud_bs16` (`1.0020x` vs `0.9945x`) |
| `v43_static` (`l2`, default) | `1.1170x` | 14 / 14 | — |
| `v43_hbm` (`-darm-global-load-tier=hbm`) | `1.1176x` | **13 / 14** | `lud_bs16` (`1.0020x` vs `0.9945x`) |

### 4.3 Per-Kernel Geomean Speedups vs `Base_c` (14 Kernels)

| Kernel | #cfg | `v40_static_c` | `v40_PGO_c` | `v42d_static` | `v42d_PGO` | **`v43_static`** | **`v43_PGO`** |
|---|---:|---:|---:|---:|---:|---:|---:|
| `athena_hlld` | 1 | 1.0250x | 1.0129x | 1.0454x | 1.0059x | **1.0250x** | **1.0129x** |
| `bit` | 4 | 1.0613x | 1.0756x | 1.0606x | 1.0781x | **1.0606x** | **1.0781x** |
| `cholla_exact` | 1 | 1.1760x | 1.1760x | 1.1723x | 1.1723x | **1.1765x** | **1.1766x** |
| `cholla_hlld` | 1 | 1.0703x | 1.0703x | 1.0262x | 1.0262x | **1.0690x** | **1.0703x** |
| `dct` | 3 | 1.0116x | 1.0116x | 1.0116x | 1.0116x | **1.0116x** | **1.0116x** |
| `lud` | 4 | 1.0029x | 1.0025x | 1.0030x | 1.0019x | **1.0018x** | **1.0007x** |
| `ms` | 4 | 1.2061x | 1.2061x | 1.2061x | 1.2061x | **1.2061x** | **1.2061x** |
| `nqu` | 4 | 1.0152x | 1.0254x | 1.0268x | 1.0268x | **1.0015x** | **0.9911x** |
| `opencv_hsv_lab` | 1 | 1.0422x | 1.0304x | 1.0655x | 1.0655x | **1.0220x** | **1.0220x** |
| `pcm` | 4 | 1.6048x | 1.6047x | 1.6025x | 1.6176x | **1.6099x** | **1.6114x** |
| `quantlib_ivol` | 1 | 1.2183x | 1.2163x | 1.2133x | 1.2121x | **1.2183x** | **1.2163x** |
| `rsbench_faddeeva` | 1 | 1.0452x | 1.0452x | 1.0687x | 1.0687x | **1.0776x** | **1.0776x** |
| `srad` | 2 | 1.0637x | 1.0732x | 0.9900x | 0.9958x | **0.9922x** | **1.0414x** |
| `su2_ausm_up` | 1 | 0.9911x | 0.9911x | 1.0000x | 1.0000x | **1.0000x** | **1.0000x** |
| **14-Kernel Geomean** | **32** | **1.1004x** | **1.1010x** | **1.0974x** | **1.0967x** | **1.0955x** | **1.0988x** |

### 4.4 Per-Config Speedups & Compile Times (All 32 Configs)

| Config | $O_f$ | `v40_static_c` | `v40_PGO_c` | `v42d_static` | `v42d_PGO` | **`v43_static`** | **`v43_PGO`** | `v43_st / v40_st` | `v4.2d` wall (`llc`) | `v4.3` wall (`llc`) |
|---|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|
| `athena_hlld` | 1.0 | 1.0250x | 1.0129x | 1.0454x | 1.0059x | **1.0250x** | **1.0129x** | 1.0000x (NOISE) | 0.76s (0.53s) | 0.73s (0.53s) |
| `bit_bs32` | 8.0 | 1.0170x | 1.0198x | 1.0162x | 1.0218x | **1.0162x** | **1.0218x** | 0.9992x (NOISE) | 1.24s (1.03s) | 1.44s (1.32s) |
| `bit_bs64` | 8.0 | 1.0504x | 1.0759x | 1.0464x | 1.0724x | **1.0464x** | **1.0724x** | 0.9975x (NOISE) | 1.58s (1.45s) | 2.31s (2.06s) |
| `bit_bs128` | 8.0 | 1.0685x | 1.0857x | 1.0681x | 1.0891x | **1.0681x** | **1.0891x** | 0.9996x (NOISE) | 2.66s (2.41s) | 3.95s (3.55s) |
| `bit_bs256` | 8.0 | 1.1114x | 1.1237x | 1.1142x | 1.1322x | **1.1142x** | **1.1322x** | 1.0015x (NOISE) | 4.22s (3.79s) | 6.32s (5.66s) |
| `cholla_exact` | 2.0 | 1.1760x | 1.1760x | 1.1723x | 1.1723x | **1.1765x** | **1.1766x** | 1.0005x (NOISE) | 9.21s (0.90s) | 12.02s (1.06s) |
| `cholla_hlld` | 1.0 | 1.0703x | 1.0703x | 1.0262x | 1.0262x | **1.0690x** | **1.0703x** | 0.9986x (NOISE) | 2.96s (0.15s) | 15.75s (0.62s) |
| `dct_bs4` | 8.0 | 1.0002x | 1.0002x | 1.0002x | 1.0002x | **1.0002x** | **1.0002x** | 1.0000x (NOISE) | 0.07s (0.06s) | 0.16s (0.13s) |
| `dct_bs8` | 8.0 | 0.9996x | 0.9996x | 0.9996x | 0.9996x | **0.9996x** | **0.9996x** | 1.0000x (NOISE) | 0.07s (0.06s) | 0.13s (0.10s) |
| `dct_bs16` | 8.0 | 1.0354x | 1.0354x | 1.0354x | 1.0354x | **1.0354x** | **1.0354x** | 1.0000x (NOISE) | 0.07s (0.06s) | 0.10s (0.07s) |
| `lud_bs8` | 8.0/8.0 | 1.0118x | 1.0118x | 1.0138x | 1.0138x | **1.0073x** | **1.0073x** | 0.9939x (NOISE) | 59.48s (0.84s) | 59.68s (0.73s) |
| `lud_bs16` | 7.0/4.0 | 0.9966x | 0.9966x | 0.9976x | 0.9976x | **0.9993x** | **0.9993x** | 1.0032x (NOISE) | 19.85s (2.13s) | 23.80s (1.85s) |
| `lud_bs32` | 7.0/2.0 | 1.0015x | 1.0015x | 0.9963x | 0.9963x | **0.9963x** | **0.9963x** | 0.9986x (NOISE) | 55.56s (2.82s) | 56.32s (3.62s) |
| `lud_bs64` | 4.0/1.0 | 1.0017x | 1.0000x | 1.0044x | 1.0000x | **1.0044x** | **1.0000x** | 1.0007x (NOISE) | 11.42s (8.73s) | 47.76s (8.93s) |
| `ms_bs32` | 4.0/4.0 | 1.2126x | 1.2126x | 1.2126x | 1.2126x | **1.2126x** | **1.2126x** | 1.0000x (NOISE) | 0.48s (0.27s) | 0.90s (0.85s) |
| `ms_bs64` | 4.0/4.0 | 1.2066x | 1.2066x | 1.2066x | 1.2066x | **1.2066x** | **1.2066x** | 1.0000x (NOISE) | 0.45s (0.24s) | 0.93s (0.89s) |
| `ms_bs128` | 4.0/4.0 | 1.2061x | 1.2061x | 1.2061x | 1.2061x | **1.2061x** | **1.2061x** | 1.0000x (NOISE) | 0.47s (0.24s) | 1.06s (1.02s) |
| `ms_bs256` | 4.0/4.0 | 1.1991x | 1.1991x | 1.1991x | 1.1991x | **1.1991x** | **1.1991x** | 1.0000x (NOISE) | 0.42s (0.23s) | 0.85s (0.80s) |
| `nqu_bs64` | 6.0 | 1.0157x | 1.0290x | 1.0309x | 1.0309x | **0.9395x** | **0.9792x** | 0.9253x (SLOWER) | 0.24s (0.21s) | 0.25s (0.22s) |
| `nqu_bs96` | 4.0 | 1.0125x | 1.0252x | 1.0265x | 1.0265x | **1.0265x** | **0.9836x** | 1.0139x (FASTER) | 0.24s (0.21s) | 0.36s (0.30s) |
| `nqu_bs128` | 3.0 | 1.0191x | 1.0283x | 1.0292x | 1.0292x | **1.0292x** | **0.9814x** | 1.0100x (FASTER) | 0.23s (0.21s) | 0.27s (0.24s) |
| `nqu_bs256` | 1.0 | 1.0135x | 1.0190x | 1.0206x | 1.0206x | **1.0135x** | **1.0206x** | 1.0000x (NOISE) | 0.25s (0.22s) | 0.15s (0.13s) |
| `opencv_hsv_lab` | 8.5 | 1.0422x | 1.0304x | 1.0655x | 1.0655x | **1.0220x** | **1.0220x** | 0.9691x (SLOWER) | 0.34s (0.31s) | 0.38s (0.34s) |
| `pcm_bs32` | 1.0 | 1.4355x | 1.4339x | 1.4163x | 1.4298x | **1.4388x** | **1.4419x** | 1.0024x (NOISE) | 22.37s (4.02s) | 16.12s (5.25s) |
| `pcm_bs64` | 1.0 | 1.3448x | 1.3439x | 1.3493x | 1.3588x | **1.3449x** | **1.3473x** | 1.0001x (NOISE) | 40.74s (22.53s) | 40.05s (28.47s) |
| `pcm_bs128` | 1.0 | 1.9993x | 2.0021x | 1.8843x | 1.9243x | **2.0209x** | **2.0197x** | 1.0109x (FASTER) | 247.31s (212.48s) | 216.62s (193.62s) |
| `pcm_bs256` | 1.0 | 1.7187x | 1.7188x | 1.8315x | 1.8314x | **1.7179x** | **1.7184x** | 0.9995x (NOISE) | 59.24s (52.13s) | 62.12s (56.53s) |
| `quantlib_ivol` | 5.0 | 1.2183x | 1.2163x | 1.2133x | 1.2121x | **1.2183x** | **1.2163x** | 1.0000x (NOISE) | 0.62s (0.46s) | 0.88s (0.78s) |
| `rsbench_faddeeva` | 4.0 | 1.0452x | 1.0452x | 1.0687x | 1.0687x | **1.0776x** | **1.0776x** | 1.0312x (FASTER) | 57.55s (0.15s) | 39.87s (0.16s) |
| `srad_bs16` | 8.0/8.0 | 1.1652x | 1.1787x | 0.9826x | 0.9868x | **0.9863x** | **1.0829x** | 0.8471x (SLOWER) | 0.63s (0.54s) | 0.68s (0.55s) |
| `srad_bs32` | 2.0/3.0 | 0.9710x | 0.9771x | 0.9974x | 1.0049x | **0.9982x** | **1.0014x** | 1.0265x (FASTER) | 0.55s (0.48s) | 0.97s (0.85s) |
| `su2_ausm_up` | 3.0 | 0.9911x | 0.9911x | 1.0000x | 1.0000x | **1.0000x** | **1.0000x** | 1.0090x (FASTER) | 0.08s (0.06s) | 0.08s (0.05s) |
| **32-Config Geomean / Sum** | — | **1.1204x** | **1.1234x** | **1.1175x** | **1.1200x** | **1.1145x** | **1.1183x** | **0.9944x** | **601.4s (319.9s)** | **613.0s (321.3s)** |

---

## 5. Frozen Tag Verification Matrix

| Verification Gate | `v4.0c-candidate` (`d979b7f09`) | `v4.2d-final` (`6eb8c1212`) | `v4.3-final` (`88cc20af3`) |
|---|---|---|---|
| Unit tests (`reproduce_v3.sh --unit`, 3 DDG modes) | **78 / 78 PASS** | **78 / 78 PASS** | **78 / 78 PASS** |
| 32-cfg `opt -verify` (static & PGO) | **32 / 32 PASS** | **64 / 64 PASS** | **64 / 64 PASS** |
| B3 ILP/DDG audit (`seg_mm = 0`, `rel_err <= 0.07%`) | **687 / 687 PASS** (`max 4e-4`) | **699 / 699 PASS** (`max 4e-4`) | **1291 / 1291 PASS** (`seg_mm=0`) |
| Determinism (5× sequential + 8-way concurrent SHA-256) | **5/5 seq, 5/5 par PASS** | **5/5 seq, 5/5 par PASS** | **5/5 seq, 5/5 par PASS** |
| `-darm-cost-mode=insts` bit-for-bit parity vs `v4.2d-final` | — | — | **5 / 5 exact SHA-256 MATCH** |
