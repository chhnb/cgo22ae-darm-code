# AMD Radeon PRO W7900D (`gfx1100`, Native ROCm 7.2.4 / LLVM 22) Final GPU Evaluation Report

## 1. Experimental Setup & Reproducibility
- **Hardware**: AMD Radeon PRO W7900D 48 GB (`gfx1100`, RDNA 3, 96 CUs, Wave32/Wave64 on SIMD32)
- **Toolchain**: Native ROCm 7.2.4 (`AMD clang version 22.0.0git`, `rocm-7.2.4`, commit `f58b06dce1f9c15707c5f808fd002e18c2accf7e`) for all 4 stages (device IR emission, `opt` pass plugin, `llc -mcpu=gfx1100`, `ld.lld`, host bundling & linking).
- **Plugin Branch & Commit**: `feat/llvm22-rocm72` @ `8c28ab787` (5/5 FileCheck tests PASS, 39/39 LLVM Verifier PASS).
- **Fairness Protocol**: Identical native LLVM 22 `Base.ll` across all roles; `-darm-pre-canonicalize=false` enforced so `Ours` runs zero extra canonicalization passes before `CFMelder`; 5 interleaved timing rounds per benchmark with full correctness verification.
- **Archived Raw CSVs**:
  - [w7900d_rocm724_t2_w32.csv](results/w7900d_rocm724_t2_w32.csv)
  - [w7900d_rocm724_t2_w64.csv](results/w7900d_rocm724_t2_w64.csv)
  - [w7900d_rocm724_t1_w64.csv](results/w7900d_rocm724_t1_w64.csv)

---

## 2. Geomean Summary (38/39 PASS: Table 1 26/26, Table 2 12/13)

| Suite | Valid Cases | `Ours_insts` / Base | **`Ours_cycles (gfx1100)` / Base** | `DARM (LLVM 22)` / Base *(ref)* | `Ours_cycles` / `DARM` *(ref)* |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Table 2 — Wave32** | 12 / 13 | 1.1201× | **1.1279×** | 0.9415× *(11 valid)* | **1.1980×** |
| **Table 2 — Wave64** | 12 / 13 | 1.1231× | **1.1288×** | 0.9687× *(11 valid)* | **1.1653×** |
| **Table 1 — Wave64** | **26 / 26** | 1.0487× | **1.0723×** | 1.0430× *(22 valid)* | **1.0411×** |
| **ALL Benchmarks — Wave64** | **38 / 39** | 1.0717× | **1.0898×** | 1.0162× *(33 valid)* | **1.0833×** |

> [!NOTE]
> `Ours_cycles` (calibrated for `gfx1100`) consistently outperforms `Ours_insts` across every suite (`+0.8%` on T2 W32, `+0.6%` on T2 W64, `+2.4%` on T1 W64, `+1.8%` overall), demonstrating that architecture-specific cycle modeling transfers cleanly from CDNA/Vega (`gfx906`) to RDNA 3 (`gfx1100`) under native LLVM 22.
> Only `Quicksort` is excluded from the Geomean because upstream HeCBench `Quicksort` fails self-verification even on unoptimized `Base` on RDNA 3.

---

## 3. Table 2 Detailed Results (13 Open-Source GPU Benchmarks)

### 3.1 Wave32 (Native RDNA 3 Default)

| Benchmark | Base | `Ours_insts` (vs Base) | **`Ours_cycles` (vs Base)** | `DARM` (vs Base) *(ref)* | Status |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `TPACF` | 4540.38 µs | 4298.48 µs (1.0563×) | **4268.92 µs (1.0636×)** | 0.2821× | PASS |
| `vLLM_quant` | 1000.54 µs | 885.81 µs (1.1295×) | **895.98 µs (1.1167×)** | 0.9978× *(norep)* | PASS |
| `cholla_exact` | 1108.50 µs | 949.64 µs (1.1673×) | **942.12 µs (1.1766×)** | 1.0812× | PASS |
| `rsbench_faddeeva` | 118.74 µs | 116.20 µs (1.0219×) | **112.44 µs (1.0560×)** | 1.0024× | PASS |
| `HLLD` | 1552.00 µs | 1551.84 µs (1.0001×) | **1552.16 µs (0.9999×)** | 0.9997× *(norep)* | PASS |
| `CED-NMS` | 34.84 µs | 34.24 µs (1.0175×) | **32.84 µs (1.0609×)** | 1.0128× | PASS |
| `TIGRE_Siddon` | 1.2452 ms | 0.8111 ms (1.5352×) | **0.8152 ms (1.5275×)** | 1.0167× *(verify fail)* | PASS |
| `clink` | 45.2722 ms | 32.8492 ms (1.3782×) | **32.8300 ms (1.3790×)** | 1.2809× | PASS |
| `XSBench` | 0.4320 s | 0.4390 s (0.9841×) | **0.4330 s (0.9977×)** | 1.0000× | PASS |
| `HiPIMS_NSWEs2nd` | 1552.43 µs | 1228.29 µs (1.2639×) | **1229.44 µs (1.2627×)** | 1.2359× | PASS |
| `BGFlood_ButtingerY` | 74.16 µs | 74.02 µs (1.0019×) | **74.12 µs (1.0005×)** | 0.9899× | PASS |
| `BGFlood_ButtingerX_f64` | 279.18 µs | 273.38 µs (1.0212×) | **273.78 µs (1.0197×)** | 0.9859× | PASS |
| `Quicksort` *(excl.)* | 11.9605 ms | 12.0145 ms (0.9955×) | 11.9545 ms (1.0005×) | 0.9855× | Base VERIFY_FAIL |
| **Geomean (12 PASS)** | — | **1.1201×** | **1.1279×** | 0.9415× | **12/12** |

### 3.2 Wave64

| Benchmark | Base | `Ours_insts` (vs Base) | **`Ours_cycles` (vs Base)** | `DARM` (vs Base) *(ref)* | Status |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `TPACF` | 4688.37 µs | 4237.45 µs (1.1064×) | **4251.25 µs (1.1028×)** | 0.3978× | PASS |
| `vLLM_quant` | 851.22 µs | 760.54 µs (1.1192×) | **770.66 µs (1.1045×)** | 0.9401× *(norep)* | PASS |
| `cholla_exact` | 1160.82 µs | 999.92 µs (1.1609×) | **987.44 µs (1.1756×)** | 1.0758× | PASS |
| `rsbench_faddeeva` | 118.36 µs | 116.22 µs (1.0184×) | **112.08 µs (1.0560×)** | 1.0007× | PASS |
| `HLLD` | 1552.50 µs | 1552.66 µs (0.9999×) | **1551.88 µs (1.0004×)** | 1.0000× *(norep)* | PASS |
| `CED-NMS` | 27.08 µs | 26.26 µs (1.0312×) | **25.50 µs (1.0619×)** | 1.0196× | PASS |
| `TIGRE_Siddon` | 1.1858 ms | 0.7700 ms (1.5400×) | **0.7684 ms (1.5432×)** | 1.1004× *(verify fail)* | PASS |
| `clink` | 43.5479 ms | 33.0932 ms (1.3159×) | **33.0914 ms (1.3160×)** | 1.2142× | PASS |
| `XSBench` | 0.4360 s | 0.4370 s (0.9977×) | **0.4380 s (0.9954×)** | 1.0000× | PASS |
| `HiPIMS_NSWEs2nd` | 1581.20 µs | 1223.16 µs (1.2927×) | **1223.26 µs (1.2926×)** | 1.2649× | PASS |
| `BGFlood_ButtingerY` | 73.30 µs | 73.34 µs (0.9995×) | **73.42 µs (0.9984×)** | 0.9935× | PASS |
| `BGFlood_ButtingerX_f64` | 278.66 µs | 272.76 µs (1.0216×) | **272.82 µs (1.0214×)** | 0.9905× | PASS |
| `Quicksort` *(excl.)* | 12.6517 ms | 12.5588 ms (1.0074×) | 12.6847 ms (0.9974×) | 1.0077× | Base VERIFY_FAIL |
| **Geomean (12 PASS)** | — | **1.1231×** | **1.1288×** | 0.9687× | **12/12** |

---

## 4. Table 1 Detailed Results (26 CGO'22 Benchmarks, Wave64 — 26/26 PASS)

| Benchmark | Base (ms) | `Ours_insts` (vs Base) | **`Ours_cycles` (vs Base)** | `DARM` (vs Base) *(ref)* | Status |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `BIT-bs32` | 2.900 | 0.9946× | **1.0467×** | 1.0637× | PASS |
| `BIT-bs64` | 2.399 | 1.0989× | **0.9975×** | 1.0545× | PASS |
| `BIT-bs128` | 2.773 | 1.0008× | **1.0518×** | 1.0016× | PASS |
| `BIT-bs256` | 3.260 | 1.0347× | **1.0000×** | 0.9978× | PASS |
| `PCM-bs32` | 376.221 | 0.9999× | **1.1938×** | 1.1152× | PASS |
| `PCM-bs64` | 499.562 | 1.0017× | **1.1522×** | 1.0801× | PASS |
| `PCM-bs128` | 719.222 | 1.0283× | **1.0214×** | 1.0311× | PASS |
| `PCM-bs256` | 1467.130 | 1.1540× | **1.6680×** | 1.0785× | PASS |
| `DCT-bs4` | 19.213 | 1.0271× | **1.0043×** | 1.0140× | PASS |
| `DCT-bs8` | 8.999 | 0.9768× | **0.9460×** | 0.9730× | PASS |
| `DCT-bs16` | 7.398 | 0.9061× | **0.9325×** | 0.9283× | PASS |
| `MS-bs32` | 469.017 | 1.0013× | **1.0005×** | N/A *(Verifier crash)* | PASS |
| `MS-bs64` | 469.411 | 1.0000× | **1.0006×** | N/A *(Verifier crash)* | PASS |
| `MS-bs128` | 469.311 | 0.9999× | **1.0014×** | N/A *(Verifier crash)* | PASS |
| `MS-bs256` | 469.710 | 1.0008× | **0.9997×** | N/A *(Verifier crash)* | PASS |
| `LUD-bs8` | 31.598 | 1.0327× | **1.0505×** | 1.0203× | PASS |
| `LUD-bs16` | 24.055 | 1.0157× | **1.0227×** | 0.9980× | PASS |
| `LUD-bs32` | 86.792 | 1.1157× | **1.0605×** | 1.3066× | PASS |
| `LUD-bs64` | 134.158 | 1.0020× | **1.0654×** | 1.0234× | PASS |
| `SRAD-bs16` | 4.888 | 1.0407× | **1.0005×** | 0.9978× | PASS |
| `SRAD-bs32` | 5.279 | 1.0239× | **1.0194×** | 0.9663× | PASS |
| `NQU-bs64` | 505.319 | 1.2384× | **1.2383×** | 1.1239× | PASS |
| `NQU-bs96` | 345.479 | 1.2661× | **1.2387×** | 1.1266× | PASS |
| `NQU-bs128` | 270.662 | 1.2632× | **1.2364×** | 1.1217× | PASS |
| `NQU-bs256` | 142.754 | 1.2293× | **1.2056×** | 1.0947× | PASS |
| `GPU_EX-bs32` | 2.139 | 0.9241× | **0.9497×** | 0.9001× | PASS |
| **Geomean (26 PASS)** | — | **1.0487×** | **1.0723×** | 1.0430× *(22 valid)* | **26/26** |

---

## 5. Key Engineering & Architectural Findings
1. **LLVM 22 Opaque-Pointer & Attribute Adaptation (`39353a65a`, `8c28ab787`)**:
   - Handling `noundef` on pure `speculatable` LLVM 22 math intrinsics (`@llvm.fmuladd`, `@llvm.exp`) unlocked `clink` (`1.379× W32 / 1.316× W64`), `LUD-bs32`, and improved `vLLM_quant`/`cholla_exact`/`HiPIMS`.
   - Supporting chained opaque-pointer row/cell LDS GEPs + dominating-load live-value forwarding unlocked all 4 `NQU` configs (`1.206×–1.239×`, zero redundant LDS loads).
2. **`Ours_cycles (gfx1100)` vs `Ours_insts`**:
   - On `PCM-bs32/64/256` (`1.194× / 1.152× / 1.668×` vs `1.000× / 1.002× / 1.154×`), `rsbench_faddeeva` (`1.056×` vs `1.018×`), and `CED-NMS` (`1.062×` vs `1.031×`), the empirically calibrated `gfx1100` cycle table captures RDNA 3 branch/memory/math trade-offs that uniform instruction counting misses.
3. **Backend Scheduler Interaction (`LUD-bs32`)**:
   - `Ours_cycles` produces strictly cleaner ISA (`2580` insts, `124` `v_cndmask`, `46` VGPRs) than `DARM` (`2824` insts, `280` `v_cndmask`, `96` VGPRs), yet LLVM's `GCNScheduler` restricts load overlapping (`vmcnt(0)` in `phase0`, 263 `lgkmcnt(0)` in `phase1`) to preserve a 48-VGPR tier on an LDS-bound (12 KB/WG) kernel lacking `__launch_bounds__`.
4. **DARM Soundness Verification on `MS-bs32/64/128/256`**:
   - Upstream CGO'22 DARM crashes the LLVM 22 verifier on all four `MS` configs because it lacks a `DT->dominates(DivBB, Entry)` guard. Adding that dominance guard in an isolated follow-up test allowed DARM to pass verification, yielding `0.9822× / 0.9549× / 0.9559× / 0.9573×` vs Base (a 1.8%–4.5% slowdown from its unprofitable inner-loop merge), whereas `Ours_cycles` accurately rejected the merge and stayed at `1.0005× / 1.0004× / 1.0000× / 0.9982×` (+1.9% to +4.8% faster than patched DARM).
