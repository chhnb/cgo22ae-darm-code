# Occupancy-Aware DDG-CFMelder (AMDGPU / Multi-Arch GPU Control-Flow Melding)

An occupancy-aware, dependence-driven control-flow melding framework built on top of DARM (`CFMelder`, LLVM 12), targeting SIMT divergence reduction on modern GPUs without suffering from Smith-Waterman alignment fragmentation, blind VGPR/occupancy collapse, or rigid 2-way-only merging.

---

## Architecture Overview

Enabled via a single pass invocation (`opt -cfmelder -cfmelder-b2b-mode=ddg`), the pipeline combines four general, target-aware compiler components:

1. **DDG Co-Scheduling & 3-State CodeGen** (`llvm/lib/Transforms/CFMelder/DDGB2BMelder.{h,cpp}`)
   - Alias-aware Data Dependence Graph (DDG) with backward **Seed-and-Grow** chain discovery and **Dual Ready-Queue Co-Scheduling**.
   - Strict separation between **economic eligibility** (`ImmediateNet > 0` or profitable `PreferredPairs` chain) and **scheduling priority** (translation-invariant frontier distance + register-pressure-aware frontier drain), keeping `-darm-ready-window` (default `64`) purely an $O(N \cdot W)$ compile-time bound.
   - 3-state emission (`SHARED` merged/speculated vs `BRANCH_L/R` isolated side-effect/expensive ops) with automatic commutative operand swapping and symmetric pair benefit `min(Ben(L), Ben(R))`.
2. **Target-Aware GPU Occupancy & Plan-then-Commit Cost Model** (`DDGB2BMelder.{h,cpp}`, `RegionMelder.cpp`)
   - Infers `GPUOccupancyProfile` automatically from `TargetTriple`, `target-cpu`, and `target-features`:
     - AMD GCN / CDNA1 (`gfx8xx`, `gfx900`–`gfx908`): 256 VGPRs/SIMD, 4-VGPR granularity, up to 10/8 waves
     - AMD CDNA2 / CDNA3 (`gfx90a`, `gfx94x`): 512 unified VGPRs/SIMD, 8-VGPR granularity, up to 8 waves
     - AMD RDNA1 / RDNA2 / RDNA3 (`gfx10xx`, `gfx11xx`): 1024 / 1536 VGPRs/SIMD (Wave32) or 512 / 768 (Wave64), up to 16–20 waves
     - NVIDIA NVPTX (`sm_70`, `sm_80`, `sm_90`): 512 warp-regs/scheduler, 8-reg granularity, up to 16 warps
   - Evaluates exact `DivBenefit - SelectCost - SplitCostDelta - SpecCost - RegPressureCost` **before** mutating IR (Plan-then-Commit) across B2B, R2R, B2R, and Multi-Way transforms, plus cold-path protection in hot-loop kernels.
3. **Cost-Guided Multi-Way Melder** (`llvm/lib/Transforms/CFMelder/MultiWayMelder.{h,cpp}`)
   - Handles $N$-way `switch` statements, `if / else-if / else` ladders, multi-block region arms, and opaque-tail else-if patterns.
   - Default `-cfmelder-multiway-mode=auto` runs round-by-round **Maximum-Weight Matching with Early Stop**, automatically choosing the best merge order (strictly outperforming fixed `chain` and `balanced` schedules).
4. **Pure Diamond & Boundary-Ladder Flattening** (`DDGB2BMelder::flattenPureDivergentDiamonds`)
   - Bottom-up fixed-point branchless flattening of pure side-effect-free divergent diamonds and nested boundary ladders (eliminating EXEC-mask overhead while guarding hot-loop occupancy).

---

## Building

```bash
# Configure and build LLVM 12 opt + clang (Ninja)
cmake -S llvm -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DLLVM_TARGETS_TO_BUILD="AMDGPU;X86" -DLLVM_ENABLE_PROJECTS="clang"
ninja -C build opt clang
```

---

## Usage & Key Flags

```bash
# Default occupancy-aware DDG melding (recommended; zero per-kernel tuning)
./build/bin/opt -S -cfmelder -cfmelder-b2b-mode=ddg input.ll -o output.ll
```

| Flag | Default | Purpose |
|---|---:|---|
| `-cfmelder-b2b-mode={sw,ddg}` | `sw` | Select original DARM Smith-Waterman (`sw`) or DDG co-scheduler (`ddg`) |
| `-cfmelder-multiway-mode={off,chain,balanced,auto}` | `auto` | Multi-way ($N \ge 3$) merge order strategy in `ddg` mode |
| `-darm-enable-occupancy-cost` | `true` | Target-aware live-in VGPR + occupancy-tier cliff penalty |
| `-darm-protect-hot-loop-cold-path` | `true` | Guard `LoopDepth==0` merges from hurting hot-loop occupancy |
| `-darm-enable-pure-diamond-flatten` | `true` | Bottom-up branchless flattening of pure divergent diamonds/ladders |
| `-darm-ready-window` | `64` | $O(N \cdot W)$ compile-time sliding ready-window bound on large blocks |
| `-darm-dump-b2b-plan` | `false` | Print detailed 3-state B2B plans and GPU NetGain breakdowns |

---

## Verified Results on AMD Radeon VII (`gfx906`, ROCm `6.3.3`)

All numbers measured with **100% default flags** (`-cfmelder -cfmelder-b2b-mode=ddg`), interleaved GPU rounds, and strict correctness checks:

| Suite | Benchmark | `Base` | `DARM-SW` (CGO'22) | **DDG-Ours** | Notes |
|---|---|---:|---:|---:|---|
| **Production CFD** | `hydro-cal` (2D SWE Osher) | `1.000×` | N/A | **`1.295×` Flux** / `1.189×` 1-Day | Beats manual OSHER+DP2 (`1.260×`); `0 / 2,486,872` `-fp-contract=off` diffs |
| **Vision** | `CED` (4K Canny NMS) | `1.000×` | `1.128×` | **`1.237×`** | `+9.7%` vs SW; EXEC `50 → 19`, `BitDiff=0` |
| **OSS Scientific** | `quantlib_ivol` (Black-76) | `1.000×` | `1.134×` | **`1.213×`** | `+7.0%` vs SW; VGPR `60 → 54`, `err=0` |
| **OSS Scientific** | `cholla_exact` (Godunov) | `1.000×` | `1.108×` | **`1.145×`** | `+3.3%` vs SW; VGPR `127 → 112`, ISA `-20%` |
| **OSS Scientific** | `cholla_hlld` (6-wave MHD) | `1.000×` | `0.837×` | **`1.095×`** | **`+30.8%` vs SW** (avoids SW VMEM/EXEC bloat) |
| **OSS Scientific** | `opencv_hsv_lab` (6-sector) | `1.000×` | `1.048×` | **`1.059×`** | EXEC `39 → 16`, `err=0` |
| **OSS Scientific** | `athena_hlld` / `su2_ausm_up` / `rsbench_faddeeva` | `1.000×` | `0.993–1.000×` | **`0.993–1.000×`** | Zero regression on all 3 |
| **CGO'22 Fig.7** | **25-Config Sweep GeoMean** (`BIT`, `PCM`, `DCT`, `MS`, `LUD`, `SRAD`, `NQU`) | `1.000×` | `1.090×` | **`1.105×`** | `PCM-32` **`1.450×`**, `SRAD-16` **`1.152×`** (`+21.4%` vs SW) |

---

## One-Click Reproduction

```bash
# 1. Run IR & CodeGen unit invariant suite (26 tests)
./scripts/reproduce_all.sh --suite unit

# 2. Run 7 self-contained open-source scientific GPU kernels (benchmarks_oss/)
./scripts/reproduce_all.sh --suite oss --rounds 15

# 3. Run full available suites (unit + oss + ced + hydro_cal strict + fig7)
./scripts/reproduce_all.sh --suite all --rounds 15 --verify-strict

# 4. Run full 25-config CGO'22 Fig.7 sweep (~18 min)
./scripts/reproduce_all.sh --suite fig7_full

# 5. Generate PNG charts from JSON results
python3 scripts/plot_results.py \
  --summary /tmp/ddg_cfmelder_repro/results_summary.json \
  --fig7 /tmp/darm_fig7_results.json \
  --out-dir /tmp/ddg_cfmelder_repro/plots
```
