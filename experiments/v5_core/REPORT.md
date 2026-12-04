# `v5-core` Simplification Report (`exp/v5-core`)

**Base Commit:** `release/v4.3-clean` (`f870ecbf3`)  
**Branch:** `exp/v5-core`  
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
