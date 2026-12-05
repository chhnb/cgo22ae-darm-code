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
