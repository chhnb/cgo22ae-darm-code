# DARM-v1.0 (`CFMelder` Divergence-Aware Control-Flow Merging for AMDGPU)

Self-contained release for our AMDGPU (`gfx906`) divergence-aware control-flow merging compiler pass (`llvm/lib/Transforms/CFMelder/`), microbenchmark calibration suite (`calibration/`), FileCheck regression suite (`test_b2b/`), and pure-Bash reproduction harness (`release/`) covering all **39 GPU benchmarks** (Table 1: 26 CGO'22 configurations + Table 2: 13 source-built open-source GPU applications).

See [`release/README.md`](release/README.md) for full details and [`release/THIRD_PARTY_LICENSES.md`](release/THIRD_PARTY_LICENSES.md) for third-party benchmark licensing.

## Quick Start

```sh
# 1. Build opt (auto-fetches and statically links HiGHS 1.10.0) and run FileCheck tests
bash release/build_opt.sh

# 2. (Optional) Build original CGO'22 DARM baseline opt from git history
bash release/build_darm_baseline.sh

# 3. Reproduce all 39 GPU benchmarks (Table 1 + Table 2) on gfx906
bash release/run_all.sh --suite all --out-dir release_out
```
