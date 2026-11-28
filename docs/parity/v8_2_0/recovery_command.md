# Recovery commands with field corrections

This runtime-first M2 implementation follows Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`, specifically Core
`mutation.rs`, SQL `dialect.rs`, runtime `event.rs` and
`data_service/resolved.rs`. It builds on the separately recorded
[checked transitions](mutation_version.md) and
[runtime admission](runtime_version_admission.md) checkpoints.

## Command, SQL and event owners

`RecoverCommand` carries optional, distinct `MutationValues`. Its allocator-aware
construction, copies, moves, equality and raw model diagnostics include those
values. Nested data follows the selected destination resource. Explicit Global
retention deep-copies corrections; an ordinary command does not extend the
creating UserContext's lifetime. The values still use the existing named
compatibility representation; indexed storage remains M4 work.

SQL obtains the checked recovery successor before compiling assignments. It binds
that successor first, then modeled corrections, then identity and the loaded
original tombstone version. An additional guard follows those bindings. Every
assignment uses the descriptor's actual column mapping. Unknown fields reject;
identity and version properties cannot be supplied as corrections. An explicit
NULL remains distinct from an omitted correction.

The recovery executor receives one command. Corrections are part of the same
version-guarded UPDATE, rather than another UPDATE after recovery. Behavior and
RequestPolicy may review a Context-owned copy; their finalized values reach SQL
and the recovery audit. Lifecycle validation still runs before and after these
callbacks through the previously qualified owner.

`RawAuditEvent::recovered_with_changes` first calls the fallible checked recovery
factory. With corrections, it retains the Recover kind and original snapshot,
merges corrected fields into the new snapshot, appends the one version change,
and constructs complete field changes. Empty corrections preserve the existing
recovery event. Delivery uses the actual command lineage. This path follows the
source's existing no-reread audit contract; it does not fetch old values merely
to enrich an event. Field masking can inspect the new changes and remove those
values from diagnostics and trace comments.

## Qualification state

Candidate native acceptance passes 25/25. Eight new recovery cases cover nested
allocation retention and equality; mapped SQL/guard ordering;
unknown/identity/version field rejection; corrected audit snapshots and NULL;
actual SQLite recovery and stale retry; no-statement rejection;
Behavior/RequestPolicy copying, lineage and safe field projection; and cancellation
of pending work before Context storage is released. The
[native receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/recovery_command_native.json)
retains the exact selection, source/binary hashes and fixture-guarded outcomes.
An independent module consumer exercises the new command member and event
factory.

The initial SQL-text fixture expected quotes around simple identifiers. The
locked Rust and C++ SQLite dialects both use `quote_identifier_if_needed`; the
exact expectation was corrected while preserving that dialect contract. The
[initial outcome](../../../measurements/migration/2026_11_23_rust_8_2_0/recovery_command_native_initial.json)
is retained separately from the successful selection.

| Additional selection | Result | Evidence |
| --- | --- | --- |
| Recovery cases and runtime lifecycle admission under ASan/UBSan | 17/17 | [Sanitizer receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/recovery_command_sanitize.json) |
| Independent `import teaql_runtime` recovery consumer | 1/1 | [Module receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/recovery_command_modules.json) |

All profiles use the same recorded recovery sources. The sanitizer selection
includes the 160-byte nested Global retention and 4,096-byte pending correction
whose work is cancelled before Context reclamation. Full leak scanning stays
disabled. Formatting applies and checks 1,871 handwritten C++ files. This slice
does not run MIPS/QEMU or physical hardware.

The original, unmodified Rust recovery-correction audit unit passes 1/1. Its
[receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/recovery_command_original.json)
records the locked identity, exact selection and removal of 384,635,274 bytes of
disposable outputs. That source unit is not complete C++ acceptance, a shared SQL
corpus or a live cross-runtime database comparison.

The [artifact lifecycle receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/recovery_command_artifact_lifecycle.json)
records reuse and measured growth of the stable native, sanitizer and module
directories. Reference-probe cleanup was already recorded by the preceding
runtime-admission checkpoint; its removed bytes are not counted again. No new
disposable build tree was retained. Source, logs, databases, deliverables and
shared caches are preserved, and this slice's build/reference processes have
finished.

The retained 5.0.6 oracles and reference source remain unchanged. The new recovery
payload is an active source-contract transition, including its raw debug shape;
old oracle replay is not relabeled as 8.2.0 acceptance.

## Remaining migration work

Explicit graph/ledger Recover roles still need loaded tombstone proof,
type-qualified recovered identities, pending-edit preservation, mutual exclusion
with deletion, finalized Mutation Policy admission, one persistence transition,
authoritative readback, outer-transaction ownership and retryable rollback state.
Versioned private-memory oracle alignment and generated recovery methods require
separate qualification. M2 and the whole M0-M7 migration remain active.

See the [memory scope correction](in_memory_scope.md) for the distinction between
the public row engine and the private `cfg(test)` MemoryDataService fixture.
