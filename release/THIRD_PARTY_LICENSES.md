# Third-Party Benchmark Licenses

The compiler pass implementation (`llvm/lib/Transforms/CFMelder/`) and test suite are licensed under **Apache-2.0 with LLVM Exception** (consistent with upstream LLVM).

Benchmark sources under `release/benchmarks/` are third-party evaluation workloads compiled separately into standalone GPU kernels/executables and are **not** linked into the compiler binary. Their respective upstream licenses apply:

| Benchmark | Directory | Upstream Project | License |
| --- | --- | --- | --- |
| Table 1 (8 CGO'22 apps) | `benchmarks/cgo22/` | CGO'22 DARM Artifact / Rodinia / AMD SDK | Upstream / MIT / BSD |
| TPACF | `benchmarks/tpacf/` | HeCBench `tpacf-hip` (Parboil) | University of Illinois Open Source License |
| vLLM_quant | `benchmarks/vllm_quant/` | `vllm-project/vllm` (`nvfp4_kv_cache_kernels.cu`) | Apache-2.0 |
| cholla_exact | `benchmarks/cholla_exact/` | `cholla-hydro/cholla` | MIT |
| rsbench_faddeeva | `benchmarks/rsbench_faddeeva/` | HeCBench `rsbench-hip` (ANL RSBench) | MIT |
| HLLD | `benchmarks/hlld/` | `cholla-hydro/cholla` (`hlld_cuda.cu`) | MIT |
| CED-NMS | `benchmarks/ced_nms/` | HeCBench `ced-hip` (Chai) | UIUC / NCSA |
| TIGRE_Siddon | `benchmarks/tigre_siddon/` | `CERN/TIGRE` (`Siddon_projection.cu`) | BSD-3-Clause |
| clink | `benchmarks/clink/` | HeCBench `clink-hip` | MIT / BSD |
| XSBench | `benchmarks/xsbench/` | ANL XSBench | MIT |
| Quicksort | `benchmarks/quicksort/` | HeCBench `quicksort-hip` | MIT / BSD |
| HiPIMS_NSWEs2nd | `benchmarks/hipims_nswes2nd/` | `HEMLab/HiPIMS-CUDA` (`cuAdvectionNSWEs2ndCartesianKernel`) | **GPL-3.0-only** |
| BGFlood_ButtingerY / X_f64 | `benchmarks/bgflood_buttinger/` | `CyprienBosserelle/BG_Flood` (`UpdateButtingerX/YGPU`) | **GPL-3.0-only** |

> **Note on GPL-3.0 benchmarks**: `benchmarks/hipims_nswes2nd/` and `benchmarks/bgflood_buttinger/` are redistributed solely as standalone third-party evaluation benchmarks under GPL-3.0, strictly separated from the compiler core.
