# One finalized ledger change set

This runtime-first M2/M4 work follows Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Its source owners are
`entity_save.rs`, `mutation_policy.rs`, `data_service/graph.rs` and
`entity_runtime.rs`. It extends the separately qualified
[graph and ledger recovery checkpoint](graph_recovery.md).

## Contract

The transaction-owning ledger saver captures scalar and dynamic changes once
after trace preparation and before executor/descriptor callbacks and Mutation
Policy. The application-owned executor entry captures after Checker/Fix,
restoration, relation merging and pending-dynamic preflight. Policy construction,
privacy classification and execution receive that same captured change set.
They do not reread the mutable ledger to recover field assignments after Policy.
This matches the source's `ledger_policy_plan_from` and
`execute_ledger_plan_internal_with_changes` boundaries.

The C++ snapshot is a managed `EntityChangeSet` in the executing UserContext.
Asynchronous children receive `Ref<const EntityChangeSet>` and resolve it through
that Context. The handle is a borrow: it neither owns the Context nor extends its
lifetime. Foreign, destroyed and closed handles fail through the existing checked
reference contract. The execution entry validates the reference before creating
protected work.

`EntityRuntimeState::current_change_set(destination)` makes the destination of a
snapshot explicit. Nested values and dynamic provenance follow that destination;
metadata borrows are retained only when their owner can safely lend to it.
Otherwise the existing allocator-aware metadata copy performs the transfer.
The no-argument method remains a compatible snapshot into the ledger's own scope.

Original versions, lifecycle identity sets and graph views retain their separate
source responsibilities. This change freezes field changes; it does not assert
that every mutable runtime object is a single immutable whole-plan object.
Generated field dictionaries and indexed mutation storage remain M4 obligations.

## Qualification state

Five focused candidate cases cover source-ledger mutation during Policy in owned
and outer transactions, frozen privacy bindings, checked Context identities and
explicit Global retention of dynamic values, originals and metadata. A separate
module consumer reads the Context-bound const snapshot and constructs its Policy
plan. The preliminary native selection passed 15/15. The final selections bind
38 selected source/configuration hashes and their executed binary hashes:

| Selection | Result | Evidence |
| --- | --- | --- |
| Native SQLite, Checker, restoration, dynamic and ledger regressions | 56/56 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_snapshot_native.json) |
| ASan/UBSan recovery, snapshots and dynamic cleanup | 16/16 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_snapshot_sanitize.json) |
| Independent module consumers | 2/2 | [Receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_snapshot_modules.json) |

Both pinned formatting commands passed for 1,874 files. The unchanged export gate
passed normally and under optimized Python for 1,553 declarations. Initial C++
duplicate-declaration/shadowing build failures and a duplicate module-target
registration failure are retained separately. The registration-only source
transition has its original hash and successful native/sanitizer replays; failed
build outputs were never executed. No acceptance gate was weakened.

An observation-only Rust test is added to an isolated archive of the exact source.
It mutates the original ledger from Policy, then checks the transaction-owned
readback. The [corrected observation](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_snapshot_original.json)
passes 1/1. Its original helper deliberately simulates another writer in commit:
the returned row retains `Reviewed`, while the shared fixture row then becomes
`other writer`. The [initial observation](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_snapshot_original_initial.json)
incorrectly expected the latter to remain `Reviewed`; that failure is retained.
Original production function bodies remain unchanged. The detached reference
and C++ source trees remain separate; both disposable Rust trees were removed,
reclaiming 621,410,803 and 621,410,895 bytes. These are isolated executor-fixture
observations, not live cross-runtime SQLite differential evidence.

The [artifact lifecycle record](../../../measurements/migration/2026_11_23_rust_8_2_0/ledger_snapshot_artifact_lifecycle.json)
records both removed Rust trees and growth in the three reused preset directories.
All owned processes were reaped. Shared caches, source, fixtures and logs were
preserved. MIPS and physical-router runs were not performed; leak scanning remains
disabled.

This work does not complete M2, M4, generator delivery or the full M0-M7 migration.
