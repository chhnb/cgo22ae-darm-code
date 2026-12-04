# Known Objective Discrepancies, Backend Effects & Open Issues (`KNOWN_ISSUES.md`)

This document tracks every cross-layer objective discrepancy, hardcoded constant,
alignment/codegen heuristic, backend interaction, and structural limitation identified
across `refactor/unified-pipeline`, `exp/unified-objective` (`U1 → U3 → v4.0-measured-objective`),
`exp/v4.1` (`v4.1-final`), and `exp/v4.2` (`v4.2a → v4.2d-final → v4.3-final`).

Every item is tagged with one of:
- **已解决** — unified, fixed, or replaced with an empirical/exact formulation
- **消融后保留（附理由）** — retained after `gfx906` ablation with concrete justification
- **仍未解决 / 已知局限** — open modeling or downstream backend limitation (documented honestly; models frozen at `v4.0c-candidate`, `v4.2d-final`, `v4.3-final`)

---

## 1. Cross-Layer Objective & Solver Discrepancies

| # | Discrepancy | Status | Resolution / Evidence |
|---|---|---|---|
| **1** | **B2R double-charges $\kappa_1 \cdot \text{TotalSplits}$** | **已解决** (`U1c`) | Deleted `- Split1W * TotalSplits` in `RegionMelder.cpp`; B2R accumulates `Plan.Cost.toCostTerms()` into `DARMCostModel::evaluate()`. |
| **2** | **Static $\alpha_{\text{spec}}=0$ vs coherent wavefront `s_cbranch_execz` fast-path skip** | **已解决** (`U2a–U2d`) | Replaced static divergence assumption with dynamic wavefront execution counts (`DARMProfileInfo`); static mode uses `p=1.0` (paper main), PGO evaluated separately as extension. |
| **3** | **Continuous IR register-pressure terms vs hardware scratch-spill ceiling** | **已解决** (`U1b`, `v4.2b–c`, 修正于 `exp/v5-core`) | Removed uninformative continuous IR register-pressure heuristics (`U1b`, `ρ = +0.0253`), and added sandbox `llc -O3` hard scratch-spill feasibility constraint (`SpillChecker`, `v4.2b–c`) inside bottom-up `RegionGroupingDP`. **更正（`exp/v5-core` 实证）：**此前归因“约束消除了 `pcm_bs128` 184B spill (`1.59x → 2.02x`)”不准确——审计 `v4.3` 在全部 32 个配置上的 `AUDIT_SPILL` 日志显示 `rejected = 0`（约束从未拒绝任何候选），去掉全部约束后的 `v5_core` / `v5_c4` 在 `pcm_bs128` 上仍为 `2.02x`（本轮四路同测 `2.0404x`）、`0B` spill。 |
| **4** | **Exit PHI external selects (`UnmodeledExitSel`) only counted in Stage-2** | **已解决** (`U1c`) | Added `Stage1Instance::UnmodeledExitSel` and evaluated Stage-1 `ObjFull` via `DARMCostModel::evaluate()` directly (`0` segment mismatches across all frozen tags). |
| **5** | **NVPTX `+0.75` non-inline constant select surcharge skipped only in Stage-2** | **已解决** (`U1a`) | Unified into per-target `SelectSigmaTable` in `DARMCostModel::getSelectCost()`. |
| **6** | **MultiWayMelder unpriced residual dispatch & greedy clustering** | **已解决** (`U3b–c`, `v4.1b`) | Replaced by `RegionGroupingDP` exact 1D interval DP ($3 \le n \le 16$) with 100% additive sequential interval dispatch and flattened-vs-nested `else-if` competition. |
| **7** | **Pre-GVN duplicate SSA values inflating `SelectCost` (`ms_bs32..256`)** | **已解决** (`v4.2a`) | Added uniform pre-CFMelder SSA canonicalization (`SROA → EarlyCSE → NewGVN → InstCombine`) applied to `Base_c` and all variants (`ms` PGO `0.993x → 1.206x`). |
| **8** | **R2R `ExitMismatch` penalized on shared exits & missing internal branch elimination credit** | **已解决** (`v4.2d`, Stage A) | Fixed in `RegionMelder.cpp` (`de9781589`): `ExitMismatch` only when `ExitBlocks.first != ExitBlocks.second`; R2R credits eliminated aligned internal branches (`n_both * κ1/κ2`). Restores `bit_bs32..256` (`1.00x → 1.02–1.13x`). **Note:** `v4.0-measured-objective` / `v4.0c-candidate` retain both bugs intentionally as historical reference (partially offset by `CoalesceBonus`). |
| **9** | **`LagrangianFlowMatcher` primal recovery dropping dependency backbone on large blocks** | **已解决** (`v4.2d-final`, Stage B2) | Added `refineDepAwareMonotoneNW` (`6eb8c1212`) with producer-savings credit & shared-select amortization (`lud_bs16` `obj 34→282`, `pcm_bs128` `obj 424→485`, 0B spill, faster solve). |
| **10** | **Instruction-count objective blind to memory latency & 1/4-rate FP64 vs wall-clock GPU time** | **已解决** (`v4.3-final`, Stages C–D) | Replaced instruction-count objective (`v4.2d`, runtime `r = +0.312–0.319`) with empirical `gfx906` SIMD-cycle cost model (`v4.3-final`, runtime `r = +0.540` static / `+0.681` PGO) parameterized by baseline occupancy $O_f$. `v4.2d-final` retained as instruction-count ablation. |
| **11** | **Unlinked `__ocml_*` / helper calls triggering fake 16 KB ABI stack & VGPR inflation in `SpillChecker`** | **已解决** (`v4.3-final`, Stage E4) | Fixed in `SpillChecker.cpp` (`88cc20af3`): retain non-kernel device helpers & synthesize `alwaysinline` opaque inline-asm stubs for unresolved `@__ocml_*`/`@__ockl_*` in sandbox `SingleMod` when bitcode is unlinked; matches real occupancy tier on 6/7 OSS kernels with 0B fake stack (`su2_ausm_up 0.975x → 1.000x`, `rsbench_faddeeva 1.062x → 1.078x`). |
| **12** | **$\pm 0.1\text{–}0.2$ cycle microbenchmark noise breaking `1 VALU == 1 select` symmetry** | **已解决** (`v4.3-final`, Stage E4) | Aligned 1/2/4-issue basic VALU/SALU ops (`3.81–4.11`, `7.74–8.31`, `15.86–15.87`) to exact `gfx906` SIMD issue quanta (`4.0 / 8.0 / 16.0` cycles/wave64). |

---

## 2. Retained Codegen Tie-Breakers & Solver Parameters

| Item | Status | Resolution / Evidence |
|---|---|---|
| Intra-layer low-VGPR scheduling (`LocalRegHeadroom`) | **消融后保留（附理由）** (`U1c`) | Ablation against naive topological order caused `lud_bs16` to hit 256 VGPR + 100B scratch spill. Pure intra-layer codegen tie-breaker. |
| TreeDP `(c)` child plan retention `k=1` vs `k=2` | **消融后保留（附理由）** (`U1c`) | `k=2` yielded `0/33` wins at `3.7×` compile time. |
| `PosPen = 1e-4 * |u/NL - v/NR|` & `CertTol` | **消融后保留（附理由）** | Pure monotone tie-breaker ($10^{-4}$) and internal solver tolerances. |

---

## 3. Known Modeling & Downstream Backend Limitations (Frozen at `v4.3-final`)

Per the freeze discipline, the items below are **documented honestly rather than patched with benchmark-specific heuristics**:

| # | Limitation / Backend Effect | Status | Empirical Evidence (`z390`, `gfx906`, ROCm 6.3.4) |
|---|---|---|---|
| **1** | **Static workgroup size & dynamic LDS unknown at compile time (`O_f` estimation)** | **已知局限** (`v4.3-final`) | When a kernel lacks `__launch_bounds__` (so IR carries default `amdgpu-flat-work-group-size="1,1024"`) or allocates dynamic shared memory (`extern __shared__`), `SpillChecker::computeGFX906Occupancy` defaults to `wg=256` (4 waves/WG) and `dyn_lds=0`. On `nqu_bs64` (actual `blockDim.x=64`, 1 wave/WG → real $O \approx 1.5$), static `O_f = 6.0` lowers $\kappa_1(6.0)=7.6 < 2 \times 4.0$, skipping a hot empty-branch flatten (`0.9395x` vs `1.0265x` on `nqu_bs96` where $O_f=4.0$). |
| **2** | **Single static cache-tier assumption (`L2` default) for global loads** | **已知局限（E3 验证低敏感）** (`v4.3-final`) | Global/flat loads assume L2 latency (`-darm-global-load-tier=l2`) because cache hit rate is input-dependent. Stage E3 sensitivity across `l1` / `l2` / `hbm` on 14 representative configs shows **13 / 14 bit-identical `.s`** and geomean range `1.1170x–1.1176x` (`0.05%` spread). |
| **3** | **Latency-hiding model vs throughput-bound / tiny-grid kernels** | **已知局限** (`v4.3-final`, E2'/E4) | `C_lat(op, O_f)` measures latency-exposed pointer-chasing cycles and scales down as $1/O_f$ until hitting bandwidth floors. On ILP-rich / throughput-bound kernels (`bit`, `dct`) independent loads overlap within a single wave, causing `v4.3` to overestimate relative `GRBM_GUI_ACTIVE` savings (`+21–28%` vs `+2.5–7.2%` measured). Conversely, tiny-grid multi-dispatch kernels (`ms`) execute on far fewer than 240 active SIMDs per dispatch. |
| **4** | **Whole-GPU `gfx906` SE SPI cap of 512 waves/SE (`O_sat = 8.53` waves/SIMD)** | **硬件实测特性** (Stage C) | Verified via `HW_REG_HW_ID` + `s_memtime`: although a single `gfx906` CU has 40 wave slots (10/SIMD), each Shader Engine (15 CUs) caps concurrent waves at **512** (2048 GPU-wide → $8.533$ waves/SIMD). Kernels using `s_barrier` are additionally capped at 8 workgroups/CU. Both hardware limits are faithfully encoded in `SpillChecker::computeGFX906Occupancy`. |
| **5** | **Post-merge loss of backend addressing / modifier folding & scheduling (`srad_bs16`, `pcm_bs32/64`)** | **已知后端局限** (`U3a`, `v4.1–v4.3`) | `getInstructionWeight()` judges constant-offset GEP and `fneg`/`fabs` folding on the **original unmerged IR**. Post-merge, if an LDS pointer passes through a newly inserted `select`, `llc` loses `ds_read_b32 offset:N` folding and can alter instruction scheduling (`srad_bs16`: `v4.3_static 0.9863x` vs `v4.3_PGO 1.0829x` which achieves lower `GRBM_GUI_ACTIVE` than `v40_static_c`, `7.144M` vs `7.150M`). |
| **6** | **Input-dependent execution of branchy/loopy IR ops** | **已知局限** (`v4.1–v4.3`) | `i64` div/rem, `frem`, OCML trig/pow (`sin`/`cos`/`pow`/`pown`), and system-scope CAS `atomicrmw max/min` contain internal branches/loops whose runtime cycle count depends on operand values/contention; Stage C measures representative inputs. |
| **7** | **Sandbox `SpillChecker` inline-asm stubs vs full ROCm `ocml.bc` linking** | **已知工程近似** (`v4.3-final`, E4) | When `-darm-spill-bitcode-dir` is not supplied (e.g., cross-compiling without ROCm LLVM bitcode), sandbox `SingleMod` stubs `@__ocml_*`/`@__ockl_*` via `alwaysinline` opaque inline asm. This eliminates fake 16 KB ABI call frames and matches real linked `z390` occupancy tiers on 6/7 OSS kernels (`quantlib_ivol` differs by 1 tier: `44 VGPR / O=5` vs real `60 VGPR / O=4`). |
| **8** | **Verified TreeDP structural approximations (`2a`, `2b`, contiguous `switch` intervals)** | **已知局限（已定量核查）** (`v4.1`) | Audited on 32 dev configs: `0/39` nodes had non-trivial intermediate fold unlocking R2R (`2a`); `0/32` configs changed Round-1 TreeDP choice from Round-2 inner merges (`2b`); `RegionGroupingDP` solves exact contiguous 1D intervals ($O(n^3)$, $n \le 16$, `0` greedy fallbacks). |
| **9** | **PHI incoming-block pointer-ordered containers (mitigated)** | **仍未解决（已缓解）** | Internal pointer-ordered containers in `RegionReplicator.cpp` / `MultiWayMelder.cpp` are fully mitigated by `canonicalizePHIIncomingOrder` in `CFMelder.cpp` (`0` diffs across 5× sequential & 8-way concurrent SHA-256 checks on all 3 frozen tags). |
| **10** | **NVPTX cost tables unmeasured** | **仍未解决** (`U1a–v4.3`) | Cycle, instruction-weight, and select tables are empirically measured on `gfx906`; NVPTX retains unmeasured legacy estimates. |

---

## 4. `exp/v5-core` Simplification Notes

On branch `exp/v5-core` (derived from `release/v4.3-clean`), PGO (`DARMProfile.{h,cpp}`) and sandbox register-pressure/scratch-spill feasibility constraints (`SpillChecker.{h,cpp}`, `ocml` stubs, in-DP `RankedCandidates`, root-override fallback, and pre-flatten sandbox check) have been removed, leaving only static `p = 1.0` execution frequencies and single-pass baseline occupancy measurement (`BaselineOccupancy.{h,cpp}`).

- **Round 1 (`c1`–`c3`):** `-2,542` LOC, `llc` calls `645 → 42`, 32-config geomean `1.1146x` vs `1.1155x` for `v43_static` (`su2_ausm_up` regressed `1.0000x → 0.9756x` due to unlinked `@__ocml_*` baseline $O_f$ shift without `ocml` stubs). Across all 32 configs, `v4.3` had `rejected = 0`, and `v5_core` without spill constraints still achieves `2.02x` (`2.0404x` in Round 2) with `0B` spill on `pcm_bs128`.
- **Round 2 (`c4`–`c5`):** `BaselineOccupancy` switched to the shared ROCm 6.3.4 production pipeline (`scripts/rocm_compile_asm.sh`), per-kernel `.amdhsa_kernel` parsing, real launch `-darm-wg-size`, and a non-`gfx906` fatal-error guard under `-darm-cost-mode=cycles`. Probed `(VGPR, SGPR, scratch)` matches production `Base_c` `.s` **42/42 (0 mismatches)**.
- **Round 3–4 (`c6`–`c11`):** Made DDG + TreeDP the default (`-cfmelder`), folded all-speculative pure-diamond flattening into `planBlockPair` (removing `flattenDivergentPureDiamonds`), removed no-op `TreeDPRetry`, eliminated wall-clock ILP cutoffs for 100% under-load determinism (`c10`), and **fixed the cycle cost model's occupancy parameter to constant $O = 2.0$** (`-darm-model-occupancy`, default `2.0`), removing `BaselineOccupancy.{h,cpp}` and all external subprocess probing (`c11`). **Empirical basis for fixed $O = 2.0$:** across all 42 measured `gfx906` kernels (32 dev configs), both the **median** and **mode** of true ROCm 6.3.4 baseline occupancy $O_f$ are `2.0` (`15/42` kernels); fixed `O = 2.0` achieves **1.1200x** 32-config / **1.1014x** 14-kernel geomean (**0 SLOWER** vs `v43_static`, `+0.37%` geomean), dominates `O = 4.0` (`1.1178x`, 2 SLOWER) and avoids the 4 regressions of `O = 1.0`, and generalizes cleanly on the 16-workload blind OOD suite (`1.1112x` vs `1.1090x` for `v43_static`, `1.1205x` vs `1.1181x` excluding `SRAD-Stage2`, `16/16` exact oracle pass under 19-round `FROZEN_STATE §4` protocol). See `experiments/v5_core/REPORT.md`.
