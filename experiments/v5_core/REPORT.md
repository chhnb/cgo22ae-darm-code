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
