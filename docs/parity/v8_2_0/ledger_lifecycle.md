# Mixed ledger lifecycle qualification

This M2 work extends [graph recovery](graph_recovery.md) and the
[shared field snapshot](ledger_snapshot.md). Rust 8.2.0 remains locked at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Generator delivery remains a separate
M6 stage. The new work adds acceptance coverage; production runtime behavior has
not been changed for these cases.

## Responsibilities exercised

One aggregate contains an updated Order and Line children that are recovered,
updated, deleted, created and created-then-cancelled. The Order and recovered Line
both have numeric ID 7. Original snapshots and versions are attached through the
runtime's mutation-composition operation, preserving the separate entity types.

The real SQLite outcome is Order version 2, recovered Line version 9, updated Line
version 4, deleted Line version -3 and created Line version 1. The cancelled Line
has no database row. A SQLite row hook observes four updates and one insert;
this does not assume a particular physical batch-statement count. Mutation Policy
reviews five effective operations once, and the committed audit retains their
distinct entity types and lifecycle kinds. Commit clears the mutation ledger.

Fix eligibility includes creation as well as effective business-field changes.
Removed and cancelled children do not run Fix. The initial observer incorrectly
used only the effective-field-change boolean and omitted the separate creation
condition present in both locked Rust and the existing C++ typed adapter. That
observer was corrected without changing the runtime.

A cancelled-only child retains its parent's version and emits no write or audit.
The source still reviews one empty MutationPlan. This is not a guarantee of zero
query or transaction I/O. A cancelled new root is different: it fails explicitly
before Policy and protected SQL, because no persisted root exists to return.

A later child failure or optimistic conflict rolls back earlier deletes,
inserts and recoveries. Pending intent and loaded original versions remain
available for retry. A concurrent child's newer version and name are preserved.
An application-owned transaction receives a pending ledger and owns rollback and
audit delivery. A SQLite commit-hook rejection exercises a real commit failure:
rows roll back, queued audits are discarded and the ledger remains retryable.

## Original-source observations

Four observation-only tests were appended to an isolated archive of the exact
SQLite integration fixture. Existing production and fixture function bodies were
unchanged. They exercise mixed roles, cancelled children, cancelled roots and a
stale child through the Rust runtime and its real SQLite provider. All four pass;
the [receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_lifecycle_original.json)
retains the outcomes and model-name mapping. The comparison maps AllocationRoot,
AllocationChild, root_id and children to Order, Line, order_id and lines.

The first raw diagnostic reader attempted to bind `u64` directly to rusqlite;
its `ToSql` trait does not accept that type. The reader now uses checked `i64`
conversion, matching the bounded fixture IDs. A subsequent link attempt combined
Clang-compiled host SQLite with Cargo's default Conda GCC linker/sysroot and
failed on `fcntl64`. The successful run explicitly selects the pinned Clang
linker, as already required by the
[development guide](../../development_toolchain.md). Both failures are retained
separately; no reference source or historical gate was patched to pass them.

## Candidate qualification

Seven focused native cases pass after correcting the observer. The initial
observer incorrectly ignored creation when interpreting the effective-change
flag. Both the locked source and the C++ typed adapter make creation eligible
independently; the runtime was not changed to satisfy that fixture.

| Selection | Result | Evidence |
| --- | --- | --- |
| Native lifecycle and existing governed-Save regressions | 63/63 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_lifecycle_native.json) |
| ASan/UBSan selected lifecycle and transaction cleanup | 7/7 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_lifecycle_sanitize.json) |
| Original Rust SQLite observations | 4/4 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_lifecycle_original.json) |
| Normalized original/C++ SQLite outcomes | 4/4 | [Comparison](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_lifecycle_differential.json) |

Native SQLite commit/rollback, retry and outer-transaction cases are additional
C++ evidence; the four source observations alone do not qualify every one of
those paths. The selected 38-file freeze differs from the preceding snapshot
checkpoint only in its handwritten test and CMake registration. Both pinned
format commands passed for 1,874 files. Module and MIPS profiles were not rerun.

All owned processes were reaped. Three disposable Rust trees totaling
1,085,463,352 bytes were removed; the
[artifact record](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_lifecycle_artifact_lifecycle.json)
retains sizes, failure history and stable-preset growth. Shared caches, source,
fixtures and logs were preserved. Leak scanning remains disabled.

M2 requires a complete exit audit against its in-scope lifecycle responsibilities.
The [memory source disposition](in_memory_scope.md) separates the public row
engine from the private test executor. M4 dictionaries, the remaining runtime
stages, generated delivery and the full M0-M7 acceptance remain open.
