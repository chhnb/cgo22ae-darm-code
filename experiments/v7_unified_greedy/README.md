# v7 unified greedy: commit B validation

`DispatchPoint` presents ordinary branches, else-if chains, and switches as
ordered arms. The driver evaluates adjacent arm pairs in RPO order and commits
the globally best positive gain until no profitable pair remains. Adjacency
limits compile time and is not a correctness requirement. Termination relies on
positive gain, with `MaxCascadeIters` and a fatal error as a backstop; newly
created branches mean that arm count alone is not a decreasing measure.

Pairs that cannot reuse an existing two-way branch are evaluated by inserting
an unnamed temporary divergent block. The temporary block, its selector,
bridge phis, edges, and phi order are restored after evaluation. The same
preparation path is used for a committed merge. The driver keeps structural
gain entries under stable block identities and offers
`-darm-greedy-no-cache` and `-darm-greedy-verify-cache` for comparison.
`-darm-audit-gain` checks prepared instruction counts, switch target reduction,
selector and bridge costs, outer branch credit, and divergence registration
before commit. It also prints the estimated gain, the change in a whole
function static IR cost, and aggregate sign-flip and overestimate counts.

## G1 two-way compatibility

The `-darm-dispatch-k2-only` diagnostic mode uses the v6 merge-location filter
and treats the head of an else-if chain as an ordinary two-way branch. On the
41 available configurations (25 core, 7 open-source, 9 OOD), its output with
`-verify` matched v6 `-cfmelder-multiway-mode=off` byte for byte. The inputs
were assembled from the existing z390 `dev.ll`/`parent.ll` files and seven
open-source kernels recompiled with the in-tree LLVM 12 clang. They have the
same configuration names as the v6 g2 evidence, but are not asserted to have
the same input-file hashes as that earlier run. The original g2 IR files are
not stored in this repository.

## G2 cache and rollback equivalence

On the same 41 inputs, the normal cache, `-darm-greedy-no-cache`, and
`-darm-greedy-verify-cache` each passed `-verify` and produced byte-identical
IR. The verification mode reported no cache-gain mismatch. On the 25
`test_b2b` files, all three modes also produced identical IR with
`-darm-audit-gain` enabled.

## Unit and FileCheck coverage

The 20 `DispatchPointTests` include exact temporary rollback for chain,
switch, and loop-header phi cases; bridge phi zero filler; signed negative
switch selector synthesis; and propagation of fresh divergence into the inner
melder. All 75 combinations of the 25 `test_b2b` IR files and the ILP,
LagFlow, and instruction-cost modes pass `-verify` with gain auditing enabled;
the ILP and LagFlow runs also pass FileCheck. The expected non-gfx906 cycle
cost-model rejection is tested separately.

Across those 75 audited runs, 165 merges were committed with zero commit
failures. The absolute difference between estimated gain and the static IR
cost change has median 6.0, 95th percentile 71.6, and maximum 168.7. There
are 44 overestimates and 14 positive-estimate/non-positive-static-change
events. The 14 events reduce to these six shapes (ILP and LagFlow repeat the
same FP4 events):

| Function and occurrence | Modes | Static cost explanation |
| --- | --- | --- |
| FP4 ladder, first | ILP, LagFlow, insts | Added instruction and phi costs exceed the reduced dispatch cost. |
| FP4 ladder, second | ILP, LagFlow, insts | Static instruction, phi, and dispatch costs are unchanged; the estimated gain comes from shared dynamic work. |
| FP4 ladder, third | ILP, LagFlow, insts | Added instructions and phi costs remain after melding. |
| FP4 ladder, fourth | ILP, LagFlow, insts | Added instructions remain after melding. |
| Heterogeneous switch, first | insts | Phi cost increases by 5, exceeding instruction savings of 3. |
| Heterogeneous switch, second | insts | Phi cost increases by 5 with no instruction savings. |

The static whole-function measure counts every instruction once. The merge
estimate accounts for divergent execution of the matched regions. The two
figures therefore need not share a sign for an individual commit.

## ROCm ISA check

`predicates_clean_codegen.ll` contains a three-level else-if ladder whose
first two arms merge. The ROCm 6.3.4 production lowering pipeline emits one
`b2b.shared` body and does not duplicate it. In that function, base to v7
counts are: Flow blocks 4 to 4, `s_and_saveexec` 4 to 5, EXEC restores 5 to 6,
EXEC branches 3 to 5, and `v_cndmask` 0 to 3. Total assembly instructions
increase from 53 to 62. The separate eight-arm FP4 ladder has Flow blocks 13
to 1 and EXEC branches 8 to 1 after v7, so a fixed StructurizeCFG correction
is not supported by these two shapes. The cost model constants remain frozen.

## B′ correction

The 41-configuration run used seven workers on z390 and took 291 seconds,
including the six compiler invocations per input. G1 and G2 matched on all
41 configurations by output SHA-256. The updated runner also compares the IR
files byte for byte. The audit output matched the production output on every
input. See [B′ results](b-prime-results.json) for audit totals and test outcomes.

The 26 FileCheck inputs ran in three modes with gain auditing and cache
verification. There were 74 passes and four expected failures across two files.
Both expected failures preserve the legacy checks.

- `multiway_monotonic_8way.ll` remains a regression for legacy grouping
  across separate dispatch points. Its mixed branch directions produce
  multiple else chains. The adjacent driver emits four conditional branches
  where the original FileCheck expects the legacy output shape.
- `switch_b2b_and_loop_backedge_guards.ll` exercises v6 merges whose arms share
  non-join successors. There is no pair of disjoint arm regions for the
  unified driver. The original FileCheck passes separately in K2 mode.

The B2R global-store test runs its original predication checks in K2 mode
and independently checks that the unified driver keeps the side store in the
original guarded block. The new three-arm test verifies two successive merges
leave a single divide and store with no conditional branches.

The LP iteration counter is charged only on an ILP cache miss that starts a
solver run. An ILP cache lookup precedes the function budget check. No
budget change was necessary for these G2 runs.

For the single (A, B) merge in the three-level ladder, the ISA fixture gives
arm C a volatile load to keep it separate. The number of Flow blocks was
4 to 4, saveexec operations 6 to 6, explicit EXEC writes 6 to 7, and
EXEC-conditional branches 6 to 5. There was one shared body in the output,
with three cndmask operations. Static ISA instruction count was 60 to 73.

Run the correctness suite with:

```sh
python3 experiments/v7_unified_greedy/verify.py \
  --v6 /path/to/v6/opt --v7 /path/to/v7/opt \
  --inputs /path/to/inputs.json --out /path/to/results --jobs 8
```

`inputs.json` maps the 41 configuration names to IR paths. The runner uses
one pool for G1, G2, the audit run, and FileCheck, with independent compiler
processes for each task. It keeps outputs, logs on failures, and JSON summaries
in the selected results directory.

## C cleanup and comparison

The eight-worker run completed 365 tasks on z390 in 328 seconds. Both gates
passed for all 41 configurations by direct comparison of the IR files. The
audit again recorded 891 commits, zero commit failures, 178 sign flips, and
289 overestimates. See [C results](c-results.json) for the complete summary.
The 23 unit tests and the IR suite retained the B′ results. The loop backedge
assertion also runs independently under the unified driver. The ISA fixture
emitted byte-identical IR and assembly to B′.

[Kernel-level costs](kernel-costs.csv) compare v6 auto mode and v7 default
mode using the same static instruction, PHI, and dispatch cost model. The
52 configuration/kernel rows include 15 decreases, 24 ties within 1e-6, and
13 increases.

| Configuration | Kernel | v6 | v7 | v7 minus v6 |
| --- | --- | ---: | ---: | ---: |
| MapAiry | `evaluate` | 31164.4 | 17436.8 | -13727.6 |
| TPACF | `ACFKernel` | 6636.4 | 5595.4 | -1041.0 |
| TPACF | `ACFKernelSymm` | 9959.5 | 8011.7 | -1947.8 |
| Landau | `evaluate` | 11717.2 | 11717.2 | 0.0 |
| OpenCV HSV Lab | `opencv_hsv_lab_kernel` | 3800.1 | 3892.6 | +92.5 |

OpenCV HSV Lab is the only kernel flagged `v6_merged_default`. The comparison
used a v6 g2 build with the logging-only [default trace patch](v6-default-trace.patch).
Apply it to the v6 checkout with `git apply --unidiff-zero`. On this host
both compilers used HiGHS 1.10, whose callback types use the
`HighsCallbackDataOut` and `HighsCallbackDataIn` names. Deduced pointer
types accommodate those names and the ones used in the original v6 source.
The v6 comparative build retains its original solver budgets.

Add `--static` to the verification command to emit the v6 auto-mode IR
alongside the G1 and G2 outputs. Then run:

```sh
python3 experiments/v7_unified_greedy/compare_static.py \
  --results /path/to/results --v7 /path/to/v7/opt --jobs 8
```

For IR tests alone, `scripts/reproduce_paper.py --unit --jobs 8` uses the
same parallel FileCheck runner with the v7 compiler.
