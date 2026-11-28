# Graph and ledger recovery

This M2 work extends the separately recorded
[recovery-command checkpoint](recovery_command.md). The reference remains Rust
8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`; the generator stays on its
separate M6 delivery stage.

## Responsibilities

`GraphOperation::Recover` and `GraphMutationKind::Recover` preserve a distinct
lifecycle operation through planning, batching, governance, execution and raw
diagnostics. Existing C++ discriminants retain their positions. The existing
Core `EntityGraphOperation` Save/Delete hint remains unchanged, matching its
different source contract.

Recovery preflight requires an original tombstone version and delegates its
successor calculation to the checked Core owner. It rejects non-tombstones and
exhaustion. Recovery graph planning preserves the selected correction fields and
does not perform existence queries merely to classify a known recovery. Nested
nodes retain their independent roles and trace tokens.

The Context-owned entity ledger now tracks type-qualified recovered identities
independently from scalar edits. Marking recovery keeps pending edits and removes
deletion intent. Marking deletion clears irrelevant edits and recovery intent.
Commit clears recovered identities; explicit destination copies retain them in
the destination Context. A recovery of a new entity or conflicting lifecycle
intent is rejected.

Graph and ledger Policy plans retain the Recover kind and original version,
including a recovery with no changed scalar fields. The audited Save owners
recognize that lifecycle intent as effective work. Relation hydration, Context
root validation and diagnostic privacy include recovered identities.

Ledger execution validates recovery inputs before writes, omits those identities
from ordinary update classification and emits one recovery command per identity.
It carries pending corrections into that command and keeps the existing
delete/insert/recover/update ordering. The transaction owner reads back its
authoritative root before committing, clears committed ledger state and delivers
queued audits after commit. Outer-executor Save keeps commit ownership with its
caller and returns a pending ledger. Caller-owned audit activation remains an
explicit outer-transaction responsibility.

The legacy recursive create/update entry points also retain their source-specific
boundary: create rejects Remove/Recover; recursive recovery executes its own
command and returns its node with the recovery successor. This differs from the
complete graph plan traversal, which can include children.

## Explicit compatibility exception: recovery admission before Policy

The locked Rust internal ledger saver can hand an invalid recovery version to
Mutation Policy before the recovery execution preflight rejects it. An isolated
archive of the exact source was instrumented with one observation-only test;
original production function bodies were unchanged. A denying policy ran for
versions `0`, `1` and `INT64_MIN`, as well as valid control `-6`, and returned
`TASK-DENIED` with zero provider calls. This observation concerns the tested
internal ledger entry, not every generated application path.

C++ checks recovery version/state while constructing the graph/ledger Policy
plan, following the migration plan's pre-Policy validation requirement. Invalid
state/exhaustion therefore takes precedence over a customer Policy callback.
This is an explicit stricter failure-order boundary, not a claim of identical
reference output for malformed recovery state. The original observation and
probe are retained in
[the reference receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/graph_recovery_original_policy.json).
The detached reference stayed clean; 406,098,675 disposable archive/build bytes
were removed after execution.

## Qualification state and remaining scope

The selected native cases pass 46/46, including ten new cases for lifecycle
markers, explicit Global retention, query-free recovery planning, nested graph
execution, no-scalar and corrected ledger recovery, Policy denial, rollback/retry,
outer-transaction ownership, malformed-version admission and committed audit
delivery failure. Existing Save, restoration, Policy and checked-version cases
are included in that selection.

| Selection | Result | Evidence |
| --- | --- | --- |
| Native integration and regressions | 46/46 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/graph_recovery_native.json) |
| ASan/UBSan recovery and Context lifetimes | 18/18 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/graph_recovery_sanitize.json) |
| Independent module consumers | 2/2 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/graph_recovery_modules.json) |

These receipts bind selected source and binary hashes. They retain the initial
duplicate-method build failure separately from the corrected build. Both pinned
format commands passed for 1,873 files. All owned processes were reaped; the
[artifact record](../../../measurements/migration/2026_11_23_rust_8_2_0/graph_recovery_artifact_lifecycle.json)
records stable preset growth and the removed reference probe. MIPS and physical
router execution were not run. Leak scanning remains disabled.

Complete finalized-plan sharing, broader mixed graph/cancelled-child behavior,
versioned private-memory oracle alignment, dictionary/layout identity and generated
model recovery APIs remain separate migration obligations. Root readback evidence
does not establish authoritative refresh of every returned raw child node or a
live cross-runtime SQL differential. M2 and M0-M7 remain incomplete.

The [source scope correction](in_memory_scope.md) explains why the private
`cfg(test)` MemoryDataService is test evidence rather than a production provider.
