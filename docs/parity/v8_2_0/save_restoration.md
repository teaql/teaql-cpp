# Restored native intent and Save lifecycle

Reference: Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`, specifically
`teaql-runtime/src/entity_save.rs`, `entity_save/restoration.rs`,
`entity_save/context_undo.rs` and their original tests. This is a selected M2
slice, not completion of governed graph Save or the migration.

## Restoration proof

Raw setters retain explicit input. Save admits the captured native ledger before
discarding any restored field. Unknown fields, duplicate native/canonical
aliases and non-writable relationships reject before this cancellation changes
the ledger. A known baseline must carry the entity type, exact identity and a
positive persisted version. A legacy unqualified snapshot, unknown omitted value,
new object or deleted object cannot prove that a setter restored the original.

An equal canonical business field can be removed across all change-set layers.
This removes only that native field and its dirty markers. Identity/version
intent, other fields, other entity types and dynamic mutations remain. The
comparison preserves Decimal scale, JSON numeric wire representations, finite
floating-point bits and recursive container values. NULL and typed NULL compare
equally; nonnegative signed/unsigned integers can compare exactly. Only timestamp
metadata admits the SQLite integer-millisecond carrier as a timestamp baseline.

An unchanged parent is still traversed. The complete graph must consist of
reference nodes before Save can return without Policy, provider execution or
authoritative SQL readback. Mutation intent remains mandatory. The returned view
uses the existing Context and restores its immutable, value-free loaded snapshot;
it does not extend Context lifetime. Joined-inheritance runtime subtype state
remains a separate M3 obligation.

The lazy ledger can retain a previously captured, type-qualified baseline after
a view's loaded row is replaced. That retained baseline remains valid proof for
its own entity identity. A negative fixture must start with a fresh carrier; it
cannot treat replacing only the loaded row as deletion of all earlier baselines.

## Automatic Context fields

Save captures managed and custom automatic fields after its first restoration
pass, before graph Fix/check. A second restoration pass runs after finalized
child mutations are merged. The rollback guard records only automatic native
intent, with composite entity identities. A later rejection, exception or
cancellation restores that staging state while preserving business and dynamic
intent. Child asynchronous work must be cancelled and joined first. Closing the
owner makes all borrows invalid, so reclamation does not create new ledger
records merely to restore already inaccessible staging state.

Successful automatic ledger execution accepts the guard before decoding its
result. Successful execution through an application-owned transaction accepts it
before authoritative readback and returns the pending ledger to the caller.
The caller owns transaction completion and committed-ledger clearing. A proven
no-op returns no pending ledger and does not consume that transaction.

Rust 8.2.0 wraps every generic audited Save in Graph Fix scope, including a
request with no dynamic fields. Its generic entry samples metadata, applies
audit and borrows the runtime carrier once. A present carrier selects the ledger
path even without dynamic mutations. The ledger path captures loaded-relation
markers before extraction consumes the entity. Earlier 5.0.6 expectations about
conditional scopes and descriptor calls remain historical; active handwritten
regressions follow these reviewed 8.2.0 source contracts.

`AuditAfterCommit` is a committed-operation failure in the C++ runtime. The guard
must not recreate pending automatic intent after that outcome. This preserves the
existing C++ commit/audit boundary; the locked Rust guard's acceptance occurs
after its fallible audit delivery. The failure boundary needs dedicated
requalification and must not be described as transaction rollback.

## Evidence and remaining work

The original unmodified Rust `entity_save` unit selection contains 71 passing
tests, recorded in
[save_restoration_original.json](../../../measurements/migration/2026_11_23_rust_8_2_0/save_restoration_original.json).
Its disposable target was removed after retaining commands, hashes and outcomes.
Candidate commands completed separately, with unchanged source hashes during
each run:

| Selection | Result | Evidence |
| --- | --- | --- |
| Native restoration, Checker and Save regressions | 33/33 | [Native receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/save_restoration_native.json) |
| The same selected ASan/UBSan lifetime contracts | 33/33 | [Sanitizer receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/save_restoration_sanitize.json) |
| Existing independent named-module Checker consumer | 1/1 | [Module smoke receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/save_restoration_modules_native.json) |
| Unmodified original Rust entity-save unit selection | 71/71 | Original receipt linked above |

The module consumer checks linkage after the kernel change; it does not establish
a complete module-based no-op Save workflow. Full leak scanning remains disabled,
and this slice does not run MIPS/QEMU. The pinned formatter applied and checked
1,859 handwritten C++ files. The first check command had a filename typo;
the corrected full check completed successfully and is retained separately.

The [actual SQLite observations](../../../measurements/migration/2026_11_23_rust_8_2_0/save_restoration_sqlite_observations.json)
cover automatic Save and application-owned transactions. Repeated and repaired
business values keep version 1 with no Save-issued SQL trace events or Policy
lookup. A real change advances to version 2 with its automatic values. Invalid
final NULL is rejected before Policy/SQL; a trigger-induced provider failure
leaves the stored version and automatic values unchanged and retains only
retryable business intent. Transaction-owner setup/completion and verification
SELECTs are excluded from the Save trace counts; triggers can repeat callbacks.

Diagnostic failures remain in `save_restoration_native_before_corrections.log`
and `save_restoration_native_scope_transition.log`. They exposed the foreign
snapshot error path, a proof fixture retaining a legitimate cached baseline,
and old conditional-scope expectations. The cancellation fixture now stages an
effective edit so it exercises pending work instead of the newly qualified
no-op fast path. These diagnostics are not successful acceptance runs.

The [artifact lifecycle receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/save_restoration_artifact_lifecycle.json)
records removal of 384,646,796 bytes of disposable Rust outputs and retention of
the three committed preset directories for reuse. Shared caches, databases,
source and logs were preserved. No duplicate complete configuration was created.

The earlier Checker SQLite observations remain a historical pre-restoration
checkpoint. They must not be relabeled as unchanged-graph acceptance. Complete
M2 still requires recovery intent, cancelled-child behavior, finalized
version/Policy plans, broader graph failure/retry cases and live cross-runtime
SQL comparison. Indexed/shared-ledger allocation and new generated adapters
remain M4 and M6 responsibilities.

The retained indexed carrier bridge requires the destination Context and its
canonical generated layout. Complete dictionary/layout-revision behavior,
including independently allocated equivalent layouts, still needs M4 evidence.
