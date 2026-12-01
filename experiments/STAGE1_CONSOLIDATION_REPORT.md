# Stage-1 B2B Instruction Melding — Consolidated Release Report & GPU Checklist

**Branch / Tag**: `release/lagrangian-stage1` (`v2.0-lagrangian-stage1`)  
**Archived Experimental Tags**: `archive/dualflow-v1`, `archive/ir-complete-v1`, `archive/qpbo-v1`  
**Status**: Code frozen; awaiting AMD `gfx906` (or equivalent ROCm GPU) hardware for final wall-clock confirmation on the 4-item checklist below. **Stop rule active**: no new heuristics, no new matchers, and no per-benchmark tuning until real GPU measurements arrive.

---

## Release Code Layout

| Component | Status on `release/lagrangian-stage1` |
|---|---|
| `llvm/lib/Transforms/CFMelder/LagrangianFlowMatcher.h` (`LagFlow`) | **Sole default Stage-1 matcher** (`-darm-use-lagrangian=true`, `SCALE=1e7`, unpruned, exact `RoundSlack` & relative/abs `Certified`) |
| `llvm/lib/Transforms/CFMelder/AcyclicQAPMatcher.h` (`QAP-FW`) | Retained as comparison baseline (`-darm-use-lagrangian=false`, optional `-darm-qap-exact`) |
| `DualFlowMatcher.h` / `IRCompleteMatcher.h` / `QPBOMatcher.h` | Archived on tags (`archive/dualflow-v1`, `archive/ir-complete-v1`, `archive/qpbo-v1`), removed from main line |
| Branchless Variant (`-darm-enable-branchless-variant`) | Retained behind flag, **default `false`** |
| `experiments/ilp_stage1_oracle.py` | Offline exact HiGHS MILP + clique-aggregated select cuts + big-M `+TOPO` verifier |
| `experiments/lag_offline_verify.cpp` | Standalone zero-LLVM C++ verifier sharing `LagrangianFlowMatcher.h` |
| `experiments/llc_boundary_selector.py` | Standalone kernel-level `llc` occupancy-boundary script (NOT inside LLVM pass; `k=10%` explicitly marked uncalibrated hypothesis) |

All **26/26** IR & CodeGen invariant regression tests (`test_b2b/verify_codegen_invariants.py --opt build/bin/opt`) pass out of the box with `LagFlow` as default.

---

## A. Formal Problem Definition (Stage 1)

Given two divergent basic-block dependency DAGs $G_L=(V_L, E_L)$ and $G_R=(V_R, E_R)$ (SSA + alias-analysis memory/side-effect edges), candidate set $\mathcal{C} = \{(u, v, o)\}$ (with commutative orientation $o \in \{0,1\}$, pair set $P$), select demand set $\mathcal{S}$ with costs $\sigma(s)$, exit PHI pairs $\mathcal{E}$, and free exit selects $\mathcal{F}$:

$$\max_{x \in \{0,1\}^{|\mathcal{C}|},\; y \in \{0,1\}^{|\mathcal{S}|}} \sum_{m \in \mathcal{C}} b(m)\,x_m \;-\; \sum_{s \in \mathcal{S}} \sigma(s)\,y_s$$

subject to ($X_{a,b} = \sum_o x_{a,b,o}$):
1. **(C1) One-to-One Matching**: $\sum_{v,o} x_{u,v,o} \le 1\ (\forall u \in V_L)$ and $\sum_{u,o} x_{u,v,o} \le 1\ (\forall v \in V_R)$.
2. **(C2) Acyclicity**: The contracted graph $(G_L \cup G_R)/M$ ($M = \{(u,v): X_{u,v}=1\}$) is a DAG (equivalently, $\exists t$ with $t(a) < t(b)$ on $E_L \cup E_R$ and $t(u)=t(v)$ for $(u,v) \in M$).
3. **(C3) Shared Select Coverage & Exit PHI Coverage**:
   - $x_m \le X_{p(s)} + y_s$ if $s \in \text{req}(m)$ has producer pair $p(s) \in P$, else $x_m \le y_s$;
   - $X_{a,b} + y_s \ge 1$ for every exit PHI pair $s = (a,b) \in \mathcal{E}$ (eliminates exit/intra-block double counting).

**Key structural property**: Relaxing `(C1)` and `(C2)` leaves `(C3) + Exit`, which is **100% exactly a standard directed s-t Min-Cut** (zero QPBO doubled nodes, zero roof-duality `0.5` collapse).

---

## B. Solver Quality & Overhead (Frozen 473-Block Real GPU Corpus)

Evaluated offline on **473 frozen real Stage-1 JSON instances** dumped from 13 production/benchmark GPU kernels (`α_spec = 0.0`, identical inputs for all solvers, decoupled from pipeline cascading):

- **ILP exactness**: **471 / 473** blocks proved `Optimal` / `Optimal+TOPO` by HiGHS (`2` huge blocks — `lud_bs16:if.then` 207×218 and `rsbench:if.then11` 249×37 — hit the 6s time limit and are **excluded** from optimal-gap statistics).
- **Strict Mathematical Invariance Check (`1e-6` tolerance)**:
  - `C1` violations: **0 / 473**
  - `ExactObj` mismatch: **0 / 473**
  - `LagUB < ILP`: **0 / 471**
  - `ILP < LagPrimal`: **0 / 471**
  - `LagUB < LP_Agg` (when `cyc == 0`): **0 / 473**
- **LP Relaxation Tightness**:
  - Standard disaggregated LP mean integrality gap: **`0.777%`** (`88.7%` integral at root).
  - With **Clique-Aggregated Select Cuts** ($\sum_{m.u=u,\,s\in\text{req}(m)} x_m \le X_{p(s)} + y_s$): mean LP gap collapses to **`0.209%`** (`pcm_bs32` 10.4% → 0.0%, `rsbench` 15.9% → 4.9%, `cholla_exact` 25.9% → 10.5%, `cholla_hlld`/`hydro_cal`/`lud_bs16:135×144` → 0.0%), and LP solve time drops 15%.
- **Acyclicity `(C2)` frequency**: **98.5%** of blocks are naturally acyclic without adding `(C2)` cuts.
- **Lagrangian Solver (`LagFlow`, `SCALE=1e7`) vs Exact ILP & Sequence Alignment (`SW-Seq`)**:

| Metric (471 proved-optimal frozen blocks) | `SW-Seq` | **`LagFlow` (`SCALE=1e7`)** | `HiGHS ILP (+Agg +TOPO)` | `LP_Agg` |
|---|---:|---:|---:|---:|
| Sum of Stage-1 Objective | `12,429.4` | **`12,688.8`** | `12,736.8` | `12,787.8` |
| Exact Match with ILP (`< 0.01`) | — | **`460 / 471 (97.7%)`** | `471 / 471 (100%)` | — |
| Self-Certified Optimal (`DualUB - Primal <= tol`) | — | **`395 / 471 (83.9%)`** | `471 / 471 (100%)` | — |
| Mean True Optimality Gap `(ILP - Primal)/ILP` | `1.66%` | **`0.147%`** (**11.3× smaller**) | `0.000%` | — |
| Mean Dual Certificate Gap `(UB - Primal)/UB` | — | **`0.819%`** | — | — |
| Median / Total Time (all 473 blocks) | — | **`0.07 ms / 1.85 s`** (**25× faster**) | `0.91 ms / 46.18 s` | — |

---

## C. Empirical Findings (Objective Misalignment & Backend Sensitivity)

1. **Stage-1 optimality is no longer the bottleneck**: `LagFlow` solves Stage 1 to `0.147%` mean true optimality gap in `0.07 ms` median time; solving Stage 1 to exact `0.000%` optimality does not monotonically improve end-to-end AMDGPU code quality.
2. **Two concrete sources of Stage-1 / Stage-2 misalignment**:
   - **Branch-Segment Shattering (`cholla_exact: if.then24.i <-> if.else58.i`, 27×17)**: Under exact `Optimal+TOPO` ILP, enabling `α_spec = 0.25` merges 4 extra pure instructions (`9 → 13`) between non-speculatable instructions, shattering `br_segs` from `4 → 6` (`NetGain 46.08 → 43.08`). Meanwhile, strict branchless equality (`=1` on all non-speculatable instructions) proved infeasible on all `br_segs > 0` blocks in the 13-benchmark suite because left/right non-speculatable sets lacked a perfect matching.
   - **Select-Induced VGPR Cliff Crossing (`rsbench_faddeeva: if.then11 <-> if.else`, 249×37)**: With identical `M = 37` and `DivBenefit = +204`, trading `+5` extra selects (`23 → 28`) to save `SpecCost` pushes `llc -mcpu=gfx906` allocation from `126 VGPR` (**2 waves/SIMD**) across the `128`-VGPR boundary to `144 VGPR` (**1 wave/SIMD**).
3. **Chaotic backend sensitivity near occupancy boundaries (`pcm_bs128`)**: Near AMDGPU `MachineScheduler` register-pressure retry thresholds (`821×819` unrolled blocks), tiny IR perturbations flip `llc` VGPR between `73` (`3 waves/SIMD`) and `165–172` (`1 wave/SIMD`), with Stage 2's own VGPR estimator (`112` vs `85`) inverting the true `llc` direction. Static models cannot reliably predict outcomes in this regime.

---

## D. Static Estimates & Calibration Limits

- **Leave-One-Benchmark-Out Cross-Validation** on 100 historical Radeon VII (`gfx906`) runs (`test_b2b/darm_fig7_results.json`):
  - Out-of-sample pairwise ordering accuracy: **`78 / 93 (83.9%)`** with work weights `w_exec = 8.0, w_mask = 0.5, w_vmem = 1.0`.
  - **Calibration limit (reported transparently)**: Across all 7 LOO folds, fitted `beta_occ = 0.0` because historical Fig.7 configs predominantly sit at high occupancy (`waves >= 4`). Therefore, **occupancy-drop slope `beta_occ` cannot be reliably calibrated from existing Fig.7 data**, and static geomean speedups are **not** used as performance claims.
- Standalone `experiments/llc_boundary_selector.py` applies an explicit **uncalibrated conservative hypothesis (`k = 10%`)**: prefer higher `llc` `waves/SIMD` unless static `work` degrades by `> 10%`. On the 13 benchmarks, it switches candidates on only 2 kernels (`pcm_bs32` and `rsbench_faddeeva`), both listed below for real GPU verification.

---

## Frozen Real-GPU Verification Checklist (4 Targeted Experiments)

When AMD `gfx906` (or ROCm GPU) hardware is available, run **only** these 4 controlled comparisons to answer 4 concrete questions:

| # | Benchmark | Comparison (A vs B) | Exact Question to Answer |
|---|---|---|---|
| **1** | **`pcm_bs32`** | `std` (`36 VGPR / w7 / work=696`) vs `vgpr-cap` (`24 VGPR / w10 / work=713, +2.5%`) | Does the conservative `k = 10%` higher-waves rule hold at high occupancy (`w7 → w10`)? |
| **2** | **`rsbench_faddeeva`** | `std` (`140 VGPR / w1 / work=627`) vs `vgpr-cap` (`76 VGPR / w3 / work=646, +3.0%`) | Does the `k = 10%` rule pay off at the severe `w1 → w3` occupancy cliff? |
| **3** | **`pcm_bs128`** | `73 VGPR / w3` (e.g., `ILP-a0.00 / DualFlow`) vs `172 VGPR / w1` (`LagFlow / QAP-FW`) | What is the real wall-clock impact of the chaotic `llc` register-allocation flip on `pcm_bs128`? |
| **4** | **`lud_bs16`** | `LagFlow` (`63 VGPR / w4 / ISA=3408`) vs `QAP-FW` (`62 VGPR / w4 / ISA=3658`) | Does better Stage-1 matching (`-250` ISA, same `w4` occupancy) translate into real GPU wall-clock speedup? |
