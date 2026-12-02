# Frozen State — `v3.0-unified-pipeline`

**Branch:** `refactor/unified-pipeline` · **Tag:** `v3.0-unified-pipeline` · **Baseline preserved untouched:** `release/lagrangian-stage1` (`v2.0-lagrangian-stage1`, `443bbf7bf`)  
**Policy:** Pure architectural unification, solver integration, and deterministic hardening. **Zero cost-model formulas or constant values were altered** relative to `exp/full-ilp`.

---

## 1. Unified Main Path & Default Flags

```
Region Layer (CFMelder.cpp)         : Principled 3-option (a/b/c) sandbox-evaluated TreeDP
  -> Block-Pair Layer (DDGB2BMelder): Built-in HiGHS C++ 2-way guard-segment MILP (FullILPSolver.cpp)
                                      with exact A1-A4 + TOPO carryover + Z1* valid inequality;
                                      deterministic LP-iter & per-function budgets -> LagFlow fallback
  -> Codegen Layer (DDGB2BMelder)   : Direct emission from ILP (u, v, o, g, h) plan +
                                      intra-layer low-VGPR scheduling + pure-diamond flattening
```

| Flag / Build Option | Default | Role |
|---|---|---|
| CMake `-DDARM_WITH_HIGHS` | `ON` (auto-`OFF` if HiGHS absent) | Links HiGHS C++ API (`libhighs`, tested with `1.16.0`); cleanly falls back to LagFlow when `OFF` |
| `-cfmelder -cfmelder-b2b-mode=ddg -darm-region-tree-dp` | Main path invocation | Enables unified DDG block-pair melding + 3-option TreeDP |
| `-darm-use-builtin-ilp` | `true` | Built-in HiGHS 2-way MILP on main path (`false` = LagFlow-only baseline) |
| `-darm-ilp-max-lp-iters` | `120000` | Primary machine-independent per-block LP simplex-iteration budget, scaled inversely with `NL+NR`: `clamp(120000 * 100 / max(100, NL+NR), 8000, 120000)` via HiGHS interrupt callbacks |
| `-darm-ilp-fn-max-lp-iters` | `400000` | Deterministic per-function cumulative LP-iteration cap (excess blocks fall back to LagFlow) |
| `-darm-ilp-max-nodes` | `2000` | Secondary deterministic MIP node cap per block |
| `-darm-ilp-max-cands` | `25000` | Max pair/candidate size (`|P|` and `|C|`) for MILP (larger blocks use CSR LagFlow) |
| `-darm-ilp-time-limit` | `60.0` (s) | Wall-clock safety net only (logged whenever hit; **0 / 448** triggers across 33 configs) |
| `-darm-ilp-audit` / `-darm-audit-ddg` | `false` | Per-block `ILP_SOLVE` (Certified/Gap/iters/ms/`tl_ratio`) and B3 emission audit logs |

Cost constants live in a single centralized struct [DARMCostModel.h](llvm/lib/Transforms/CFMelder/DARMCostModel.h); Stage-1 instance construction and LagFlow live in a single header [LagrangianFlowMatcher.h](llvm/lib/Transforms/CFMelder/LagrangianFlowMatcher.h) shared by `opt` and [experiments/lag_offline_verify.cpp](experiments/lag_offline_verify.cpp).

---

## 2. Real-GPU Verification Summary (`z390`, AMD Radeon VII `gfx906`, ROCm 6.3.4)

Measured with single-process warmup + interleaved rounds (OSS & `lud_bs8`: 19 rounds; other Fig.7: 11 rounds). Verdict rule: `|Δ| > 0.5%`, 10,000-resample Bootstrap 95% CI excluding `1.0`, and exact two-sided Wilcoxon signed-rank `p < 0.05`. Correctness: **100% PASS** on all configs.

| Config | VGPR (`LG -> Main`) | `New_Main / New_LG` (95% CI, exact `p`) | `New_Main / Off_FT` | Primary Attribution |
|---|---:|---|---|---|
| `rsbench_faddeeva` | `52 -> 126` | **`1.0689x`** `[1.0683, 1.0690]`, `p=4e-6` (**FASTER, +6.89%**) | `1.0045x` (NOISE; `0.0948` vs `0.0953 ms`) | **Stage-1 exact solve** (LagFlow abandoned `365×37`; ILP finds `obj=165.0`, `H=2`) |
| `athena_hlld` | `153 -> 153` | **`1.0192x`** `[1.0188, 1.0199]`, `p=4e-6` (**FASTER, +1.92%**) | `1.0006x` (NOISE) | **TreeDP** (`LT/LG = 1.0186x`, identical under ILP and LagFlow) |
| `pcm_bs64` | `31 -> 32` | **`1.0069x`** `[1.0069, 1.0070]`, `p=0.0010` (**FASTER, +0.69%**) | `1.0000x` (NOISE) | **Stage-1 exact solve / matching** (vs fixed `New_LG` baseline) |
| `pcm_bs32` | `31 -> 32` | **`0.9889x`** `[0.9889, 0.9890]`, `p=0.0010` (**SLOWER, −1.11%**) | `1.0000x` (NOISE) | **Stage-1 VGPR blindness** (aggressive merge inflates VGPR `31 -> 32` with no Stage-1 VGPR term; see `KNOWN_ISSUES.md` #3) |
| `lud_bs8` | `45 -> 70` | `1.0018x` `[1.0002, 1.0045]`, `p=0.0181` (**NOISE**, `<0.5%`) | `0.9995x` (NOISE) | **2-way modeling** reduces branch segments `10 -> 8`, but VGPR rise (`45 -> 70`) offsets wall-clock gain |
| `lud_bs16` | `158 -> 186` | `0.9955x` `[0.9801, 1.0224]`, `p=0.765` (NOISE) | `1.0025x` (NOISE) | Alternate equal-objective optimal matching (`+28` VGPR, same wave tier) |
| `lud_bs32` | `102 -> 99` | `1.0017x` `[0.9923, 1.0168]`, `p=0.465` (NOISE) | `1.0016x` (NOISE) | Alternate equal-objective matching (`if.then138` Certified, `for.inc95`/`if.then` LagFlow) |
| `cholla_exact` | `125 -> 125` | `0.9996x` `[0.9995, 0.9996]` (NOISE) | `0.9992x` (NOISE) | `if.then24.i` Certified `Optimal+TOPO` (`69.0`, `H=3`); neutral runtime |
| `cholla_hlld` | `132 -> 132` | `0.9974x` `[0.9966, 0.9985]` (NOISE) | `0.9975x` (NOISE) | Alternate equal-objective optimal matching; neutral runtime |

*(Earlier 2×2 TreeDP evaluation on the remaining 24 configs confirmed `quantlib_ivol`, `pcm_bs128`, `pcm_bs256`, `hydro_cal`, `srad`, `nqu`, `bit`, `dct`, `ms`, `opencv_hsv_lab`, `su2_ausm_up` have zero regressions under 3-option TreeDP.)*

---

## 3. Compile Time, Certification & Verification Matrix (All 33 Configs)

| Metric | Frozen `v3.0-unified-pipeline` Result |
|---|---|
| Unit tests (`test_b2b/*.ll`, 3 modes) | **26 / 26 PASS** |
| `opt -verify` + B3 ILP emission audit | **33 / 33 PASS**, **899 emits, 0 errors** (`H_mis=0, seg_mis=0, net_mis=0`) |
| Unique ILP blocks & Certified rate | **435 / 448 Certified (97.10%)**, 11 LagFlow fallbacks, **0 wall-clock trips** (`max tl_ratio = 0.3225`) |
| Objective parity vs offline `b1_plans_full` | **437 / 437 (100.0%)** exact integer-objective match, **0 degraded** |
| Reproducibility (single-threaded, `random_seed=0`) | **33 / 33 × 5 sequential runs = 0 diffs** + **8-way concurrent burst (41 runs) = 0 diffs** |
| **Total 33-config compile time (solo)** | **Built-in ILP: `86.43 s`** vs **LagFlow-only: `46.37 s`** (after CSR LagFlow setup optimization: `lud_bs32` dropped from `220.99s -> 14.88s` ILP / `432.91s -> 20.47s` LagFlow) |

Key per-config solo compile times (Built-in ILP / LagFlow-only): `rsbench_faddeeva` `19.42s / 0.18s`, `lud_bs32` `14.88s / 20.47s`, `lud_bs8` `14.88s / 0.35s`, `hydro_cal` `9.43s / 3.12s`, `lud_bs16` `8.89s / 0.86s`, `pcm_bs128` `8.63s / 16.20s`, `cholla_exact` `5.27s / 0.03s`, `pcm_bs256` `1.96s / 3.39s`, all other 25 configs `<= 0.75s` each (`3.07s` combined).

---

## 4. Next-Stage Input (`KNOWN_ISSUES.md`)

All six unfixed cross-layer scoring discrepancies (B2R double-charged splits, Stage-1 $\alpha_{\text{spec}}=0$ vs Stage-2 `0.25`, Stage-1 VGPR/occupancy omission driving `pcm_bs32`'s `−1.11%`, external exit-PHI selects, NVPTX surcharge asymmetry, loop-depth weighting), the full hardcoded-constant inventory, and the four underlying pointer-order container root causes of PHI nondeterminism are cataloged with exact file/line references in **[KNOWN_ISSUES.md](KNOWN_ISSUES.md)**.

---

## 5. One-Click Reproduction

```bash
# 1. Build opt (DARM_WITH_HIGHS=ON) and run all 26 unit tests across 3 modes
./experiments/reproduce_v3.sh --unit

# 2. Run unified main path on a single IR with ILP/B3 audit + 2x byte-exact determinism check
./experiments/reproduce_v3.sh --ir test_b2b/test_01_simple.ll

# 3. Run full benchmark IR directory (opt -verify, B3 audit, Certified %, 5x determinism)
./experiments/reproduce_v3.sh --bench-dir /path/to/bench_ir
```
