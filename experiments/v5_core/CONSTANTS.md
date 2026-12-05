# DARM-DDG v5.0-final — Complete Constants, Sensitivity, ILP Fallback & Flag Audit

This document audits every decision-affecting constant and `cl::opt` flag in `llvm/lib/Transforms/CFMelder/` at `v5.0-final` (`exp/v5-core`, `606417888`), classifies each constant's provenance (`实测` / `有依据的选定` / `历史调参沿用`), reports `×0.5 / ×2.0` CPU-only sensitivity across all **41 inputs** (32 dev configs + 9 OOD kernels), and breaks down Stage-1 ILP vs LagFlow fallbacks on `v5_main`.

---

## 1. Complete Inventory of Decision-Affecting Constants

### 1.1 Cost Model Constants (`DARMCostModel.{h,cpp}`)

| Name | Value | `file:line` | Role | Source |
|---|---|---|---|---|
| `kOccGrid[6]` | `{1.0, 2.0, 4.0, 6.0, 8.0, 2048.0/240.0}` | `DARMCostModel.cpp:48-50` | Occupancy interpolation grid (waves/SIMD, capped at gfx906 hardware max 8.5333) | 实测 (gfx906 microbench grid) |
| `kBr1DivCycles[6]` | `{40.7, 18.9, 9.7, 7.6, 7.2, 7.2}` | `DARMCostModel.cpp:68` | 1-way divergent branch split cost $\kappa_1$ (cycles/wave64) | 实测 (`cycle_microbench`) |
| `kBr2DivCycles[6]` | `{57.2, 24.9, 11.7, 9.3, 8.3, 8.3}` | `DARMCostModel.cpp:69` | 2-way divergent branch split cost $\kappa_2$ (cycles/wave64) | 实测 (`cycle_microbench`) |
| `kLoadLDS32/64Cycles`, `kAtomicLDS32/64Cycles` | `{63.0..7.3}`, `{63.1..15.3}`, `{63.0..7.3}`, `{67.0..15.3}` | `DARMCostModel.cpp:73-76` | LDS 32b/64b load & atomic cycle tables | 实测 (`cycle_microbench`) |
| `kLoadScratch32Cycles` | `{463.6, 293.9, 163.0, 136.4, 130.0, 130.0}` | `DARMCostModel.cpp:77` | Scratch 32b load cycle table (`SafeRMWLoadPer32bWord`) | 实测 (`cycle_microbench`) |
| `kLoadGL1/GL2/GHBM_32/64Cycles` | L1 `{158.6..20.4}`, L2 `{301.3..36.9}`, HBM `{558.3..69.6}` (32b) + 64b tables | `DARMCostModel.cpp:79-84` | Global/flat load cycle tables across cache tiers | 实测 (`cycle_microbench`) |
| `kAtomicGL2/GHBM_32/64Cycles` | L2 `{298.6..36.8}` / `{317.0..63.6}`, HBM `{558.9..69.7}` | `DARMCostModel.cpp:86-88` | Global atomic cycle tables | 实测 (`cycle_microbench`) |
| `getGFX906CycleWeight` ALU/FP/Div/OCML table | 1-issue VALU `4.0`, 64b VALU `8.0`, FP64 `16.0`, i32/64 div `68.0/139.6`, fdiv `118.0/216.2`, etc. | `DARMCostModel.cpp:398-714` | Empirical per-instruction gfx906 SIMD cycle weights | 实测 (`cycle_microbench`) |
| `SelectSigmaTable` | `I1VarVar=5.0` (cycles: `13.8/4.0=3.45`), `I1VarConst=1.0`, `I1ConstConst=0.0`, `PerDiffering32bWord=1.0`, `PerNonInline32bConstWord=1.0`, `PtrVarConstExtra=1.0` | `DARMCostModel.h:50-79`, `DARMCostModel.cpp:182-186` | Divergent select ($\sigma$) lowering cost | 实测 (`sigma_microbench`) |
| `InstWeightTable` | 50+ measured ISA counts (`IntAlu32=1`, `FPDiv32=11`, `Sqrt64=23`, `PowF64=257`, `GenericCall=10`, etc.) | `DARMCostModel.h:103-191` | Instruction-count mode (`-darm-cost-mode=insts`) weights | 实测 (`w_microbench`, 418 pairs) |
| `CostSelectUnit` / `NonFoldableFlipXorCost` | `4.0` (cycles) / `1.0` (insts) | `DARMCostModel.cpp:108,112,114` | Unit VALU select & non-foldable `s_xor_b64` cost | 实测 (gfx906 4-cycle wave64 VALU) |
| `CostSplit1Way` / `CostSplit2Way` (insts mode) | `4.0` / `7.0` (insts); `SafeRMWLoadPer32bWord=3.0` | `DARMCostModel.cpp:115-117` | Inst-mode branch split & scratch RMW overhead | 实测 (`sigma_microbench`) |
| `OptModelOccupancy` (default $O$) | `2.0` waves/SIMD (clamped to `[1.0, 8.5333]`) | `DARMCostModel.cpp:37,103` | Fixed gfx906 model occupancy replacing runtime `llc` probe | 有依据的选定 (fixed-$O$ experiment in `fixed_occ.md`: $O=2$ eliminates regressions vs $O=1/4$ and removes `llc` probe overhead) |
| `OptGlobalLoadTier` (default) | `"l2"` (`GlobalLoadTier::L2`) | `DARMCostModel.cpp:32` | Default cache tier for global loads/atomics | 有依据的选定 (middle tier; `v5_tier_l1`/`v5_tier_hbm` show 0.00% geomean difference vs `l2`) |
| `MinNetGainThreshold` | `0.0` (strict `Gain > 1e-9`) | `DARMCostModel.cpp:121`, `DARMCostModel.h:268-270` | Minimum profitability threshold to commit a merge (frozen from removed flag before `c1`) | 有依据的选定 (accept iff strictly positive net cycle savings) |
| `EnableBranchCoalescing` | `true` (frozen constant) | `DARMCostModel.h:253` | Always coalesce legally reorderable fragmented branch segments | 有依据的选定 (strictly reduces branch split count) |
| `IdenticalTypesOnly` | `true` | `InstructionMatch.h:15` | Require identical operand/result types for instruction matching | 有依据的选定 (type-safety invariant) |
| `NMerged / MergeMult / SpecLMult / SpecRMult` | `1.0 / 1.0 / 0.0 / 0.0` | `DDGB2BMelder.cpp:2632-2637` | Static uniform execution frequency (`p = 1.0`, no PGO) | 有依据的选定 (static v5-core model) |

### 1.2 Solver, Region, Multi-Way & Structural Constants

| Name | Value | `file:line` | Role | Source |
|---|---|---|---|---|
| `ILPMaxLpIters` (`-darm-ilp-max-lp-iters`) | `120000` (scaled `120000 * 100 / max(100, NL+NR)`) | `DDGB2BMelder.cpp:59`, `FullILPSolver.cpp:1077-1078` | Primary deterministic per-block LP simplex iteration budget | 历史调参沿用 |
| `ILPFnMaxLpIters` (`-darm-ilp-fn-max-lp-iters`) | `400000` | `DDGB2BMelder.cpp:64` | Deterministic per-function cumulative LP iteration budget | 历史调参沿用 |
| `ILPMaxNodes` (`-darm-ilp-max-nodes`) | `2000` | `DDGB2BMelder.cpp:70` | Secondary deterministic HiGHS MIP node limit | 历史调参沿用 |
| `ILPMaxCands` (`-darm-ilp-max-cands`) | `25000` | `DDGB2BMelder.cpp:79` | Max compatible pair count $\|P\|$ before falling back to LagFlow | 历史调参沿用 |
| `ILPTimeLimit` (`-darm-ilp-time-limit`) | `600.0` s (`std::max(600.0, ...)`) | `DDGB2BMelder.cpp:74,1151`, `FullILPSolver.cpp:576` | Hard wall-clock safety cap (`report_fatal_error` on trigger; never branches result) | 有依据的选定 (non-branching fail-safe) |
| `mip_rel_gap` / `mip_abs_gap` | `1e-6` / `1e-6` | `FullILPSolver.cpp:558-559` | HiGHS MIP optimality certification tolerance | 有依据的选定 (numerical precision) |
| `ILPLazyCutMaxIters` | `32` | `FullILPSolver.cpp:863,1618` | Max lazy cycle-elimination cut iterations in 1-way & 2-way ILP | 历史调参沿用 |
| `MaxBranchSplitsPerBlock` ($H_{\max}$) | `16` | `DARMCostModel.cpp:122`, `FullILPSolver.h:45` | Max guarded branch segments per B2B merge | 历史调参沿用 |
| `LocalRegHeadroom` | `std::max(PeakVGPROrig + 12, 16)` | `DDGB2BMelder.cpp:993` | Stage-2 local VGPR headroom target during list scheduling | 历史调参沿用 |
| `OptLagrangianMaxIters` (`-darm-lag-iters`) | `50` | `DARMCostModel.cpp:43` | Max Polyak subgradient iterations in `LagrangianFlowMatcher` | 历史调参沿用 |
| `LagLargeBlockCap` (`EffMaxIters`) | `NumC > 20000 ? min(MaxIters, 10) : MaxIters` | `LagrangianFlowMatcher.h:1238-1239` | Iteration cap for very large LagFlow instances | 历史调参沿用 |
| `LagCycleCutsCap` | `CycleCuts.size() < 8` | `LagrangianFlowMatcher.h:1373` | Max active Lagrangian cycle cuts | 历史调参沿用 |
| `LagPolyakRho` | `1.1` (decay `*= 0.72`, stop `< 0.015`) | `LagrangianFlowMatcher.h:1221,1318,1481` | Polyak subgradient step-size parameter | 历史调参沿用 |
| `MaxDepNWIters` | `16` | `LagrangianFlowMatcher.h:987` | Max dependency-aware Needleman-Wunsch primal polish iterations | 历史调参沿用 |
| `PosPen` | `1e-4 * \|U/NL - V/NR\|` | `LagrangianFlowMatcher.h:1717-1718` | Small positional tie-breaking penalty in LagFlow pair weights | 历史调参沿用 |
| `Dinic SCALE` | `10000000LL` (`1e7`) | `LagrangianFlowMatcher.h:763` | Fixed-point integer capacity scaling for Dinic max-flow | 有依据的选定 (`RoundSlack < 1e-3`) |
| `kMultiWayMaxArms` | `32` | `MultiWayMelder.cpp:44` | Max arms $N$ for multi-way switch / `else-if` pattern recognition | 历史调参沿用 |
| `kMultiWayMaxRegionArmBlocks` | `8` | `MultiWayMelder.cpp:45` | Max basic blocks per single-entry single-exit region arm in multi-way | 历史调参沿用 |
| `IntervalDPMaxArms` (`-darm-interval-dp-max-arms`) | `16` | `MultiWayMelder.cpp:47` | Max arms $n$ for exact `RegionGroupingDP` interval DP (larger falls back to greedy trajectory) | 历史调参沿用 |
| `R2RExhaustiveBudget` | `NumFlippableBranches <= 6` exhaustive; else `Budget = 64` | `RegionAnalyzer.cpp:67,164` | Exact R2R branch-flip enumeration threshold & fallback budget | 历史调参沿用 |
| `MaxCascadeIters` | `std::max(256u, 4u * InitialBBCount)` | `CFMelder.cpp:239` | Hard upper bound on cascade melding iterations per function | 历史调参沿用 |
| Floating-point tie tolerances | `1e-9` (comparisons), `1e-6` (pruning/coalescing) | Multiple files | Numerical tie-breaking tolerances for determinism | 有依据的选定 (IEEE-754 stability) |

---

## 2. CPU-Only Sensitivity Check (`×0.5` and `×2.0`) on All 18 "历史调参沿用" Constants

Every constant classified as **历史调参沿用** above was perturbed to `×0.5` and `×2.0` of its default value on `v5_main` across all **41 inputs** (32 dev configs + 9 OOD kernels), comparing output IR SHA-256 against the default `v5_main` baseline.

| Constant | Base Value | `×0.5` Changed (/41) | `×2.0` Changed (/41) | Changed / Crashed Inputs | Sensitivity |
|---|---|---:|---:|---|---|
| **`LocalRegHeadroom`** | `max(Peak+12, 16)` | **5** | **5** | Both: `lud_bs8`, `lud_bs16`, `lud_bs32`, `lud_bs64`, `rsbench_faddeeva` | **High** |
| **`ILPMaxLpIters`** | `120000` | **4** | **1** | `×0.5`: `OOD_Landau`, `OOD_MapAiry`, `lud_bs8`, `rsbench_faddeeva`; `×2.0`: `rsbench_faddeeva` | **High** |
| **`PosPen`** | `1e-4` | **3** | **3** | Both: `cholla_exact`, `lud_bs8`, `rsbench_faddeeva` | **Medium** |
| **`ILPFnMaxLpIters`** | `400000` | **1** | **2** | `×0.5`: `OOD_Landau`; `×2.0`: `OOD_Landau`, `OOD_MapAiry` | Low-Med |
| **`LagPolyakRho`** | `1.1` | **1** | **2** | `×0.5`: `OOD_MapAiry`; `×2.0`: `OOD_MapAiry`, `cholla_exact` | Low-Med |
| **`IntervalDPMaxArms`** | `16` | **1** | **1** | `×0.5`: `OOD_SasPoint5`; `×2.0`: `OOD_TPACF` | Low |
| **`MaxBranchSplitsPerBlock`** | `16` | **1** | **1** | `×0.5`: `lud_bs16`; `×2.0`: `lud_bs32` | Low |
| **`kMultiWayMaxArms`** | `32` | **0 (1 crash\*)** | **0** | `×0.5` (`16`): **crashes on `OOD_TPACF`** (>16-arm switch); `×2.0`: 0 | **Boundary\*** |
| `ILPLazyCutMaxIters` | `32` | 1 | 0 | `×0.5`: `OOD_MapAiry` | Low |
| `ILPMaxCands` | `25000` | 1 | 0 | `×0.5`: `lud_bs32` | Low |
| `kMultiWayMaxRegionArmBlocks` | `8` | 1 | 0 | `×0.5`: `cholla_exact` | Low |
| `OptLagrangianMaxIters` | `50` | 0 | 1 | `×2.0`: `lud_bs16` | Low |
| `ILPMaxNodes` | `2000` | 0 | 0 | — | Zero |
| `LagCycleCutsCap` | `8` | 0 | 0 | — | Zero |
| `LagLargeBlockCap` | `20000 / 10` | 0 | 0 | — | Zero |
| `MaxCascadeIters` | `max(256, 4N)` | 0 | 0 | Max observed cascade iters across all 41 inputs = `6` | Zero |
| `MaxDepNWIters` | `16` | 0 | 0 | — | Zero |
| `R2RExhaustiveBudget` | `<= 6 / 64` | 0 | 0 | — | Zero |

**Key Takeaways:**
1. **12 of 18** constants change `<= 1` input in each direction (and **6** are strictly `0/41` in both directions), confirming that v5's output is broadly stable against tuning perturbations.
2. **Highest-sensitivity constants:** `LocalRegHeadroom` (`5/41` both ways, affecting the 4 `lud_*` sizes and `rsbench_faddeeva` during Stage-2 local scheduling), `ILPMaxLpIters` (`4/41` on `×0.5` when tighter LP budgets trigger extra LagFlow fallbacks), and `PosPen` (`3/41` tie-breaking in LagFlow warm-starts/fallbacks).
3. **Boundary finding (`kMultiWayMaxArms`):** Halving `kMultiWayMaxArms` from `32` to `16` crashes on `OOD_TPACF` (whose switch exceeds 16 arms), showing that `32` is a necessary structural upper bound for the benchmark suite (while doubling to `64` changes `0/41` inputs).

---

## 3. Stage-1 ILP vs LagFlow Fallback Breakdown (`v5_main`, All 41 Inputs)

Measured via `-cfmelder -darm-ilp-audit -darm-audit-ddg` across all 32 dev configs + 9 OOD kernels:

- **Total committed B2B `planBlockPair` calls:** `1,509`
  - Empty-side (`NL == 0 || NR == 0`, Stage-1 skipped): `363` (`24.1%`)
  - Non-empty Stage-1 ILP calls (`NL > 0 && NR > 0`): **`1,146`** (`75.9%`)
    - **ILP-direct (`fallback_lag=0`):** **`1,117 / 1,146` (`97.47%`)**
      - Certified globally optimal (`certified=1`, gap $\le 10^{-6}$): `1,115` (`97.29%`)
      - Valid MIP incumbent at `mip_max_nodes=2000` (`certified=0`): `2` (`0.17%`: `lud_bs8` ×1, `rsbench_faddeeva` ×1)
    - **Fallback to Stage-2 LagFlow (`fallback_lag=1`):** **`29 / 1,146` (`2.53%`)** across **6 / 41** inputs:
      - `fn_budget` (`400,000` LP iters/fn): `16` (`OOD_MapAiry` ×16)
      - `max_cands` (`|P| > 25,000`): `10` (`lud_bs16` ×1, `lud_bs32` ×1, `lud_bs64` ×2, `pcm_bs128` ×3, `pcm_bs256` ×3)
      - `lp_iters` (`120,000` scaled per-block): `3` (`OOD_Landau` ×1, `OOD_MapAiry` ×1, `lud_bs16` ×1)
      - `mip_max_nodes` (no incumbent): `0`
      - `time_limit` (`600s` safety cap): `0`

### Per-Input ILP / Fallback Table (Inputs with Non-Zero Fallbacks or Non-Certified Incumbents)

| Input | Total B2B (`AUDIT_DDG`) | Non-Empty Stage-1 (`ILP_SOLVE`) | ILP Certified | ILP Incumbent | Fallback Total | Fallback Cause Breakdown |
|---|---:|---:|---:|---:|---:|---|
| `OOD_MapAiry` | 73 | 47 | 30 | 0 | **17** | `fn_budget`: 16, `lp_iters`: 1 |
| `pcm_bs128` | 252 | 252 | 249 | 0 | **3** | `max_cands`: 3 |
| `pcm_bs256` | 124 | 124 | 121 | 0 | **3** | `max_cands`: 3 |
| `lud_bs16` | 3 | 3 | 1 | 0 | **2** | `max_cands`: 1, `lp_iters`: 1 |
| `lud_bs64` | 2 | 2 | 0 | 0 | **2** | `max_cands`: 2 |
| `lud_bs32` | 2 | 2 | 1 | 0 | **1** | `max_cands`: 1 |
| `OOD_Landau` | 6 | 6 | 5 | 0 | **1** | `lp_iters`: 1 |
| `lud_bs8` | 3 | 3 | 2 | **1** | 0 | — (1 MIP incumbent) |
| `rsbench_faddeeva` | 1 | 1 | 0 | **1** | 0 | — (1 MIP incumbent) |
| All other 32 inputs | 1,043 | 706 | 706 | 0 | 0 | 100% certified optimal |
| **Total (41 inputs)** | **1,509** | **1,146** | **1,115** | **2** | **29** | `fn_budget`=16, `max_cands`=10, `lp_iters`=3 |

---

## 4. Complete Inventory of Remaining `cl::opt` Flags (27 Definitions)

### 4.1 Paper Ablation & Core Configuration Flags (12)

| Flag | Default | `file:line` | Category / Purpose |
|---|---|---|---|
| `-darm-cost-mode` | `"cycles"` | `DARMCostModel.cpp:26` | Paper ablation (`v5_insts`: `"insts"` vs default `"cycles"`) |
| `-darm-global-load-tier` | `"l2"` | `DARMCostModel.cpp:32` | Paper ablation (`v5_tier_l1`, `v5_tier_hbm`) |
| `-darm-model-occupancy` | `2.0` | `DARMCostModel.cpp:37` | Paper ablation (`v5_occ1`, `v5_occ4`) |
| `-darm-use-builtin-ilp` | `true` | `DDGB2BMelder.cpp:50` | Paper ablation (`v5_lagflow`: `false`) |
| `-cfmelder-multiway-mode` | `Auto` | `MultiWayMelder.cpp:34` | Paper ablation (`v5_nomultiway`: `off`) |
| `-darm-pre-canonicalize` | `true` | `CFMelder.cpp:93` | Built-in pre-CFMelder SSA canonicalization |
| `-darm-skip-uniform-branch` | `true` | `DDGB2BMelder.cpp:34` | Skip uniform branches proven by `GPUDivergenceAnalysis` |
| `-darm-lag-iters` | `50` | `DARMCostModel.cpp:43` | LagFlow Polyak subgradient iteration limit |
| `-darm-ilp-max-lp-iters` | `120000` | `DDGB2BMelder.cpp:59` | Deterministic per-block ILP LP simplex budget |
| `-darm-ilp-fn-max-lp-iters` | `400000` | `DDGB2BMelder.cpp:64` | Deterministic per-function cumulative ILP LP budget |
| `-darm-ilp-max-nodes` | `2000` | `DDGB2BMelder.cpp:70` | Deterministic HiGHS MIP node limit |
| `-darm-ilp-max-cands` | `25000` | `DDGB2BMelder.cpp:79` | Max compatible pair count $\|P\|$ for ILP |

### 4.2 Safety, Structural & Test-Harness Flags (8)

| Flag | Default | `file:line` | Purpose |
|---|---|---|---|
| `-darm-ilp-time-limit` | `600.0` | `DDGB2BMelder.cpp:74` | Hard wall-clock fail-safe timeout (`>= 600s`, `report_fatal_error`) |
| `-darm-interval-dp-max-arms` | `16` | `MultiWayMelder.cpp:47` | Multi-way interval DP exact arm-count cap |
| `-run-cfmelding-on-function` | `""` | `CFMelder.cpp:73` | Restrict pass to a single function (used by `ms_*` benchmark) |
| `-force-cf-merging` | `false` | `CFMelder.cpp:64` | Force merging regardless of profitability (unit tests) |
| `-cfmelder-analysis-only` | `false` | `CFMelder.cpp:68` | Analysis-only dry run |
| `-no-simplifycfg-after-melding` | `false` | `CFMelder.cpp:77` | Skip post-melding `SimplifyCFG` |
| `-use-greedy-region-match` | `false` | `RegionAnalyzer.cpp:17` | Upstream CFMelder region-alignment tie-breaker option |
| `-run-branch-fusion-only` | `false` | `RegionAnalyzer.cpp:21` | Upstream CFMelder branch-fusion-only mode |

### 4.3 Audit & Debug Logging Flags (7)

| Flag | Default | `file:line` | Purpose |
|---|---|---|---|
| `-darm-audit-treedp` | `false` | `CFMelder.cpp:81` | Log per-node TreeDP decisions |
| `-darm-audit-cascade` | `false` | `CFMelder.cpp:87` | Log cascade iteration count & cap status |
| `-darm-dump-b2b-plan` | `false` | `DDGB2BMelder.cpp:38` | Dump detailed DDG B2B plan & cost breakdown |
| `-darm-audit-ddg` | `false` | `DDGB2BMelder.cpp:42` | Emit `AUDIT_DDG` structured counters |
| `-darm-lag-audit` | `false` | `DDGB2BMelder.cpp:46` | Emit `LAG_CERT` primal/dual gap certificates |
| `-darm-ilp-audit` | `false` | `DDGB2BMelder.cpp:55` | Emit `ILP_SOLVE` status/gap/budget/fallback logs |
| `-darm-audit-alignment` | `false` | `RegionMelder.cpp:23` | Log B2R/R2R enumeration counts & fallbacks |
