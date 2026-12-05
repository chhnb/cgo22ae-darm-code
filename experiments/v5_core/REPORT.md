# `v5-core` Simplification Report (`exp/v5-core`)

**Base Commit:** `release/v4.3-clean` (`f870ecbf3`)  
**Branch:** `exp/v5-core`  
> **Naming Note:** All `v5_core` data in Round 1 and Round 2 below corresponds to commit `c3` (`3e3fbe7bf`). Starting from `c6`, the variant name `v5_core` was removed from `scripts/reproduce_paper.py` and replaced by `v5_main` (alongside `v5_insts`, `v5_lagflow`, `v5_greedy`, `v5_tier_l1`, `v5_tier_hbm`).

**Commits:**
- `c1` (`4ddc09adc`): Remove dead occupancy-protection & unused VGPR-estimate code (`-347` net LOC; 32/32 static byte-identical to `release/v4.3-clean`)
- `c2` (`cf2b85385`): Remove PGO (`DARMProfile.{h,cpp}` and all profile plumbing; keep static `p = 1.0` semantics; `-1,594` net LOC; 32/32 static byte-identical to `c1`)
- `c3` (`3e3fbe7bf`): Remove scratch-spill feasibility constraints & `ocml` stubs, unify commit path, extract `BaselineOccupancy.{h,cpp}` (`-darm-occ-llc` / `-darm-occ-opt` / `-darm-occ-mcpu`, `report_fatal_error` on failure), add `v5_core` variant to `scripts/reproduce_paper.py` (`-603` net LOC)

**Raw Data in This Directory:**
- `z390_eval_results.json`: Full 32-config ROCm 6.3.4 ISA metrics + interleaved `gfx906` GPU timing (`Base_c`, `v43_static`, `v5_core`)
- `v5_core_compile.json`: Per-config `v5_core` compile time, `opt -verify`, `llc` calls/time, $O_f$, and byte-identity vs `v43_static`
- `v43_static_compile.json`: Per-config `v43_static` `AUDIT_SPILL` summary (`calls`, `llc_s`, `infeasible`, `root_overrides`, `rejected`, $O_f$)

---

## 1. Code Size, Flags & Compile-Time Reduction

| Metric | `release/v4.3-clean` (`f870ecbf3`) | `exp/v5-core` (`3e3fbe7bf`) | Delta |
|---|---:|---:|---:|
| `CFMelder/*.{h,cpp}` LOC | 23,431 | 20,889 | **-2,542 (-10.8%)** |
| `CFMelder/` incl. `CMakeLists.txt` LOC | 23,506 | 20,963 | **-2,543 (-10.8%)** |
| `cl::opt` definitions in `CFMelder/` | 40 | 35 | **-5** |
| 32-config `llc` calls (total) | 645 | 42 | **-603 (-93.5%, 15.4× fewer)** |
| 32-config `llc` time (sum, local arm64) | 347.51 s | 11.10 s | **-336.41 s (31.3× faster)** |
| 32-config total compile time (sum of per-config wall) | ~640 s (`613.0 s` on `z390`) | 283.07 s (52.23 s wall @ 8 jobs) | **~2.2× faster** |

Removed `cl::opt` flags (5): `-darm-profile`, `-darm-default-div-prob`, `-darm-audit-profile`, `-darm-spill-check`, `-darm-spill-bitcode-dir`.  
Renamed `cl::opt` flags (3): `-darm-spill-llc` → `-darm-occ-llc`, `-darm-spill-opt` → `-darm-occ-opt`, `-darm-spill-mcpu` → `-darm-occ-mcpu`.

---

## 2. Verification Results (V1–V4)

### V1: Build & 78 Unit Tests
- **Build:** `ninja -C build -j8 opt` succeeded cleanly on `c1`, `c2`, and `c3`.
- **Unit Tests:** **78 / 78 PASS** (`26 test_b2b/*.ll × 3 modes`: `builtin-ILP`, `builtin-ILP+TreeDP`, `LagFlow`).
- **Updated Tests (1 of 26, none deleted):**
  - `test_b2b/22_multi_arch_occupancy_profiles.ll`: Updated `attributes #1` from `"target-cpu"="gfx1100"` to `"target-cpu"="gfx1010"` and updated the header comment. **Reason:** LLVM 12 `llc` predates RDNA3 (`gfx1100`), so `llc -mcpu=gfx1100` fails; in `v4.3`, `SpillChecker::initForFunction` silently failed and fell back to `O_f = 4.0`, whereas `v5-core` (`BaselineOccupancy::measureForFunction`) removes the `4.0` fallback and calls `report_fatal_error` on `llc` failure. `gfx1010` is a valid LLVM 12 AMDGPU target CPU.

### V2: IR Verification & Determinism
- **32-Config `opt -verify`:** **32 / 32 PASS** (`0` failures, `0` timeouts).
- **Determinism (`scripts/reproduce_paper.py --check-determinism`):** **PASS** — 5× sequential + 5× 8-way parallel runs across 8 benchmark IRs produced **100% byte-identical** outputs.

### V3: Group Z / Group R Split & Byte-Identity vs `v43_static`
From `release/v4.3-clean` (`v43_static`) `AUDIT_SPILL` logs across all 32 dev configs:
- **Group Z (`infeasible=0`, `root_overrides=0`, `rejected=0`):** **32 / 32 configs** (all 32 dev configs).
- **Group R (any `infeasible > 0`, `root_overrides > 0`, or `rejected > 0`):** **0 / 32 configs** (under `v43_static`, `SpillChecker` never rejected any candidate or root across all 32 configs).

**Byte-Identity Result (`v5_core` vs `v43_static`):**
- **30 / 32 configs are 100% byte-identical** to `v43_static` (every single config whose baseline $O_f$ was unaffected by removing `ocml` stubs).
- **2 / 32 configs differ (`cholla_exact`, `su2_ausm_up`)** — solely due to removing the `ocml` inline-asm stubs per specification (confirmed with user before `c3`): without stubs, unlinked `@__ocml_*` declarations trigger AMDGPU's 16 KB ABI call frame in the baseline `llc` probe, shifting measured $O_f$ on 5 OSS kernels (`cholla_exact`: `2.0→1.0`, `su2_ausm_up`: `3.0→1.0`, `opencv_hsv_lab`: `8.53→5.0`, `quantlib_ivol`: `5.0→2.0`, `rsbench_faddeeva`: `4.0→3.0`), which changes merge decisions on `cholla_exact` and `su2_ausm_up`.

**Production ROCm 6.3.4 Pipeline ISA Metrics (`opt -O3 + llc -mattr=-xnack`) for Differing & SLOWER Configs:**

| Config | Variant | VGPR | SGPR | Scratch (B) | Occupancy Tier (waves/SIMD) | Total ISA |
|---|---|---:|---:|---:|---:|---:|
| `cholla_exact` | `Base_c` | 127 | 96 | 0 | 2 | 4,299 |
| `cholla_exact` | `v43_static` | 125 | 96 | 0 | 2 | 3,334 |
| `cholla_exact` | `v5_core` | 125 | 96 | 0 | 2 | 3,207 |
| `su2_ausm_up` | `Base_c` | 82 | 20 | 0 | 3 | 490 |
| `su2_ausm_up` | `v43_static` | 82 | 20 | 0 | 3 | 490 |
| `su2_ausm_up` | `v5_core` | 82 | 22 | 0 | 3 | 489 |
| `nqu_bs64` | `Base_c` | 8 | 16 | 0 | 10 | 190 |
| `nqu_bs64` | `v43_static` / `v5_core` | 8 | 18 | 0 | 10 | 205 |
| `srad_bs16` | `Base_c` | 20 | 30 | 0 | 10 | 541 |
| `srad_bs16` | `v43_static` / `v5_core` | 21 | 36 | 0 | 10 | 560 |

### V4: Interleaved Real GPU Evaluation (`z390`, `gfx906`, ROCm 6.3.4)
Protocol identical to `FROZEN_STATE.md §4` (`Base_c`, `v43_static`, `v5_core` interleaved in the same round; paired verdict: `|median - 1| > 0.5%`, 95% Bootstrap CI excludes `1.0`, exact two-sided Wilcoxon `p < 0.05`; 100% numerical/correctness verification passed on all 32 configs).

#### Aggregate Summary

| Variant | 32-Config Geomean | 14-Kernel Geomean | vs `Base_c` (F / N / S) | vs `v43_static` (F / N / S) |
|---|---:|---:|---|---|
| `Base_c` | `1.0000x` | `1.0000x` | — | — |
| `v43_static` (same-round) | `1.1155x` | `1.0969x` | 22 F / 8 N / 2 S | — |
| **`v5_core`** | **`1.1146x`** | **`1.0950x`** | **22 F / 7 N / 3 S** | **0 F / 31 N / 1 S (`0.9992x`)** |

#### Per-Kernel Geomean Speedups vs `Base_c` (14 Kernels)

| Kernel | #cfg | `v43_static` | `v5_core` |
|---|---:|---:|---:|
| `athena_hlld` | 1 | 1.0245x | 1.0245x |
| `bit` | 4 | 1.0593x | 1.0593x |
| `cholla_exact` | 1 | 1.1767x | 1.1768x |
| `cholla_hlld` | 1 | 1.0714x | 1.0714x |
| `dct` | 3 | 1.0131x | 1.0131x |
| `lud` | 4 | 1.0026x | 1.0026x |
| `ms` | 4 | 1.2103x | 1.2103x |
| `nqu` | 4 | 1.0018x | 1.0018x |
| `opencv_hsv_lab` | 1 | 1.0363x | 1.0363x |
| `pcm` | 4 | 1.6098x | 1.6098x |
| `quantlib_ivol` | 1 | 1.2180x | 1.2180x |
| `rsbench_faddeeva` | 1 | 1.0779x | 1.0779x |
| `srad` | 2 | 0.9895x | 0.9895x |
| `su2_ausm_up` | 1 | 1.0000x | 0.9756x |
| **14-Kernel Geomean** | **32** | **1.0969x** | **1.0950x** |

#### Attribution of All SLOWER Configs (Using V3 Scratch & Occupancy Data)
1. **`su2_ausm_up` (`0.9756x` vs `Base_c`, `0.9756x` vs `v43_static`):** Zero scratch spill (`0B`) and identical occupancy tier (`VGPR=82`, `3 waves/SIMD`) across `Base_c`, `v43_static`, and `v5_core`. Removing `ocml` stubs in `BaselineOccupancy` caused the unlinked baseline `llc` probe to emit a fake 16 KB ABI call frame (`VGPR=154` → `O_f=1.0` instead of `VGPR=80` → `O_f=3.0`), inflating $\kappa_2(O_f)$ (`15.4 → 57.2` cycles) and committing a merge that `v43_static` rejected (matching `KNOWN_ISSUES.md` §1 #11).
2. **`nqu_bs64` (`0.9398x` vs `Base_c`, `1.0000x` vs `v43_static`):** Byte-identical to `v43_static`. Zero scratch spill (`0B`) and identical occupancy tier (`VGPR=8`, `10 waves/SIMD`) vs `Base_c`. Pre-existing `v4.3` limitation (`KNOWN_ISSUES.md` §3 #1: unknown static WG size defaults to `wg=256`, `O_f=6.0`).
3. **`srad_bs16` (`0.9839x` vs `Base_c`, `1.0000x` vs `v43_static`):** Byte-identical to `v43_static`. Zero scratch spill (`0B`) and identical occupancy tier (`VGPR=20→21`, `10 waves/SIMD`) vs `Base_c`. Pre-existing `v4.3` backend addressing/scheduling limitation (`KNOWN_ISSUES.md` §3 #5).

---

## 3. Complete Per-Config Breakdown (All 32 Configs)

| Config | $O_f$ (`v43` → `v5`) | IR Identical | `v43_static` vs `Base_c` | `v5_core` vs `Base_c` | `v5_core / v43_static` | `llc` calls | `llc` time |
|---|---|---|---:|---:|---:|---:|---:|
| `athena_hlld` | 1.00 → 1.00 | YES | 1.0245x (FASTER) | 1.0245x (FASTER) | 1.0000x (NOISE) | 5 → 1 | 0.59s → 0.18s |
| `bit_bs128` | 8.00 → 8.00 | YES | 1.0676x (FASTER) | 1.0676x (FASTER) | 1.0000x (NOISE) | 30 → 1 | 3.78s → 0.18s |
| `bit_bs256` | 8.00 → 8.00 | YES | 1.1128x (FASTER) | 1.1128x (FASTER) | 1.0000x (NOISE) | 38 → 1 | 6.01s → 0.20s |
| `bit_bs32` | 8.00 → 8.00 | YES | 1.0161x (FASTER) | 1.0161x (FASTER) | 1.0000x (NOISE) | 17 → 1 | 1.67s → 0.15s |
| `bit_bs64` | 8.00 → 8.00 | YES | 1.0431x (FASTER) | 1.0431x (FASTER) | 1.0000x (NOISE) | 23 → 1 | 2.49s → 0.16s |
| `cholla_exact` | 2.00 → 1.00 | NO | 1.1767x (FASTER) | 1.1768x (FASTER) | 0.9999x (NOISE) | 10 → 1 | 1.23s → 0.20s |
| `cholla_hlld` | 1.00 → 1.00 | YES | 1.0714x (FASTER) | 1.0714x (FASTER) | 1.0000x (NOISE) | 5 → 1 | 0.74s → 0.19s |
| `dct_bs16` | 8.00 → 8.00 | YES | 1.0391x (NOISE) | 1.0391x (NOISE) | 1.0000x (NOISE) | 2 → 1 | 0.21s → 0.14s |
| `dct_bs4` | 8.00 → 8.00 | YES | 1.0002x (NOISE) | 1.0002x (NOISE) | 1.0000x (NOISE) | 2 → 1 | 0.11s → 0.05s |
| `dct_bs8` | 8.00 → 8.00 | YES | 1.0005x (NOISE) | 1.0005x (NOISE) | 1.0000x (NOISE) | 2 → 1 | 0.09s → 0.04s |
| `lud_bs16` | 7.00/4.00/8.00 → 7.00/4.00/8.00 | YES | 0.9954x (NOISE) | 0.9954x (NOISE) | 1.0000x (NOISE) | 7 → 3 | 1.98s → 0.65s |
| `lud_bs32` | 7.00/2.00/8.00 → 7.00/2.00/8.00 | YES | 1.0081x (FASTER) | 1.0081x (FASTER) | 1.0000x (NOISE) | 6 → 3 | 3.64s → 1.14s |
| `lud_bs64` | 4.00/1.00/2.00 → 4.00/1.00/2.00 | YES | 1.0004x (NOISE) | 1.0004x (NOISE) | 1.0000x (NOISE) | 6 → 3 | 10.46s → 2.64s |
| `lud_bs8` | 8.00/8.00/8.00 → 8.00/8.00/8.00 | YES | 1.0066x (NOISE) | 1.0066x (NOISE) | 1.0000x (NOISE) | 7 → 3 | 0.61s → 0.24s |
| `ms_bs128` | 4.00 → 4.00 | YES | 1.2139x (FASTER) | 1.2139x (FASTER) | 1.0000x (NOISE) | 4 → 1 | 0.37s → 0.09s |
| `ms_bs256` | 4.00 → 4.00 | YES | 1.2010x (FASTER) | 1.2010x (FASTER) | 1.0000x (NOISE) | 4 → 1 | 0.36s → 0.08s |
| `ms_bs32` | 4.00 → 4.00 | YES | 1.2143x (FASTER) | 1.2143x (FASTER) | 1.0000x (NOISE) | 4 → 1 | 0.47s → 0.08s |
| `ms_bs64` | 4.00 → 4.00 | YES | 1.2122x (FASTER) | 1.2122x (FASTER) | 1.0000x (NOISE) | 4 → 1 | 0.40s → 0.10s |
| `nqu_bs128` | 3.00 → 3.00 | YES | 1.0301x (FASTER) | 1.0301x (FASTER) | 1.0000x (NOISE) | 4 → 1 | 0.29s → 0.06s |
| `nqu_bs256` | 1.00 → 1.00 | YES | 1.0134x (FASTER) | 1.0134x (FASTER) | 1.0000x (NOISE) | 2 → 1 | 0.14s → 0.07s |
| `nqu_bs64` | 6.00 → 6.00 | YES | 0.9398x (SLOWER) | 0.9398x (SLOWER) | 1.0000x (NOISE) | 3 → 1 | 0.19s → 0.06s |
| `nqu_bs96` | 4.00 → 4.00 | YES | 1.0266x (FASTER) | 1.0266x (FASTER) | 1.0000x (NOISE) | 4 → 1 | 0.37s → 0.05s |
| `opencv_hsv_lab` | 8.53 → 5.00 | YES | 1.0363x (FASTER) | 1.0363x (FASTER) | 1.0000x (NOISE) | 5 → 1 | 0.35s → 0.06s |
| `pcm_bs128` | 1.00 → 1.00 | YES | 2.0208x (FASTER) | 2.0208x (FASTER) | 1.0000x (NOISE) | 253 → 1 | 205.72s → 1.14s |
| `pcm_bs256` | 1.00 → 1.00 | YES | 1.7176x (FASTER) | 1.7176x (FASTER) | 1.0000x (NOISE) | 125 → 1 | 63.27s → 0.49s |
| `pcm_bs32` | 1.00 → 1.00 | YES | 1.4387x (FASTER) | 1.4387x (FASTER) | 1.0000x (NOISE) | 21 → 1 | 6.05s → 0.23s |
| `pcm_bs64` | 1.00 → 1.00 | YES | 1.3449x (FASTER) | 1.3449x (FASTER) | 1.0000x (NOISE) | 21 → 1 | 33.22s → 1.70s |
| `quantlib_ivol` | 5.00 → 2.00 | YES | 1.2180x (FASTER) | 1.2180x (FASTER) | 1.0000x (NOISE) | 10 → 1 | 0.72s → 0.07s |
| `rsbench_faddeeva` | 4.00 → 3.00 | YES | 1.0779x (FASTER) | 1.0779x (FASTER) | 1.0000x (NOISE) | 2 → 1 | 0.14s → 0.10s |
| `srad_bs16` | 8.00/8.00 → 8.00/8.00 | YES | 0.9839x (SLOWER) | 0.9839x (SLOWER) | 1.0000x (NOISE) | 8 → 2 | 0.68s → 0.14s |
| `srad_bs32` | 2.00/3.00 → 2.00/3.00 | YES | 0.9952x (NOISE) | 0.9952x (NOISE) | 1.0000x (NOISE) | 10 → 2 | 0.82s → 0.17s |
| `su2_ausm_up` | 3.00 → 1.00 | NO | 1.0000x (NOISE) | 0.9756x (SLOWER) | 0.9756x (SLOWER) | 1 → 1 | 0.34s → 0.23s |


---

## Round 2 (`c4` + `c5`): Production ROCm 6.3.4 $O_f$ Probe & Cleanup

### 1. Commits

| Commit | SHA | Description |
|---|---|---|
| `c4` | `0da34b7c3` | Switch `BaselineOccupancy` to shared ROCm 6.3.4 production pipeline (`scripts/rocm_compile_asm.sh`, reused by `test_b2b/eval_kernel.py`): `llvm-link` (`ocml.bc`/`ockl.bc`/ISA controls with `-only-needed`) → `opt -O3` → `llc -O3 -mattr=-xnack`; parse only target `.amdhsa_kernel <Fn>` block; require exact `amdgpu-flat-work-group-size` (`min==max`) or `-darm-wg-size` (passing real `blockDim` for all 32 configs in `scripts/reproduce_paper.py`); fatal-error on non-`gfx906` under `-darm-cost-mode=cycles`; update `test_b2b/22_multi_arch_occupancy_profiles.ll`. |
| `c5` | `5305407cb` | Rename `-darm-audit-spill` → `-darm-audit-occ`, `NestedBestBeforeSpill` → `NestedBestGain`, and remove benchmark names and version-archaeology comments from `llvm/lib/Transforms/CFMelder/`. |

At `c5`, `llvm/lib/Transforms/CFMelder/` stands at **27 files, 20,893 LOC, 39 `cl::opt`**.

---

### 2. Verification Summary (`c4` & `c5`)

- **Unit tests (`python3 scripts/reproduce_paper.py --unit`):** **78/78 PASS** (26 tests × 3 modes) + non-`gfx906` `cycles` fatal-error guard check PASS.
  - **Test 22 (`test_b2b/22_multi_arch_occupancy_profiles.ll`) rationale:** This test contains non-`gfx906` AMDGPU targets (`gfx908`, `gfx1030`, `gfx1100`) and NVPTX (`sm_80`) to verify multi-architecture compilation. Because the empirical cycle cost model is calibrated exclusively for `gfx906` (and `c4` now calls `report_fatal_error` on non-`gfx906` targets under `-darm-cost-mode=cycles`), `reproduce_paper.py --unit` runs Test 22 under `-darm-cost-mode=insts` across all 3 solver modes **and** explicitly asserts that `-darm-cost-mode=cycles` aborts with `"only calibrated for gfx906"`.
- **32-config `opt -verify`:** **32/32 PASS** for both `c4` (`42` pipeline invocations, `17.29s` total probe time across 42 kernels) and `c5`.
- **`c5` vs `c4` byte-identity:** **32/32 configs 100% SHA-256 byte-identical** (`experiments/v5_core/v5_c4_compile.json`).
- **Determinism (`python3 scripts/reproduce_paper.py --check-determinism`):** **PASS** — 5× sequential + 5× 8-way parallel on 8 IRs, **100% byte-identical**.
- **Production `.s` exact-match threshold (`c4`):** Across all **32 configs (42 kernels)**, probed `(VGPR, SGPR, scratch)` from `BaselineOccupancy` matches the production ROCm 6.3.4 `Base_c` `.s` with **0 mismatches (42/42 exact match)**.

---

### 3. Per-Config Baseline $O_f$ Progression (`v43_static → v5_core (c3) → v5_c4`)

All 42 kernels across the 32 configs (format `VGPR/SGPR/wg → O_f`; `c4` also shows `scratch` which matches `Base_c` `.s` 42/42):

| Config | Kernel | `v43_static` (V/S/wg → $O_f$) | `v5_core` c3 (V/S/wg → $O_f$) | `v5_c4` (V/S/scr/wg → $O_f$) | $O_f$ Change |
|---|---|---:|---:|---:|---|
| `athena_hlld` | `athena_hlld_kernel` | 144/18/256 → **1.00** | 236/48/256 → **1.00** | 153/20/0/256 → **1.00** | — |
| `bit_bs32` | `_ZL11bitonicSortPi` | 11/18/256 → **8.00** | 11/18/256 → **8.00** | 10/16/0/32 → **2.00** | wg 256→32 |
| `bit_bs64` | `_ZL11bitonicSortPi` | 12/20/256 → **8.00** | 12/20/256 → **8.00** | 11/18/0/64 → **2.00** | wg 256→64 |
| `bit_bs128` | `_ZL11bitonicSortPi` | 13/22/256 → **8.00** | 13/22/256 → **8.00** | 12/20/0/128 → **4.00** | wg 256→128 |
| `bit_bs256` | `_ZL11bitonicSortPi` | 14/24/256 → **8.00** | 14/24/256 → **8.00** | 13/22/0/256 → **8.00** | — |
| `cholla_exact` | `cholla_exact_kernel` | 104/24/256 → **2.00** | 188/58/256 → **1.00** | 127/96/0/256 → **2.00** | c3→c4 restored |
| `cholla_hlld` | `cholla_hlld_kernel` | 132/20/256 → **1.00** | 256/52/256 → **1.00** | 132/28/0/256 → **1.00** | — |
| `dct_bs4` | `_Z27CUDAkernelQuantizatio...` | 10/10/256 → **8.00** | 10/10/256 → **8.00** | 8/8/0/16 → **2.00** | wg 256→16 |
| `dct_bs8` | `_Z27CUDAkernelQuantizatio...` | 10/10/256 → **8.00** | 10/10/256 → **8.00** | 8/8/0/64 → **2.00** | wg 256→64 |
| `dct_bs16` | `_Z27CUDAkernelQuantizatio...` | 10/10/256 → **8.00** | 10/10/256 → **8.00** | 8/8/0/256 → **8.00** | — |
| `lud_bs8` | `lud_diagonal` | 19/12/256 → **8.00** | 19/12/256 → **8.00** | 22/10/0/16 → **2.00** | wg 256→16 |
| `lud_bs8` | `lud_internal` | 18/10/256 → **8.00** | 18/10/256 → **8.00** | 18/8/0/16 → **2.00** | wg 256→16 |
| `lud_bs8` | `lud_perimeter` | 27/16/256 → **8.00** | 27/16/256 → **8.00** | 22/14/0/16 → **2.00** | wg 256→16 |
| `lud_bs16` | `lud_diagonal` | 36/12/256 → **7.00** | 36/12/256 → **7.00** | 20/10/0/32 → **2.00** | wg 256→32 |
| `lud_bs16` | `lud_internal` | 22/10/256 → **8.00** | 22/10/256 → **8.00** | 20/8/0/32 → **2.00** | wg 256→32 |
| `lud_bs16` | `lud_perimeter` | 60/20/256 → **4.00** | 60/20/256 → **4.00** | 33/18/0/32 → **2.00** | wg 256→32 |
| `lud_bs32` | `lud_diagonal` | 36/21/256 → **7.00** | 36/21/256 → **7.00** | 12/17/0/64 → **2.00** | wg 256→64 |
| `lud_bs32` | `lud_internal` | 24/10/256 → **8.00** | 24/10/256 → **8.00** | 25/8/0/64 → **2.00** | wg 256→64 |
| `lud_bs32` | `lud_perimeter` | 124/28/256 → **2.00** | 124/28/256 → **2.00** | 64/26/0/64 → **1.25** | wg 256→64, LDS |
| `lud_bs64` | `lud_diagonal` | 15/21/256 → **4.00** | 15/21/256 → **4.00** | 16/17/0/128 → **2.00** | wg 256→128 |
| `lud_bs64` | `lud_internal` | 31/10/256 → **2.00** | 31/10/256 → **2.00** | 101/8/0/128 → **1.00** | ROCm VGPR+wg |
| `lud_bs64` | `lud_perimeter` | 174/45/256 → **1.00** | 174/45/256 → **1.00** | 107/43/0/128 → **1.00** | — |
| `ms_bs32` | `gpu_mergesort` | 58/58/256 → **4.00** | 58/58/256 → **4.00** | 60/64/64/32 → **4.00** | — |
| `ms_bs64` | `gpu_mergesort` | 58/58/256 → **4.00** | 58/58/256 → **4.00** | 60/64/64/64 → **4.00** | — |
| `ms_bs128` | `gpu_mergesort` | 58/58/256 → **4.00** | 58/58/256 → **4.00** | 60/64/64/128 → **4.00** | — |
| `ms_bs256` | `gpu_mergesort` | 58/58/256 → **4.00** | 58/58/256 → **4.00** | 60/64/64/256 → **4.00** | — |
| `nqu_bs64` | `solve_nqueen_cuda_kernel` | 19/30/256 → **6.00** | 19/30/256 → **6.00** | 8/16/0/64 → **1.50** | wg 256→64 (LDS) |
| `nqu_bs96` | `solve_nqueen_cuda_kernel` | 19/30/256 → **4.00** | 19/30/256 → **4.00** | 8/16/0/96 → **2.00** | wg 256→96 (LDS) |
| `nqu_bs128` | `solve_nqueen_cuda_kernel` | 19/30/256 → **3.00** | 19/30/256 → **3.00** | 8/16/0/128 → **1.50** | wg 256→128 (LDS) |
| `nqu_bs256` | `solve_nqueen_cuda_kernel` | 19/30/256 → **1.00** | 19/30/256 → **1.00** | 8/16/0/256 → **1.00** | — |
| `opencv_hsv_lab` | `opencv_hsv_lab_kernel` | 11/16/256 → **8.53** | 48/50/256 → **5.00** | 16/16/0/256 → **8.53** | c3→c4 restored |
| `pcm_bs32` | `_Z3pcmPi` | 23/28/256 → **1.00** | 23/28/256 → **1.00** | 24/20/0/32 → **1.00** | — |
| `pcm_bs64` | `_Z3pcmPi` | 63/25/256 → **1.00** | 63/25/256 → **1.00** | 133/22/0/64 → **1.00** | — |
| `pcm_bs128` | `_Z3pcmPi` | 64/22/256 → **1.00** | 64/22/256 → **1.00** | 71/20/0/128 → **1.00** | — |
| `pcm_bs256` | `_Z3pcmPi` | 69/20/256 → **1.00** | 69/20/256 → **1.00** | 68/20/0/256 → **1.00** | — |
| `quantlib_ivol` | `quantlib_ivol_kernel` | 44/12/256 → **5.00** | 94/56/256 → **2.00** | 60/48/0/256 → **4.00** | true ROCm tier |
| `rsbench_faddeeva` | `rsbench_faddeeva_kernel` | 54/14/256 → **4.00** | 76/48/256 → **3.00** | 52/27/0/256 → **4.00** | c3→c4 restored |
| `srad_bs16` | `srad_cuda_1` | 19/32/256 → **8.00** | 19/32/256 → **8.00** | 20/30/0/256 → **8.00** | — |
| `srad_bs16` | `srad_cuda_2` | 16/24/256 → **8.00** | 16/24/256 → **8.00** | 15/24/0/256 → **8.00** | — |
| `srad_bs32` | `srad_cuda_1` | 20/32/256 → **2.00** | 20/32/256 → **2.00** | 20/30/0/1024 → **8.00** | wg 256→1024 |
| `srad_bs32` | `srad_cuda_2` | 16/24/256 → **3.00** | 16/24/256 → **3.00** | 15/24/0/1024 → **8.53** | wg 256→1024 |
| `su2_ausm_up` | `su2_ausm_up_kernel` | 80/18/256 → **3.00** | 154/56/256 → **1.00** | 82/20/0/256 → **3.00** | c3→c4 restored |

---

### 4. Real GPU Evaluation (`z390`, `gfx906`, ROCm 6.3.4, 4-Way Same-Round Interleaved)

Raw JSON: `experiments/v5_core/z390_eval_c4_results.json`. All 4 variants (`Base_c`, `v43_static`, `v5_core` c3, `v5_c4`) were compiled and measured in the same interleaved rounds across all 32 configs (protocol per `FROZEN_STATE.md §4`).

#### Overall Geomean & F/N/S vs `Base_c`

| Variant | 32-Config Geomean | 14-Kernel Geomean | F / N / S (vs `Base_c`) | Notes |
|---|---:|---:|---:|---|
| `v43_static` | **1.1156x** | **1.0969x** | 21 / 10 / **1** | `nqu_bs64` SLOWER (`0.9400x`) |
| `v5_core` (c3) | **1.1147x** | **1.0949x** | 21 / 9 / **2** | `nqu_bs64` (`0.9400x`), `su2_ausm_up` (`0.9757x`) |
| **`v5_c4` (c4/c5)** | **1.1182x** | **1.0981x** | **22 / 10 / 0** | **0 SLOWER across all 32 configs** |

Direct head-to-head:
- **`v5_c4` vs `v43_static`**: 32-cfg geomean **1.0023x**, 14-kernel geomean **1.0011x**, F/N/S = **1 / 30 / 1** (`asm_hash` differs on 3/32 configs: `nqu_bs64` `1.0919x [FASTER]`, `lud_bs8` `0.9975x [NOISE]`, `srad_bs32` `0.9877x [SLOWER]`).
- **`v5_c4` vs `v5_core` (c3)**: 32-cfg geomean **1.0031x**, 14-kernel geomean **1.0028x**, F/N/S = **2 / 29 / 1** (`asm_hash` differs on 5/32 configs: `nqu_bs64` `1.0919x [FASTER]`, `su2_ausm_up` `1.0250x [FASTER]`, `cholla_exact` `1.0000x [NOISE]`, `lud_bs8` `0.9975x [NOISE]`, `srad_bs32` `0.9877x [SLOWER]`).

#### Spotlight Configs & Assembly-Diff Configs

| Config | `v43_static` vs `Base_c` | `v5_core` (c3) vs `Base_c` | `v5_c4` vs `Base_c` | `v5_c4` vs `v43_static` | `v5_c4` vs `v5_core` | ISA `Base / v43 / c3 / c4` (V/S/scr) |
|---|---:|---:|---:|---:|---:|---|
| `su2_ausm_up` | 1.0000x (N) | 0.9757x (S) | **1.0000x (N)** | 1.0000x (N) | **1.0250x (F)** | 82/20/0 \| 82/20/0 \| 82/22/0 \| 82/20/0 |
| `nqu_bs64` | 0.9400x (S) | 0.9400x (S) | **1.0275x (F)** | **1.0919x (F)** | **1.0919x (F)** | 8/16/0 \| 8/18/0 \| 8/18/0 \| 8/18/0 |
| `cholla_exact` | 1.1767x (F) | 1.1766x (F) | **1.1767x (F)** | 1.0000x (N) | 1.0000x (N) | 127/96/0 \| 125/96/0 \| 125/96/0 \| 125/96/0 |
| `quantlib_ivol` | 1.2179x (F) | 1.2179x (F) | **1.2179x (F)** | 1.0000x (N) | 1.0000x (N) | 60/48/0 \| 54/48/0 \| 54/48/0 \| 54/48/0 |
| `opencv_hsv_lab` | 1.0335x (N) | 1.0335x (N) | **1.0335x (N)** | 1.0000x (N) | 1.0000x (N) | 16/20/0 \| 17/20/0 \| 17/20/0 \| 17/20/0 |
| `rsbench_faddeeva` | 1.0796x (F) | 1.0796x (F) | **1.0796x (F)** | 1.0000x (N) | 1.0000x (N) | 52/27/0 \| 124/26/0 \| 124/26/0 \| 124/26/0 |
| `lud_bs8` | 1.0096x (F) | 1.0096x (F) | 1.0092x (F) | 0.9975x (N) | 0.9975x (N) | 27/14/0 \| 64/12/0 \| 64/12/0 \| 36/12/0 |
| `srad_bs32` | 1.0015x (N) | 1.0015x (N) | 0.9886x (N) | 0.9877x (S) | 0.9877x (S) | 20/30/0 \| 23/28/0 \| 23/28/0 \| 21/36/0 |
| `pcm_bs128` | 2.0404x (F) | 2.0404x (F) | **2.0404x (F)** | 1.0000x (N) | 1.0000x (N) | 69/20/0 \| 175/17/0 \| 175/17/0 \| 175/17/0 |

#### Key Findings
1. **`su2_ausm_up` fully recovered (`0.9757x → 1.0000x`, `+2.50%` vs `v5_core`):** Linking ROCm 6.3.4 device-libs (`ocml.bc`/`ockl.bc`) in `BaselineOccupancy` restored true baseline occupancy (`O_f: 1.00 → 3.00`, `82V/20S/0B`), producing assembly byte-identical to `v43_static`.
2. **`nqu_bs64` regression eliminated (`0.9400x → 1.0275x`, `+9.19%` vs both `v43_static` and `v5_core`):** Passing the real launch workgroup size (`-darm-wg-size=64`) corrected the LDS-limited baseline occupancy from bogus `6.00` (at default `wg=256`) to true `1.50`, unlocking the hot empty-branch flatten and turning the sole `v43_static` regression into a `[FASTER]` win.
3. **`srad_bs32` (`0.9886x [NOISE]` vs `Base_c`, `0.9877x [SLOWER]` vs `v43_static`):** Passing real `wg=1024` raised `O_f` from `2.00/3.00` to `8.00/8.53` (true ROCm occupancy), shifting one merge decision (`23V/28S → 21V/36S`, `0B` spill); runtime remains statistically `[NOISE]` vs `Base_c`.
4. **Zero regressions vs `Base_c`:** `v5_c4` achieves **22 FASTER / 10 NOISE / 0 SLOWER** across all 32 configs, with higher 32-config (**1.1182x** vs `1.1156x`) and 14-kernel (**1.0981x** vs `1.0969x`) geomeans than `v43_static`, while removing PGO and all spill-feasibility constraints.


---

## Round 3 (`c6`–`c9`): Reproducibility, Defaults, Pure-Diamond Flattening & Loop Termination

### 1. Commits & Codebase Size

| Commit | SHA | Summary | Unit / Verify / Determinism |
|---|---|---|---|
| `c6` | `936434002` | `v43` built from tag `v4.3-final` in isolated git worktree; add `v5_main`/`v5_insts`/`v5_lagflow`/`v5_greedy`/`v5_tier_l1`/`v5_tier_hbm` (removing `v5_core`); per-kernel `-darm-wg-size=k1=N1,k2=N2`; strict `scripts/rocm_compile_asm.sh` (no SSH fallback, strict `__ocml_*`/`__ockl_*` `.bc` check, `llc --version` check + `llc_ver` in `-darm-audit-occ`). | 78/78 PASS, 32/32 verify, Determinism PASS |
| `c7` | `8f1396abb` | Set defaults to paper main method: `-cfmelder-b2b-mode=ddg`, `-darm-region-tree-dp=true` (`=sw` must be explicit); simplify `MAIN_FLAGS = ["-cfmelder"]`. | 78/78 PASS (+ explicit `=sw` check), 32/32 verify, **32/32 byte-identical to `c6`**, Determinism PASS |
| `c8` | `48417c16f` | Compete explicit all-speculative (empty-matching) candidate inside `DDGB2BMelder::planBlockPair` under `CM.evaluate()`; remove `flattenDivergentPureDiamonds` post-pass and dead `PureFlat*` fields (`-398` net LOC). | 78/78 PASS, 32/32 verify, 31/32 byte-identical to `c7` (only `quantlib_ivol` changed), Determinism PASS |
| `c9` | `2dc2a5fa4` | Replace silent cascade-cap `break` with `report_fatal_error` + termination proof comment; remove no-op `TreeDPRetry`. | 78/78 PASS, 32/32 verify, **32/32 byte-identical to `c8`**, Determinism PASS |

At `c9`, `llvm/lib/Transforms/CFMelder/` stands at **27 files, 20,536 LOC, 39 `cl::opt`** (down from 23,519 LOC / 49 `cl::opt` at `release/v4.3-clean`, **-2,983 LOC**).

---

### 2. `c6` Details: Clean-Clone Reproduction, Per-Kernel `blockDim`, Strict ROCm Pipeline, and `c6` vs `c5` Diff

#### Clean-Clone `reproduce_paper.sh --all`
Verified on a fresh `git clone --branch exp/v5-core` (`/tmp/c6_clean_clone`):
- `v43` built cleanly from tag `v4.3-final` in an isolated git worktree (`[build] Built v43 (v4.3-final) -> .../opt_v43`).
- `78/78 PASS` unit tests (+ non-`gfx906` `cycles` fatal-error guard).
- All `v5` variants completed **32/32 OK + `opt -verify` PASS (0 fail/timeout)**:
  - `v5_main`: `32/32` (`wall=433.43s`, `llc=41.33s`)
  - `v5_insts`: `32/32` (`wall=404.33s`, `llc=85.12s`)
  - `v5_lagflow`: `32/32` (`wall=175.99s`, `llc=21.91s`)
  - `v5_greedy`: `32/32` (`wall=394.74s`, `llc=21.36s`)
  - *(Note: historical `v2`/`v42d`/`v43` binaries experienced 1–2 timeouts on `pcm_bs128`/`lud_bs32` under the 180s per-task limit during 8-way parallel contention; all other configs passed.)*
- Determinism check: `PASS (5x sequential + 5x 8-way parallel on 8 IRs, 100% byte-identical)`.

#### Strict `scripts/rocm_compile_asm.sh` Checks
- Verified error exit when ROCm is absent (prints `Set ROCM_PATH or ROCM_LLVM_BIN`).
- Verified error exit when `DARM_ROCM_EXPECTED_LLVM_VERSION` mismatches `llc --version`.
- Verified error exit when input IR references `@__ocml_*` and `ocml.bc` is missing.
- All 42 kernels emit `llc_ver="AMD LLVM version 18.0.0git"` in `-darm-audit-occ`.

#### Per-Kernel Real `blockDim` Mapping (All 32 Configs / 42 Kernels)

| Benchmark / Configs | Kernel Name (`F.getName()`) | `blockDim` | Source Launch Location |
|---|---|---:|---|
| 7 OSS (`athena_hlld`, `cholla_exact`, `cholla_hlld`, `opencv_hsv_lab`, `quantlib_ivol`, `rsbench_faddeeva`, `su2_ausm_up`) | `<name>_kernel` | `256` | `benchmarks_oss/runner_oss.cpp:84,226-241` (`block = 256`) |
| `bit_bs{32,64,128,256}` | `_ZL11bitonicSortPi` | `32, 64, 128, 256` | `benchmarks/BIT/bitonic_sort.cpp:69` (`<<<GRID_SIZE, BLOCK_SIZE, ...>>>`) |
| `dct_bs{4,8,16}` | `_Z27CUDAkernelQuantizationShortPsi` | `16, 64, 256` | `benchmarks/DCT/dctq.cpp:127,130` (`dim3 block(BLOCK_SIZE, BLOCK_SIZE)`) |
| `lud_bs{8,16,32,64}` | `_Z12lud_diagonalPfii` | `8, 16, 32, 64` | `benchmarks/LUD/lud_kernel.hip.cpp:214,219` / `cuda/cusrc/lud_kernel.cu:200` (`dim3(BLOCK_SIZE)`) |
| `lud_bs{8,16,32,64}` | `_Z13lud_perimeterPfii` | `16, 32, 64, 128` | `benchmarks/LUD/lud_kernel.hip.cpp:215` (`dim3(BLOCK_SIZE*2)`) |
| `lud_bs{8,16,32,64}` | `_Z12lud_internalPfii` | `64, 256, 1024, 1024*` | `benchmarks/LUD/lud_kernel.hip.cpp:206,217` (`dim3(BLOCK_SIZE, BLOCK_SIZE)`; *`bs64` `64*64=4096` clamped to AMDGPU max 1024; kernel is commented out in `lud_kernel.hip.cpp:217`) |
| `ms_bs{32,64,128,256}` | `_Z13gpu_mergesortPlS_lllP4dim3S1_` | `32, 64, 128, 256` | `benchmarks/MS/mergesort.cpp:26,88` (`dim3 threadsPerBlock(BLOCK_SIZE)`) |
| `nqu_bs{64,96,128,256}` | `_Z24solve_nqueen_cuda_kerneliiPjS_S_S_i` | `64, 96, 128, 256` | `benchmarks/NQU/nqueen.hip.cpp:493,532,598,636` (`dim3(THREAD_NUM)`) |
| `pcm_bs{32,64,128,256}` | `_Z3pcmPi` | `32, 64, 128, 256` | `benchmarks/PCM/pcm.hip.cpp:160` (`dim3(N)`) |
| `srad_bs{16,32}` | `_Z11srad_cuda_1PfS_S_S_S_S_iif`, `_Z11srad_cuda_2PfS_S_S_S_S_iiff` | `256, 1024` | `benchmarks/SRAD/srad.hip.cpp:214,225-227` (`dim3 dimBlock(BLOCK_SIZE, BLOCK_SIZE)`) |

#### `c6` vs `c5` Differences & $O_f$ Changes
Only the 4 `lud_bs*` configs changed per-kernel WG (`lud_diagonal` and `lud_internal`; `lud_perimeter` kept `16/32/64/128`):

| Config | Kernel | `c5` `(wg, O_f)` → `c6` `(wg, O_f)` | IR Byte-Identical to `c5`? |
|---|---|---|---|
| `lud_bs8` | `lud_diagonal` / `lud_internal` | `(16, 2.00) → (8, 2.00)` / `(16, 2.00) → (64, 2.00)` | **NO** *(see note below)* |
| `lud_bs16` | `lud_diagonal` / `lud_internal` | `(32, 2.00) → (16, 2.00)` / `(32, 2.00) → (256, 8.00)` | **YES** |
| `lud_bs32` | `lud_diagonal` / `lud_internal` | `(64, 2.00) → (32, 2.00)` / `(64, 2.00) → (1024, 8.53)` | **YES** |
| `lud_bs64` | `lud_diagonal` / `lud_internal` | `(128, 2.00) → (64, 1.00)` / `(128, 1.00) → (1024, 2.00)` | **YES** |
| Other 28 configs | all | unchanged | **28/28 YES** |

> **Honest note on `lud_bs8`:** `lud_bs8`'s `lud_perimeter` had identical `(wg=16, O_f=2.00)` in `c5` and `c6`, yet its emitted IR differed because HiGHS MIP on `lud_perimeter` hits its wall-clock `time_limit` (`FullILPSolver.cpp:562`), yielding a slightly different incumbent matching under different CPU loads. On GPU, `lud_bs8` is statistically `[NOISE]` vs `v43_static` (`1.0030x` in `c6`, `1.0037x` in `c8`).

---

### 3. `c8` Analysis: Pure-Diamond Flattening vs DP (`planBlockPair`)

- **Question:** Can `planBlockPair` produce the same all-speculative plan (empty matching + all-speculative ops + MergeBB selects) as `flattenDivergentPureDiamonds`, and do they use the same `CM.evaluate()`?
  - **Same `CM.evaluate()`:** **Yes** — both construct `DARMCostTerms` (`EliminatedBranchCredit = CostSplit2Way` for diamonds, `SelectCost = sum(CM.getSelectCost(...))`) and evaluate via `CM.evaluate()` / `CM.isProfitableGain()`.
  - **Plan-space coverage:** For 2-way canonical diamonds with `NL == 0 && NR == 0` or `S1Inst.Cands.empty()`, `planBlockPair` already produced an all-speculative empty-matching plan. When `S1Inst.Cands` was non-empty, `planBlockPair` did not explicitly compete the empty-matching all-speculative plan against the ILP/LagFlow matching. In `c8`, we added an explicit all-speculative (`EmptyMatch`) candidate inside `planBlockPair` whenever `Plan.IsCanonicalDiamond` and every instruction in `DDGL`/`DDGR` passes `canSafelySpeculate()`, competing directly under `CM.evaluate()`.
  - **Post-pass trigger audit on `c6` (32 configs):** `flattenDivergentPureDiamonds` triggered **3 times total**, all inside **`quantlib_ivol`** on residual blocks created after outer merging (`%merged.branch.split42 -> %if.end164` 1-way triangle `NetGain=1.70`, `%merged.branch.split43 -> %if.end164` 1-way triangle `NetGain=1.70`, and exposed 2-way diamond `%merged.bb39 -> %if.end164` `NetGain=3.70`).
  - **After removing `flattenDivergentPureDiamonds` (`c8`):** **31/32 configs are 100% byte-identical to `c7`**; **only `quantlib_ivol`** changed, and on GPU `quantlib_ivol` remains **`1.2167x [FASTER]`** vs `Base_c` (`0.9990x [NOISE]` vs `v43_static`).

---

### 4. `c9` Analysis: Main Loop Termination & `TreeDPRetry`

- **`AUDIT_CASCADE` across all 32 configs (42 kernels):** `hit_cap = 0` on **42/42 kernels**; `iters` ranged from `1` to `4` (max `4` on `cholla_exact` and `quantlib_ivol`, vs `cap >= 256`).
  - Changed the cap-hit handler in `CFMelder.cpp` from silent `WARNING + break` to `report_fatal_error`, with an explicit termination argument in comments (each continuing iteration commits at least one profitable merge on a finite CFG; non-profitable candidates are monotonically added to `RejectedBBs`).
- **`TreeDPRetry` audit across all 32 configs:** Triggered **19 times** across 17 configs (`athena_hlld`, `cholla_exact`, `cholla_hlld`, `lud_bs32`×2, `lud_bs64`×2, `ms_bs32/64/128/256`, `nqu_bs256`, `opencv_hsv_lab`, `pcm_bs32/64`, `quantlib_ivol`, `srad_bs16`, `srad_bs32`, `su2_ausm_up`). Every single trigger occurred on the **final** iteration when no root had a profitable merge (`TopGain <= 0`), adding a rejected BB and causing one no-op retry iteration that immediately exited.
  - Removing `TreeDPRetry` produces **32/32 byte-identical IR to `c8`**, confirming it changed **0/32 outputs**.

---

### 5. Real GPU Evaluation (`z390`, `gfx906`, ROCm 6.3.4, 3-Way Same-Round Interleaved)

Raw JSONs: `experiments/v5_core/z390_eval_c6_results.json` (post-`c6`) and `experiments/v5_core/z390_eval_c8_results.json` (post-`c8`). Each run interleaved `Base_c`, `v43_static`, and `v5_main` in the same rounds across all 32 configs.

#### Overall Geomean & F/N/S vs `Base_c`

| Evaluation | Variant | 32-Config Geomean | 14-Kernel Geomean | F / N / S (vs `Base_c`) | `v5_main` vs `v43_static` (32-cfg / 14-kern / F-N-S) |
|---|---|---:|---:|---:|---|
| **Post-`c6`** | `v43_static` | 1.1161x | 1.0979x | 21 / 9 / 2 | — |
| **Post-`c6`** | **`v5_main` (`c6`)** | **1.1190x** | **1.0993x** | 21 / 9 / 2 | **1.0027x** / **1.0014x** / `1 / 30 / 1` |
| **Post-`c8`** | `v43_static` | 1.1144x | 1.0960x | 20 / 9 / 3 | — |
| **Post-`c8`** | **`v5_main` (`c8`/`c9`)** | **1.1174x** | **1.0975x** | **22 / 8 / 2** | **1.0027x** / **1.0013x** / `1 / 30 / 1` |

#### All Configs Whose Assembly Differs vs `v43_static`

| Config | Post-`c6` (`v5_main` vs `Base_c` / vs `v43`) | Post-`c8` (`v5_main` vs `Base_c` / vs `v43`) | Cause |
|---|---|---|---|
| `nqu_bs64` | **1.0304x (F)** / **1.0975x (F)** | **1.0302x (F)** / **1.0971x (F)** | Real `wg=64` fixes `O_f: 6.00 → 1.50` |
| `lud_bs8` | 1.0253x (N) / 1.0030x (N) | 1.0107x (F) / 1.0037x (N) | HiGHS MIP `time_limit` incumbent variance |
| `srad_bs32` | 0.9841x (S) / 0.9905x (S) | 0.9855x (S) / 0.9897x (S) | Real `wg=1024` raises `O_f: 2.00/3.00 → 8.00/8.53` |
| `quantlib_ivol` | 1.2181x (F) / 1.0000x (N) *(identical)* | **1.2167x (F)** / **0.9990x (N)** | Removed `flattenDivergentPureDiamonds` (3 residual triggers) |


---

## Round 4 (`c10`–`c11`): Fully Deterministic ILP & Fixed `O = 2.0` (Zero External Subprocesses)

### 1. Commits & Codebase Size

| Commit | SHA | Summary | Verification |
|---|---|---|---|
| `c10` | `0ba478cf6` | Remove all wall-clock `time_limit` / `RemSec` cutoffs from `FullILPSolver` (purely deterministic `mip_max_nodes` + `simplex_iteration_limit` + lazy-cut iteration count; 600s hard wall-clock cap aborts via `report_fatal_error`); replace global `getFnILPBudgetMap` + `resetFunctionILPBudget` with stack-local RAII `ScopedFnILPBudget` per `runImpl`; clean `configureDeterministicHiGHS`. | 78/78 PASS; 32/32 verify; **20/20** `lud_bs8` & **96/96** (32×3) byte-identical under 8-way parallel + 4 CPU stress burners; 31/32 byte-identical to `c9` (only `lud_bs8` changed). |
| `c11` | `daa4d8f2c` | Fix cycle-model occupancy to constant `O = 2.0` via single flag `-darm-model-occupancy` (default `2.0`); delete global `setActiveFunctionOccupancy`/`getActiveFunctionOccupancy`; delete `BaselineOccupancy.{h,cpp}`, `-darm-wg-size`, `-darm-occ-*`, `-darm-audit-occ`, and all external subprocess calls from `opt`; keep direct `target-cpu` non-`gfx906` fatal-error guard; update `reproduce_paper.py` (drop WG map on `v5_*`, add `v5_occ1`/`v5_occ4`) and Test 22. | 78/78 PASS; 32/32 verify; **32/32 byte-identical to `c10 + -darm-occ-override=2`**; **96/96** (32×3) byte-identical under 8-way + 4 CPU stress burners. |

#### Codebase & Compile-Time Summary (`release/v4.3-clean` → `c11`)
- **`llvm/lib/Transforms/CFMelder/`:** **25 files, 20,043 LOC, 35 `cl::opt`** (down from 23,519 LOC / 49 `cl::opt` at `release/v4.3-clean`: **-3,476 LOC**, **-14 `cl::opt`**).
- **External `llc` / subprocess calls in `opt`:** **0** (down from 645 in `v4.3` and 42 in `c3`–`c10`).
- **32-config compile time (`v5_main` at `c11`, 8 workers):** wall-clock **95.00s** (sum CPU `351.59s`; dominated by HiGHS MIP on `lud_bs8`/`pcm_bs128`; zero network/ROCm subprocess latency).
- **Test 22 (`test_b2b/22_multi_arch_occupancy_profiles.ll`) rationale:** Kept under `-darm-cost-mode=insts` across all 3 solver modes and asserted to call `report_fatal_error` under `-darm-cost-mode=cycles` on non-`gfx906` `target-cpu` (`gfx1010`), now checked purely in-process without any external ROCm pipeline.

---

### 2. `c10` Determinism & `c10` vs `c9` Diff

- **Stressed determinism gates (8-way parallel + 4 extra CPU-burn stress processes):**
  - `lud_bs8` × 20 runs: **20/20 byte-identical** (`sha=b76b7c39cc4c4647`, `641.5s`).
  - All 32 configs × 3 runs: **96/96 byte-identical** (`368.2s`).
- **`c10` vs `c9` output diff (32 configs):** **31/32 byte-identical**; **only `lud_bs8`** changed.
  - Budget exhaustion on `lud_bs8` (`_Z13lud_perimeterPfii`, `for.inc95` vs `for.body106.lr.ph.2`, `NL=128 NR=152`): previously aborted non-deterministically at wall-clock `time_limit=60s`; now terminates deterministically at `limit=lp_iters` (`lp_iters=95713`, `nodes=1`, `obj=1514.099`, `dual=1542.100`, `gap_pct=1.82%`).

---

### 3. Real GPU Evaluation (`z390`, `gfx906`, ROCm 6.3.4)

#### A. Post-`c11` 3-Way Same-Round Interleaved (`Base_c`, `v43_static`, `v5_main`)
Raw JSON: `experiments/v5_core/z390_eval_c11_results.json`.

| Variant | 32-Config Geomean | 14-Kernel Geomean | F / N / S (vs `Base_c`) | `v5_main` vs `v43_static` |
|---|---:|---:|---:|---|
| `v43_static` | 1.1152x | 1.0967x | 22 / 8 / 2 | — |
| **`v5_main` (`c11`, `O=2.0`)** | **1.1200x** | **1.1014x** | **23 / 8 / 1** | **1.0037x** (14-kern **1.0033x**), **2 FASTER / 30 NOISE / 0 SLOWER** |

Configs where `v5_main` (`c11`) assembly differs from `v43_static` (9/32):
- `nqu_bs64`: `1.0332x (F)` vs `Base_c`, **`1.0972x (F)`** vs `v43_static`
- `nqu_bs256`: `1.0188x (F)` vs `Base_c`, **`1.0055x (F)`** vs `v43_static`
- `opencv_hsv_lab`: `1.0753x (F)` vs `Base_c`, `1.0253x (N)` vs `v43_static`
- `cholla_hlld` (`1.0000x N`), `lud_bs8` (`1.0004x N`), `pcm_bs256` (`0.9998x N`), `quantlib_ivol` (`0.9989x N`), `srad_bs16` (`0.9952x N`), `srad_bs32` (`1.0013x N`) — **0 SLOWER vs `v43_static`**.

#### B. Occupancy Sensitivity Table (`v5_occ1` / `v5_main (O=2)` / `v5_occ4`)
Raw JSON: `experiments/v5_core/z390_eval_c11_occ_sens_results.json` (12 changed configs evaluated in-round vs `Base_c` and `v5_main`; unchanged configs reuse `c11` `v5_main` ratios).

| Variant | `O` | Changed vs `v5_main` | 32-Config Geomean | 14-Kernel Geomean | vs `v5_main (O=2)` (SLOWER / FASTER) |
|---|---:|---:|---:|---:|---|
| `v5_occ1` | `1.0` | 12 | 1.1206x | 1.1021x | **4 SLOWER** (`nqu_bs64` 0.9851x, `nqu_bs128` 0.9867x, `srad_bs32` 0.9610x, `su2_ausm_up` 0.9928x); 1 FASTER (`srad_bs16` 1.1571x) |
| **`v5_main`** | **`2.0`** | 0 (ref) | **1.1200x** | **1.1014x** | baseline (**median & mode of 42 measured kernels = 2.0**, 15/42) |
| `v5_occ4` | `4.0` | 4 | 1.1178x | 1.0971x | **2 SLOWER** (`opencv_hsv_lab` 0.9638x, `srad_bs32` 0.9906x); **0 FASTER** |

---

### 4. Independent Blind OOD Generalization Suite (16 Workloads / 9 Unseen Kernels)

Evaluated on `z390` (`gfx906`, ROCm 6.3.4) under the **exact same protocol as the dev set (`FROZEN_STATE.md §4`)**: **19 interleaved rounds** per workload (cyclic order rotation per round, 3 warmup + 15 repeats per invocation, median per round, exact GPU oracle check `16/16 PASS`), **`.hsaco` SHA-256 deduplication** (identical binaries share the exact same in-round sample and report `v5/v43 = 1.0000x`, excluded from diff statistics), and exact paired Wilcoxon signed-rank `p < 0.05` + 95% bootstrap CI (10,000 resamples) + `0.5%` deadband. Raw JSON: `experiments/v5_core/z390_eval_ood_c11_results.json`.

- **`.hsaco` SHA-256 Verification:** All 5 IR-identical OOD kernels (`Landau`, `HLLD`, `TPACF`, `CED-NMS`, `SRAD-Stage2`; 8 workloads total) have **byte-identical `.hsaco` binaries** between `v43_static` and `v5_main` (`v5/v43 = 1.0000x`, excluded from diff statistics). The other 4 kernels (`MapAiry`, `SasPoint5`, `vLLM`, `SW2D`; 8 workloads total) produce distinct `.hsaco` binaries.
- **Aggregate Geomean vs `Base_c`:**
  - **All 16 OOD workloads:** `v43_static = 1.1090x`, **`v5_main (O=2.0) = 1.1112x`**
  - **15 OOD workloads (excluding `SRAD-Stage2`):** `v43_static = 1.1181x`, **`v5_main (O=2.0) = 1.1205x`**
  - **8 distinct-`.hsaco` workloads (`v5_main / v43_static`):** geomean **`1.0038x`** (**4 FASTER / 2 NOISE / 2 SLOWER**)

| OOD Workload | Kernel | `.hsaco` Diff (`v5!=v43`) | `v43_static` vs `Base_c` | `v5_main` vs `Base_c` | `v5_main / v43_static` | VGPR (`Base→v43→v5`) |
|---|---|---|---:|---:|---:|---|
| `Boost-MapAiry (65K mixed)` | `MapAiry` | **YES** | 1.4620x (F) | **1.4620x (F)** | 1.0000x (N) | 29→38→31 |
| `Boost-Landau (65K mixed)` | `Landau` | no (identical) | 1.1928x (F) | 1.1928x (F) | 1.0000x *(dedup)* | 22→37→37 |
| `Boost-Landau (65K coherent)` | `Landau` | no (identical) | 0.8295x (S) | 0.8295x (S) | 1.0000x *(dedup)* | 22→37→37 |
| `Cholla-HLLD (65K FP64)` | `HLLD` | no (identical) | 1.0395x (F) | 1.0395x (F) | 1.0000x *(dedup)* | 124→126→126 |
| `Cholla-HLLD (262K FP64)` | `HLLD` | no (identical) | 1.0401x (F) | 1.0401x (F) | 1.0000x *(dedup)* | 124→126→126 |
| `Cholla-HLLD (1M FP64)` | `HLLD` | no (identical) | 1.0447x (F) | 1.0447x (F) | 1.0000x *(dedup)* | 124→126→126 |
| `Boost-SasPoint5 (65K mix)` | `SasPoint5` | **YES** | 1.3976x (F) | **1.4063x (F)** | **1.0063x (F)** | 18→27→32 |
| `Boost-SasPoint5 (65K unif01)` | `SasPoint5` | **YES** | 0.8552x (S) | 0.8493x (S) | 0.9931x (S) | 18→27→32 |
| `Boost-SasPoint5 (65K coherent)` | `SasPoint5` | **YES** | 0.5400x (S) | 0.5436x (S) | 1.0067x (N) | 18→27→32 |
| `TPACF (16Kx16K 268M pairs)` | `TPACF` | no (identical) | 1.8818x (F) | 1.8818x (F) | 1.0000x *(dedup)* | 21→33→33 |
| `vLLM-Quant (64K BF16)` | `vLLM` | **YES** | 1.4901x (F) | **1.5031x (F)** | **1.0087x (F)** | 67→55→55 |
| `vLLM-Quant (128K BF16)` | `vLLM` | **YES** | 1.4858x (F) | **1.5001x (F)** | **1.0096x (F)** | 67→55→55 |
| `SW2D-Flux (256x256 FP64)` | `SW2D` | **YES** | 1.0086x (F) | 0.9983x (N) | 0.9897x (S) | 64→64→64 |
| `SW2D-Flux (512x512 FP64)` | `SW2D` | **YES** | 0.9827x (S) | **1.0000x (N)** | **1.0162x (F)** | 64→64→64 |
| `CED-NMS (1024x1024 uint8)` | `CED-NMS` | no (identical) | 1.2255x (F) | 1.2255x (F) | 1.0000x *(dedup)* | 16→14→14 |
| `SRAD-Stage2 (1024x1024 FP32)` | `SRAD-Stage2` | no (identical) | 0.9808x (N) | 0.9808x (N) | 1.0000x *(dedup)* | 15→14→14 |

#### `SRAD-Stage2` Variance Diagnosis
- **Observed variance:** Across the 19 rounds, `Base_c` spans `125.9–213.3 µs` (`med=188.16 µs`, `stdev=24.13 µs`) and `v5_main`/`v43_static` spans `132.2–217.1 µs` (`med=191.84 µs`, `stdev=25.86 µs`), yielding `0.9808x [NOISE]` vs `Base_c` (`v5/v43 = 1.0000x` via `.hsaco` dedup).
- **Root cause (GPU dynamic DPM clock scaling, NOT run order or warmup):**
  - *Run order ruled out:* when `Base_c` runs first (even rounds, `n=10`), median ratio is `0.9799x`; when `v5_main` runs first (odd rounds, `n=9`), median ratio is `0.9808x`.
  - *Cache/warmup ruled out:* raising warmup from `0 → 3 → 30` consecutive launches inside `bench_hip` leaves `stdev` unchanged (`17.45 → 16.21 → 16.12 µs`, still oscillating `149.1–201.4 µs` even after 30 warmups).
  - *Clock scaling:* `rocm-smi --showclocks` reports idle `mclk = 350 MHz` / `sclk = 808 MHz`; each `bench_hip` invocation is only ~5–6 ms total, so dynamic `mclk`/`sclk` DPM ramp-up oscillates across runs on this short memory-bandwidth-bound kernel. In an earlier un-deduplicated 3-batch run, sampling the identical `.hsaco` twice happened to catch different DPM states (`218.7 µs` vs `162.7 µs`), creating a spurious `1.34x` artifact that disappears under the 19-round deduplicated protocol.

#### Slower OOD Workloads vs `Base_c` & Actual Branch Divergence Ratios
The prebuilt `bench_hip` runner does not instrument hardware per-branch dynamic divergence counters; however, because all inputs are deterministically generated (`n = 65,539`, `1,025` wave64s), the exact wave64 branch-divergence ratios are determined analytically from the input distributions:

| Workload | `v43_static` / `v5_main` vs `Base_c` | Actual Wave64 Branch Divergence on Input | Explanation |
|---|---:|---|---|
| `Boost-Landau (65K coherent)` | `0.8295x (S)` / `0.8295x (S)` | **0 / 1,025 waves (`0.0%`)** diverge on any branch | Input assigns `vals[i] = anchors[(i // 256) % 16]`: every 256-thread block (4 wave64s) receives the identical scalar value. `Base_c` skips untaken arms via `s_cbranch_execz`; static `p = 1.0` merging pays unconditional merge/select cost. |
| `Boost-SasPoint5 (65K coherent)` | `0.5400x (S)` / `0.5436x (S)` | **0 / 1,025 waves (`0.0%`)** diverge on any branch | Input assigns `vals[i] = anchors[(i // 256) % 22]`: every 256-thread block receives the identical scalar value (`0%` divergence across all 22 intervals). |
| `Boost-SasPoint5 (65K unif01)` | `0.8552x (S)` / `0.8493x (S)` | **0% on sign (`x < 0`) & outer (`|x| >= 1`) branches** (18 of 22 intervals dead); ~100% only within the 4 sub-intervals of `[0, 1)` | Uniform random `x ∈ [0, 1)` never enters `x < 0` or `|x| >= 1`. Static `p = 1.0` merges across dead intervals that `Base_c` skips for free via `s_cbranch_execz`. |

On all 4 OOD kernels where fixed `O = 2.0` produced distinct `.hsaco` binaries (`MapAiry`, `SasPoint5`, `vLLM`, `SW2D`), `v5_main` achieves **`1.0038x`** geomean over `v43_static` (`4 FASTER / 2 NOISE / 2 SLOWER`), independently validating fixed `O = 2.0`.

---

## Round 5 (`c13`–`c18`): Structural Simplification (Zero Behavior Change)

All six commits (`c13`–`c18`) preserve **100% byte-identical IR** to `c11` across all 41 inputs (32 dev configs + 9 OOD kernels) on every active variant (`v5_main`, `v5_insts`, `v5_lagflow`, `v5_occ1`, `v5_occ4`, `v5_tier_l1`, `v5_tier_hbm`; plus `v5_greedy` through `c16`), pass all 78 unit tests, and pass 24/24 under-load determinism checks (8-way parallel + 4 CPU-burn stress processes).

### 1. Per-Commit Metrics (`c11` → `c18`)

| Commit | SHA | Summary | Files | LOC | `cl::opt` (incl. `extern`) | Byte-Identity Gate | Unit / Stress-Det |
|---|---|---|---:|---:|---:|---|---|
| `c11` *(base)* | `daa4d8f2c` | Round 4 baseline (fixed `O=2.0`, 0 subprocesses) | 25 | 20,043 | 35 | golden ref (328 hashes) | 78/78 / 96/96 |
| `c13` | `fef1f949c` | Deduplicate utilities into `CFMelderUtils`; eliminate global mutable state (`DDGPassState`, by-value `getDARMCostModel()`, `constexpr IdenticalTypesOnly`) | 25 | 20,006 (`-37`) | 35 | **328/328** (41×8) | 78/78 / 24/24 |
| `c14` | `ec0067f4b` | Split `DDGB2BMelder::planBlockPair` (1,754 → 115 lines) into 11 explicit stage functions | 25 | 20,097 (`+91`) | 35 | **328/328** (41×8) | 78/78 / 24/24 |
| `c15` | `92c271518` | Split `meldMultiWayPattern` (1,467 → 160 lines) into stage helpers; deduplicate dispatch-block hoisting | 25 | 20,064 (`-33`) | 35 | **328/328** (41×8) | 78/78 / 24/24 |
| `c16` | `30ec0d710` | Unify ILP & LagFlow behind `darm_stage1::Stage1Solver`; delete unreachable `ForceNonSpec` paths & unused `isAMDGPUInlineConst` / `solveLagrangianFlowOnInstance` | 25 | 19,934 (`-130`) | 35 | **328/328** (41×8) | 78/78 / 24/24 |
| `c17` *(revertible)* | `e42275b1a` | Remove greedy mode (`-darm-region-tree-dp=false`, `MultiWayMelder::run`, `v5_greedy`) | 25 | 19,765 (`-169`) | 34 (`-1`) | **287/287** (41×7) | 78/78 / 24/24 |
| `c18` *(revertible)* | `eed265535` | Remove SW mode (`-cfmelder-b2b-mode`, `-dump-seq-align-stats`, `NeedlemanWunsch.h`, `InstrMeldingProfitabilityModel`, `linearizeBb`, SW branches; keep `SmithWaterman.h` for `RegionAnalyzer`) | **24** | **19,385** (`-380`, `-658` vs `c11`, **`-4,134` vs `v4.3`**) | **31** (`-3`, 29 defs + 2 `extern`) | **287/287** (41×7) | 78/78 / 24/24 |

### 2. Top-10 Largest Functions Progression (`c11` → `c18`)

| Rank | `c11` (Baseline) | `c14` (after splitting `planBlockPair`) | `c15`–`c16` (after splitting `meldMultiWayPattern`) | `c18` (Final) |
|---:|---|---|---|---|
| 1 | `DDGB2BMelder::planBlockPair` (**1,751**) | `meldMultiWayPattern` (**1,467**) | `solveFullILP2Way` (**855**) | `solveFullILP2Way` (**855**) |
| 2 | `meldMultiWayPattern` (**1,466**) | `solveFullILP2Way` (855) | `RegionGroupingDP::solveNode` (556) | `RegionGroupingDP::solveNode` (556) |
| 3 | `solveFullILP2Way` (855) | `RegionGroupingDP::solveNode` (556) | `CFMelder.cpp:runImpl` (493) | `RegionMelder::evaluateMergeGainImpl` (479) |
| 4 | `RegionGroupingDP::solveNode` (556) | `CFMelder.cpp:runImpl` (493) | `RegionMelder::evaluateMergeGainImpl` (481) | `CFMelder.cpp:runImpl` (**369**) |
| 5 | `CFMelder.cpp:runImpl` (491) | `RegionMelder::evaluateMergeGainImpl` (481) | `MultiWayMelder::applyIntervalGrouping` (364) | `MultiWayMelder::applyIntervalGrouping` (364) |
| 6 | `RegionMelder::evaluateMergeGainImpl` (481) | `MultiWayMelder::applyIntervalGrouping` (364) | `RegionComparator::compare` (346) | `getGFX906CycleWeight` (317) |
| 7 | `MultiWayMelder::applyIntervalGrouping` (364) | `RegionComparator::compare` (346) | `getGFX906CycleWeight` (317) | `tryMeldOpaqueTailElseIfPair` (314) |
| 8 | `RegionComparator::compare` (346) | `getGFX906CycleWeight` (317) | `tryMeldOpaqueTailElseIfPair` (314) | `planMultiWaySandboxTrajectory` (313) |
| 9 | `getGFX906CycleWeight` (317) | `tryMeldOpaqueTailElseIfPair` (314) | `planMultiWaySandboxTrajectory` (313) | `RegionComparator::compare` (**298**) |
| 10 | `tryMeldOpaqueTailElseIfPair` (314) | `DARMCostModel::getInstructionWeight` (274) | `DARMCostModel::getInstructionWeight` (274) | `DARMCostModel::getInstructionWeight` (274) |

### 3. Global Mutable State Audit (`c13`)

- **Eliminated in `c13`:**
  1. `DARMCostModel.cpp:93` (`static DARMCostModel M;`) → replaced with by-value `DARMCostModel getDARMCostModel()`.
  2. `InstructionMatch.h:15` (`static bool IdenticalTypesOnly;`) → never mutated; changed to `static constexpr bool IdenticalTypesOnly = true;`.
  3. `DDGB2BMelder.cpp:94` (`static thread_local int64_t *ActiveFnILPBudget`) & `DDGB2BMelder.cpp:1128` (`static std::map<...> ILPCache`) → replaced with stack-local `DDGPassState` created in `runImpl` and passed explicitly through `RegionGroupingDP`, `MultiWayMelder`, `RegionMelder`, and `DDGB2BMelder`.
- **Remaining globals (cannot be removed due to LLVM pass ABI):**
  1. `CFMelder.cpp:113`: `static char CFMelderLegacyPass::ID` — required by LLVM Legacy `FunctionPass` registration (`PassRegistry`).
  2. `RegionMelder.cpp:32–36`: 5 `STATISTIC(...)` counters — standard LLVM pass statistics (read only by `opt -stats`, never read by optimization logic).
  3. 29 `cl::opt<...>` flag definitions — LLVM command-line options (immutable after `cl::ParseCommandLineOptions`).

### 4. Reachability Audit & Deleted Unreachable Paths (`c14`–`c16`, `c18`)

- **`c14` (`planBlockPair` scheduling paths — BOTH retained):**
  - Audited with `-darm-audit-ddg` across all 41 inputs (32 dev + 9 OOD):
    - `v5_main`: **ILP direct path (`scheduleILPDirect`) hit 1,117 times across 39/41 inputs**; **Stage-2 default path (`scheduleStage2Default`) hit 392 times across 25/41 inputs** (via LagFlow fallback on `max_cands`/`fn_budget`/`lp_iters`, empty candidates, and all-speculative competition).
    - `v5_lagflow`: **Stage-2 default path hit 1,556 times across 40/41 inputs** (`ilp-direct = 0`).
  - Because both paths are actively reached in production, both are retained as clean, separate stage functions.
- **`c16` (unreachable paths deleted with static proof):**
  - `Stage1LagConfig::ForceNonSpec` and `LagrangianFlowConfig::ForceNonSpec` (branchless equality mode in `LagrangianFlowMatcher.h`): initialized to `false` and **never set to `true` anywhere in the repository** (0 callers). Deleted all `ForceNonSpec` branches, the `NonSpecL`/`NonSpecR` Dinic cardinality pre-check, `coversAllNonSpec`, and `DivergedInfeasible` guard.
  - `darm_qap::isAMDGPUInlineConst` (0 callers, superseded by `DARMCostModel::isAMDGPUInline32bWord`) and `darm_qap::solveLagrangianFlowOnInstance` (replaced by `darm_stage1::LagFlowStage1Solver::solve`).
- **`c18` (SW-only files/code audit):**
  - Deleted `NeedlemanWunsch.h` (0 callers across the repo), `InstrMeldingProfitabilityModel`, `linearizeBb`, `-cfmelder-b2b-mode`, `-dump-seq-align-stats`, and all SW-only branches.
  - Retained `SmithWaterman.h` and `SeqAlignmentUtils.h` because `RegionAnalyzer::computeSARegionMatch` (`RegionAnalyzer.cpp:435`) uses `SmithWaterman<Region *>` for sub-region sequence alignment in R2R melding.
- **Preserved reproduction branch (`repro/v5-greedy-sw` @ `30ec0d710` = `c16`):**
  - The greedy ablation is reproduced via the `v5_greedy` variant on branch `repro/v5-greedy-sw` (pointing to `c16`, differing from `v5_main` only in search strategy: greedy vs `RegionGroupingDP`).
  - The in-tree SW mode (`-cfmelder-b2b-mode=sw`) is also preserved on `repro/v5-greedy-sw` (frozen; no further commits on this branch).
  - The paper's original DARM baseline (`DARM_orig_c`) continues to be built from frozen commit `e9bc054`.

### 5. Simplification Candidates Deferred (Would Change Behavior)

Per Round 5 zero-behavior-change rules, the following opportunities were identified and **intentionally left untouched**:
1. **`MultiWayMelder::evaluateIntervalRowInSandbox` / `applyIntervalGrouping` vs `MultiWayPredSynthesizer`:** `applyIntervalGrouping` and `evaluateIntervalRowInSandbox` synthesize interval predicates (`mw.int.pref`, `mw.int.arm`) in slightly different SSA emission order than `MultiWayPredSynthesizer`; unifying them would rename/reorder IR instructions and break byte-identity.
2. **Dead `MultiWayMode` (`-darm-multiway-mode`) enum values (`LeftToRight`, `RightToLeft`, `Off`):** `MultiWayMode` defaults to `Auto` and is never changed in any paper/v5 variant, but deleting the flag or unused branches would change CLI surface.
3. **`RegionAnalyzer` `SimilarityThreshold` (`-cfmelder-similarity-threshold`):** still gates B2R post-dominator preference (`+0.05` bonus at `RegionAnalyzer.cpp:600`); removing it could alter B2R target selection on multi-candidate blocks.
4. **Unused private fields `TTI`, `DT`, `LI` in `DDGB2BMelder`:** left for API stability with existing constructor call sites (purely cosmetic; zero runtime impact).
5. **Coherent-input static `p = 1.0` over-merging:** static `p = 1.0` assumes every divergent branch diverges on every wavefront; avoiding regressions on 0%-divergence coherent inputs (see `KNOWN_ISSUES.md §3.11`) requires either dynamic profiling or runtime divergence guarding, which changes optimization behavior.


---

## Freeze Round (`F1`–`F4`, `v5.0-final`)

### F1: Final Cleanup Commits (`f1`–`f4`)

| Commit | SHA | Change | Gate & Metrics |
|---|---|---|---|
| `f1` | `14c55ec65` | Unified `evaluateIntervalRowInSandbox` and `applyIntervalGrouping` onto `MultiWayPredSynthesizer` (`-62` LOC; `applyIntervalGrouping`: `364 -> 318` lines) | `78/78` unit tests PASS; `281/287` IR byte-identical to `c18`; sole IR diff (`opencv_hsv_lab`, SSA numbering only) verified **100% byte-identical `.s`** via `rocm_compile_asm.sh` on `z390` (`sha256=a70a5c06...`); `24/24` stress-det PASS |
| `f2` | `5b18f0145` | Confirmed `-cfmelder-multiway-mode` only retains `Auto` / `Off`; added `v5_nomultiway` (`-cfmelder-multiway-mode=off`) to `scripts/reproduce_paper.py` | `78/78` unit tests PASS; `41/41` `v5_nomultiway` IR `-verify` PASS (differs from `v5_main` on `12/41` inputs); all other variants byte-identical to `f1` |
| `f3` | `edcf5e336` | Audited `SimilarityThreshold` + `+0.05` post-dominator bonus in `RegionAnalyzer::findMostSimilarBb`: **0 / 287** runs (`0 / 41` inputs) changed -> deleted directly (`cl::opt` definitions: `28 -> 27`) | `78/78` unit tests PASS; **`287/287` byte-identical to `f1`/`f2`**; `24/24` stress-det PASS |
| `f4` | `606417888` | Removed unused `TTI` / `DT` / `LI` private fields from `DDGB2BMelder` and updated all 10 call sites | `78/78` unit tests PASS; **`287/287` byte-identical to `f3`**; `24/24` stress-det PASS; **final codebase: 24 files, 19,300 LOC, 27 `cl::opt` definitions** |

### F2: Constants, Sensitivity & ILP Fallback Audit
Full tables, `file:line` references, and provenance classification are in [`experiments/v5_core/CONSTANTS.md`](CONSTANTS.md).
- **Sensitivity (`×0.5` / `×2.0` across 41 inputs on all 18 "历史调参沿用" constants):** 12/18 change `<= 1` input in each direction (6 are `0/41` both ways). Highest-sensitivity constants: `LocalRegHeadroom` (`5/41` both ways: 4 `lud_*` + `rsbench_faddeeva`), `ILPMaxLpIters` (`4/41` on `×0.5`, `1/41` on `×2.0`), and `PosPen` (`3/41` both ways). Boundary finding: halving `kMultiWayMaxArms` (`32 -> 16`) crashes on `OOD_TPACF` (>16-arm switch), while `×2.0` (`64`) changes `0/41`.
- **Stage-1 ILP Fallback Breakdown (`v5_main`, 41 inputs):** `1,509` committed B2B calls (`363` empty-side + `1,146` non-empty Stage-1). Of `1,146` non-empty calls, **`1,117` (`97.47%`)** succeed via ILP-direct (`1,115` certified globally optimal + `2` valid MIP incumbents on `lud_bs8`/`rsbench_faddeeva`) and **`29` (`2.53%`)** fall back deterministically to LagFlow across `6/41` inputs (`fn_budget`=16 in `OOD_MapAiry`, `max_cands`=10 in `lud_bs16/32/64` & `pcm_bs128/256`, `lp_iters`=3 in `OOD_Landau`/`OOD_MapAiry`/`lud_bs16`, `time_limit`=0).

### F3: Final 12-Variant GPU Evaluation on `z390` (`gfx906`, ROCm 6.3.4)
- **GPU Clock Status:** `rocm-smi --showclocks --showperflevel` before & after F3: `Performance Level: auto` (`sclk` idle `808 MHz`, `mclk` `350 MHz`). Clock locking requires `root` on `/sys/class/drm/card0/device/power_dpm_force_performance_level` (`0644 root:root`, no passwordless `sudo`); evaluated under `auto` with strict `FROZEN_STATE §4` 19-round in-round interleaving, cyclic order rotation, and `.hsaco` SHA-256 deduplication.
- **Raw Data:** [`z390_eval_f3_dev_12var.json`](z390_eval_f3_dev_12var.json), [`z390_eval_f3_ood_12var.json`](z390_eval_f3_ood_12var.json), [`f3_dev_compile_times.json`](f3_dev_compile_times.json).

| Variant | Dev 32-cfg GM | Dev 14-kern GM | Dev vs Base (F/N/S) | Dev `v5_main / var` GM (F/N/S) | OOD 16-wkld GM | OOD 15-wkld (excl. SRAD2) | OOD vs Base (F/N/S) |
|---|---:|---:|:---:|---:|---:|---:|:---:|
| `Base_c` | 1.0000x | 1.0000x | 0/32/0 | 1.1202x (23/8/1) | 1.0000x | 1.0000x | 0/16/0 |
| `DARM_orig_c` | 1.0631x | 1.0379x | 21/7/4 | 1.0538x (13/15/4) | 0.9064x* (n=13) | 0.9026x* (n=12) | 3/4/6* |
| `v43_static` | 1.1148x | 1.0961x | 22/8/2 | 1.0042x (3/29/0) | 1.1042x | 1.1186x | 10/1/5 |
| **`v5_main`** | **1.1202x** | **1.1022x** | **23/8/1** | **1.0000x (0/32/0)** | **1.1061x** | **1.1206x** | **9/3/4** |
| `v5_insts` | 1.1092x | 1.0942x | 23/8/1 | 1.0097x (4/26/2) | 1.0826x | 1.0952x | 9/3/4 |
| `v5_lagflow` | 1.1196x | 1.1009x | 23/8/1 | 1.0009x (1/31/0) | 1.1467x | 1.1646x | 9/3/4 |
| `v5_nomultiway` | 1.1051x | 1.0881x | 19/8/5 | 1.0132x (6/26/0) | 1.1027x | 1.1169x | 9/3/4 |
| `v5_greedy` (`repro/v5-greedy-sw`) | 1.1221x | 1.1044x | 24/6/2 | 0.9981x (6/24/2) | 1.2564x | 1.2104x | 11/2/3 |
| `v5_occ1` | 1.1223x | 1.1055x | 24/6/2 | 0.9977x (6/25/1) | 1.1695x | 1.1206x | 10/3/3 |
| `v5_occ4` | 1.1179x | 1.0975x | 24/6/2 | 1.0014x (2/30/0) | 1.1088x | 1.1235x | 11/1/4 |
| `v5_tier_l1` | 1.1203x | 1.1023x | 23/8/1 | 0.9999x (0/32/0) | 1.1061x | 1.1206x | 9/3/4 |
| `v5_tier_hbm` | 1.1203x | 1.1022x | 23/8/1 | 1.0000x (0/32/0) | 1.1061x | 1.1206x | 9/3/4 |

\* `DARM_orig_c` times out on OOD `vLLM` (>900s) and `CED-NMS` (>15s infinite loop); its OOD geomean covers the 13 completed workloads.

- **Compile Time (32 dev configs, 1-core serial on Mac):** `v5_main = 193.48s` vs `v43_static = 388.40s` (**2.01× faster**; `pcm_bs128`: `173.42s -> 15.29s`, `11.3×`; `pcm_bs256`: `36.73s -> 1.76s`, `20.9×`).

### F4: Freeze Artifact & Tag
- Frozen specification written to [`FROZEN_STATE_v5.md`](../../FROZEN_STATE_v5.md) (`FROZEN_STATE.md` untouched).
- Tagged **`v5.0-final`** on `exp/v5-core` and pushed to `origin` alongside `exp/v5-core`.
