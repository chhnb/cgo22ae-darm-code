# FROZEN_STATE_v5 — DARM-DDG v5.0-final

**Branch:** `exp/v5-core`  
**Tag:** `v5.0-final`  
**Base Release (untouched):** `release/v4.3-clean` (`f870ecbf3`) / `v4.3-final`  
**Frozen Companion Branch (untouched):** `repro/v5-greedy-sw` (`30ec0d7107ae29983a01117cbec917a563834e1e`, c16 — preserves `v5_greedy` ablation and in-tree SW mode)  
**Upstream DARM Baseline (untouched):** `e9bc05403`  
**Codebase Metrics (`llvm/lib/Transforms/CFMelder` + header):** 24 files, **19,300 LOC**, **27 `cl::opt` definitions** (30 occurrences including 3 `extern` declarations)

> **Note:** `FROZEN_STATE.md` (v4.3) is preserved untouched. This document is the authoritative frozen specification and final paper-number record for **v5.0-final**.

---

## 1. Method Summary (v5.0-final)

DARM-DDG v5 is a simplified, fully deterministic, self-contained AMDGPU control-flow melding pass (`-cfmelder`) targeting `gfx906` (Radeon VII):

1. **Pre-Canonicalization:** Built-in LLVM SSA canonicalization (`SROA -> EarlyCSE -> NewGVN -> InstCombine`, controlled by `-darm-pre-canonicalize`, default `true`) eliminates superficial IR asymmetries before melding.
2. **Static Execution Frequency (`p = 1.0`) & Empirical Cycle Cost Model:**
   - All profile-guided optimization (PGO), external `llc` occupancy probing, and `SpillChecker` feasibility sandboxes from v4.3 are removed.
   - The default cost mode (`-darm-cost-mode=cycles`) prices instructions, selects ($\sigma$), and divergent branch splits ($\kappa_1, \kappa_2$) in empirical `gfx906` SIMD cycles/wave64 at fixed model occupancy $O = 2.0$ waves/SIMD (`-darm-model-occupancy=2.0`) and default `L2` global load tier (`-darm-global-load-tier=l2`). Non-`gfx906` targets in `cycles` mode fail fast via `report_fatal_error`.
   - Every layer (Stage-1 ILP, Stage-2 B2B, Region B2B/R2R/B2R, Multi-way) shares the single canonical objective `DARMCostModel::evaluate`:
     $$\text{NetGain} = \text{MergedBenefit} - \text{SpecCost} - \text{SelectCost} - \text{GuardSegmentCost} - \text{FlipXorCost} + \text{EliminatedBranchCredit}$$
3. **Three-Layer Optimization Pipeline:**
   - **Stage-1 (B2B Dataflow Matching & Guard Placement):** Deterministic built-in HiGHS 2-way ILP (`FullILPSolver`, bounded exclusively by deterministic LP simplex iteration budgets and MIP node limits — zero wall-clock branching; 600s hard safety timeout fails fast via `report_fatal_error`), with automatic deterministic fallback to `LagrangianFlowMatcher` (`LagFlow`) when a block exceeds candidate or LP-iteration budgets.
   - **Stage-2 (B2B Scheduling & Branch Coalescing):** Uses the ILP-direct schedule when available, or constructs a dependency-legal schedule with branch coalescing and all-speculative diamond competition on LagFlow fallbacks.
   - **Region & Multi-Way Layer:** Bottom-up `RegionGroupingDP` (TreeDP) over post-dominator region trees, exact B2R match-block and R2R branch-flip enumeration (`<= 6` flippable branches exhaustive, else budget 64), and multi-way (`N >= 3` switch / `else-if` chains) interval DP + unified `MultiWayPredSynthesizer` (`-cfmelder-multiway-mode=auto|off`).
4. **Determinism:** All pass-level mutable caches and ILP budgets live in per-`runImpl` `CFMelderPassState` (zero mutable pass-level globals). Verified 100% byte-identical across 5× sequential + 5× 8-way parallel runs and under 8-way + 4-CPU-burner stress.

---

## 2. Constants & ILP Fallback Audit

All decision-affecting constants, their exact `file:line` locations, provenance classification (`实测` / `有依据的选定` / `历史调参沿用`), `×0.5 / ×2.0` sensitivity across all 41 inputs, and the complete `cl::opt` inventory are documented in [`experiments/v5_core/CONSTANTS.md`](experiments/v5_core/CONSTANTS.md).

### Stage-1 ILP vs LagFlow Fallback Breakdown (`v5_main`, all 41 inputs: 32 dev + 9 OOD)

| Category | Count | Share of Non-Empty Stage-1 | Affected Inputs |
|---|---:|---:|---|
| Total committed B2B `planBlockPair` calls | 1,509 | — | 40/41 (`su2_ausm_up` has 0) |
| Empty-side (`NL == 0` or `NR == 0`, no Stage-1 solve) | 363 | — | — |
| Non-empty Stage-1 ILP calls (`NL > 0 && NR > 0`) | **1,146** | **100.00%** | 40/41 |
| └─ **ILP-direct (`fallback_lag=0`)** | **1,117** | **97.47%** | 39/41 |
| &nbsp;&nbsp;&nbsp;&nbsp;├─ Certified globally optimal (`certified=1`, gap ≤ 1e-6) | 1,115 | 97.29% | 39/41 |
| &nbsp;&nbsp;&nbsp;&nbsp;└─ Valid MIP incumbent at `mip_max_nodes=2000` (`certified=0`) | 2 | 0.17% | `lud_bs8` (1), `rsbench_faddeeva` (1) |
| └─ **LagFlow fallback (`fallback_lag=1`)** | **29** | **2.53%** | **6/41** |
| &nbsp;&nbsp;&nbsp;&nbsp;├─ `fn_budget` (`-darm-ilp-fn-max-lp-iters=400000`) | 16 | 1.40% | `OOD_MapAiry` (16) |
| &nbsp;&nbsp;&nbsp;&nbsp;├─ `max_cands` (`-darm-ilp-max-cands=25000`) | 10 | 0.87% | `lud_bs16` (1), `lud_bs32` (1), `lud_bs64` (2), `pcm_bs128` (3), `pcm_bs256` (3) |
| &nbsp;&nbsp;&nbsp;&nbsp;├─ `lp_iters` (`-darm-ilp-max-lp-iters=120000`, scaled) | 3 | 0.26% | `OOD_Landau` (1), `OOD_MapAiry` (1), `lud_bs16` (1) |
| &nbsp;&nbsp;&nbsp;&nbsp;├─ `mip_max_nodes` without incumbent | 0 | 0.00% | — |
| &nbsp;&nbsp;&nbsp;&nbsp;└─ `time_limit` (`600s` hard safety cap) | 0 | 0.00% | — |

---

## 3. Evaluation Protocol & Final F3 Paper Numbers

### Hardware, Toolchain & Clock Status
- **GPU Host (`z390`):** AMD Radeon VII (`gfx906`), Linux `6.12.118+deb13-amd64`, ROCm 6.3.4 (`AMD LLVM version 18.0.0git`).
- **GPU Clock Status:** `rocm-smi --showclocks --showperflevel` recorded before and after F3: `Performance Level: auto` (idle `sclk` level 1 = `808 MHz`, `mclk` level 0 = `350 MHz`, `fclk` `1225 MHz`). Clock locking via `/sys/class/drm/card0/device/power_dpm_force_performance_level` requires `root` (`0644 root:root`, no passwordless `sudo`); measurements were therefore collected under `auto` with strict in-round interleaving and cyclic order rotation to mitigate thermal/DPM drift.
- **Protocol (identical to `FROZEN_STATE.md` §4):**
  - All 12 variants interleaved in the **same round** (`19` rounds, cyclic execution-order rotation per round).
  - Exact `.hsaco` / assembly SHA-256 deduplication per config/workload so identical binaries share the exact same timing samples (ratio = `1.0000x` by construction).
  - OOD workloads: `3` warmups + `15` timed repeats per round (round median), with full output oracle verification on every run.
  - Statistical verdict: paired ratio median (`Base_c / Variant`), `±0.5%` deadband, 95% bootstrap CI (2,000 resamples, seed 42): `FASTER` if `CI_lo > 1.005`, `SLOWER` if `CI_hi < 0.995`, else `NOISE`.
- **Raw Data Files:**
  - Dev 32 configs × 12 variants: [`experiments/v5_core/z390_eval_f3_dev_12var.json`](experiments/v5_core/z390_eval_f3_dev_12var.json)
  - OOD 16 workloads × 12 variants: [`experiments/v5_core/z390_eval_f3_ood_12var.json`](experiments/v5_core/z390_eval_f3_ood_12var.json)
  - Dev 32 configs 1-core serial compile times: [`experiments/v5_core/f3_dev_compile_times.json`](experiments/v5_core/f3_dev_compile_times.json)

### Final 12-Variant Summary (Dev 32 Configs / 14 Kernels & OOD 16 / 15 Workloads)

| Variant | Ref / Flags | Dev 32-cfg GM | Dev 14-kern GM | Dev vs Base (F/N/S) | Dev `v5_main / var` GM (F/N/S) | OOD 16-wkld GM | OOD 15-wkld (excl. SRAD2) | OOD vs Base (F/N/S) |
|---|---|---:|---:|:---:|---:|---:|---:|:---:|
| `Base_c` | Pre-canon baseline | 1.0000x | 1.0000x | 0/32/0 | 1.1202x (23/8/1) | 1.0000x | 1.0000x | 0/16/0 |
| `DARM_orig_c` | `e9bc05403` (`-cfmelder`) | 1.0631x | 1.0379x | 21/7/4 | 1.0538x (13/15/4) | 0.9064x* (n=13) | 0.9026x* (n=12) | 3/4/6* |
| `v43_static` | `v4.3-final` (`cycles`, no PGO) | 1.1148x | 1.0961x | 22/8/2 | 1.0042x (3/29/0) | 1.1042x | 1.1186x | 10/1/5 |
| **`v5_main`** | **`v5.0-final` (`-cfmelder`)** | **1.1202x** | **1.1022x** | **23/8/1** | **1.0000x (0/32/0)** | **1.1061x** | **1.1206x** | **9/3/4** |
| `v5_insts` | `-darm-cost-mode=insts` | 1.1092x | 1.0942x | 23/8/1 | 1.0097x (4/26/2) | 1.0826x | 1.0952x | 9/3/4 |
| `v5_lagflow` | `-darm-use-builtin-ilp=false` | 1.1196x | 1.1009x | 23/8/1 | 1.0009x (1/31/0) | 1.1467x | 1.1646x | 9/3/4 |
| `v5_nomultiway` | `-cfmelder-multiway-mode=off` | 1.1051x | 1.0881x | 19/8/5 | 1.0132x (6/26/0) | 1.1027x | 1.1169x | 9/3/4 |
| `v5_greedy` | `repro/v5-greedy-sw` (`tree-dp=false`) | 1.1221x | 1.1044x | 24/6/2 | 0.9981x (6/24/2) | 1.2564x | 1.2104x | 11/2/3 |
| `v5_occ1` | `-darm-model-occupancy=1` | 1.1223x | 1.1055x | 24/6/2 | 0.9977x (6/25/1) | 1.1695x | 1.1206x | 10/3/3 |
| `v5_occ4` | `-darm-model-occupancy=4` | 1.1179x | 1.0975x | 24/6/2 | 1.0014x (2/30/0) | 1.1088x | 1.1235x | 11/1/4 |
| `v5_tier_l1` | `-darm-global-load-tier=l1` | 1.1203x | 1.1023x | 23/8/1 | 0.9999x (0/32/0) | 1.1061x | 1.1206x | 9/3/4 |
| `v5_tier_hbm` | `-darm-global-load-tier=hbm` | 1.1203x | 1.1022x | 23/8/1 | 1.0000x (0/32/0) | 1.1061x | 1.1206x | 9/3/4 |

\* `DARM_orig_c` hangs/times out (>900s on `vLLM`, >15s infinite loop on `CED-NMS`) on 2 of 9 OOD kernels (3 of 16 OOD workloads); its OOD geomean is over the 13 completed workloads (12 excl. `SRAD-Stage2`). All other 11 variants complete 100% of dev (32/32) and OOD (16/16) workloads.

### Compile Time (32 Dev Configs, 1-Core Serial on Apple Silicon Mac)
- **`v5_main` total:** **193.48 s**
- **`v43_static` total:** **388.40 s**
- **Speedup:** **2.01× faster** (e.g., `pcm_bs128`: `173.42 s -> 15.29 s`, **11.3× faster**; `pcm_bs256`: `36.73 s -> 1.76 s`, **20.9× faster**, due to removing `SpillChecker` and `BaselineOccupancy` `llc` invocations).

---

## 4. Known Limitations

1. **Coherent / 0%-Divergence Inputs (Static `p = 1.0` Assumption):** Without runtime divergence profiles, v5 assumes all non-uniform branches diverge (`p = 1.0`). When an input exhibits 0% or near-0% warp divergence, melding adds select/predicate overhead without saving serialized execution:
   - `Boost-Landau (65K coherent)` (0.0% warp divergence): `v5_main = 0.8295x` (`Base_c` executes only one branch per warp).
   - `Boost-SasPoint5 (65K coherent)` (0.0% divergence) & `(65K unif01)` (0.19% divergence): `v5_main = 0.5467x` and `0.8493x`.
2. **Unmerged-IR Cost Evaluation (No Backend Scheduling / Register-Allocation Feedback):** Cost terms are evaluated on IR before backend instruction scheduling and register allocation. On `srad_bs16` (sole dev regression, `0.9779x`) and on OOD `MapAiry`/`TPACF` (where `v5_greedy` achieves `2.90x`/`3.00x` vs `v5_main` `1.46x`/`1.88x`), backend register allocation and instruction-level parallelism create gaps between the IR cycle proxy and hardware latency.
3. **Deterministic ILP Budgets:** 29/1,146 (2.53%) non-empty Stage-1 B2B calls on 6/41 large inputs hit `fn_budget` (16), `max_cands` (10), or `lp_iters` (3) and fall back deterministically to `LagFlow`.
4. **Target Scope (`gfx906` Calibration):** Empirical cycle tables in `DARMCostModel.cpp` are calibrated for `gfx906`. Other targets must use `-darm-cost-mode=insts` (`cycles` mode intentionally aborts via `report_fatal_error`).
5. **Unpinned GPU Clocks (`auto` DPM) & Micro-Kernel Variance:** Because `z390` lacks root clock-locking access, ultra-short kernels such as `SRAD-Stage2` (~15 µs) exhibit bimodal DPM clock sensitivity (hence OOD geomean is always reported both with and without `SRAD-Stage2`).

---

## 5. Exact Reproduction Commands

### 5.1 Build, Unit Tests (78/78), All Paper IRs & Determinism (One Command)
```bash
git clone -b exp/v5-core git@github.com:chhnb/cgo22ae-darm-code.git
cd cgo22ae-darm-code
git checkout v5.0-final

# Full reproduction: builds HEAD (v5) + all frozen refs (darm_orig, v2, v3, v40c, v42d, v43, v5_greedy),
# runs 78 unit tests, emits & verifies all comparison IRs, and checks 5x seq + 5x 8-way determinism:
./scripts/reproduce_paper.sh --all --ir-dir <path-to-32-Base.ll-dir> --jobs 8

# Inspect frozen git refs & variant mapping:
python3 scripts/reproduce_paper.py --list-versions
```

### 5.2 Individual Verification Commands
```bash
# 78 unit tests (26 test_b2b/*.ll x 3 modes + non-gfx906 fatal-error guard)
python3 scripts/reproduce_paper.py --unit

# Determinism check (5x sequential + 5x 8-way parallel)
python3 scripts/reproduce_paper.py --check-determinism --ir-dir <path-to-32-Base.ll-dir>

# Emit v5_main IR for a single kernel
./build/bin/opt -S -cfmelder input.ll -o output.ll
./build/bin/opt -verify -disable-output output.ll

# Emit v5_greedy IR (from frozen c16 branch repro/v5-greedy-sw)
opt_v5_greedy -S -cfmelder -cfmelder-b2b-mode=ddg -darm-region-tree-dp=false input.ll -o output.ll
```

### 5.3 GPU Evaluation on `z390` (`gfx906`, ROCm 6.3.4)
```bash
# 32 dev configs x 12 variants (19 interleaved rounds, SHA-256 dedup)
python3 /var/tmp/chh/v5_f3_dev/eval_v42_z390.py \
  --work-dir /var/tmp/chh/v5_f3_dev \
  --inround-refs Base_c,DARM_orig_c,v43_static \
  --variants v5_main,v5_insts,v5_lagflow,v5_nomultiway,v5_greedy,v5_occ1,v5_occ4,v5_tier_l1,v5_tier_hbm \
  --skip-rocprof --jobs 8

# 16 OOD workloads x 12 variants (19 interleaved rounds, SHA-256 dedup, 3 warmup + 15 repeat)
python3 /var/tmp/chh/v5_f3_ood/eval_ood_12var_z390.py
```
