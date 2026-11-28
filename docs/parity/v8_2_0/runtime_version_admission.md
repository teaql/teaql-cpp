# Runtime mutation version admission

This M2 slice follows Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It extends the separately qualified
[Core/SQL transition foundation](mutation_version.md). Its source contracts are
`teaql-runtime/src/mutation_version.rs`, `data_service/resolved.rs`,
`mutation_policy.rs`, `event.rs` and the three lifecycle messages in
`builtin-i18n-v1.json`.

## Admission boundaries

The runtime delegates arithmetic to `teaql::mutation_version`; it does not
duplicate checked increments or depend on debug overflow behavior. A rejected
transition becomes one structured Checker finding at `version`, retaining the
entity type, original signed input and diagnostic. Invalid deletion state,
invalid update/recovery state and exhaustion have distinct rule identities.
The findings and messages use the selected UserContext resource.

Single update, soft-delete and recovery commands validate their original input
before Behavior, validate again before RequestPolicy, and validate the command
that Policy returns. A callback cannot repair an invalid original version or
forward an invalid rewritten version to the next callback or executor. Command
preparation copies input into the bound Context. Explicit hard deletion retains
its separate meaning and may target a tombstone; a callback changing it into a
soft deletion must pass the soft-delete rule.

Prepared updates repeat admission before execution. A prepared batch validates
every supplied expected version before dispatching the batch, then retains the
checked successors for audit construction. A later invalid element cannot cause
earlier elements to execute first. This does not claim one physical SQL statement
or add unsupported batch Behavior/Policy hooks.

Graph preflight checks known update/delete versions before existence reads.
Explicit Create and Reference roles, descendants of creates, unchanged exhausted
associations and unclassified preassigned-ID/version-zero objects retain their
distinct source behavior. Final graph and ledger mutation plans validate changed
updates and soft deletes before Mutation Policy review. Generic policy review
does not impose soft-delete rules on explicitly hard-deleted commands.

The graph and ledger checks in this slice cover their existing operations.
Adding the source's explicit Recover role and fully finalized recovery plans is
separate, unfinished M2 work.

## Fallible audits and active adapters

`RawAuditEvent::recovered_with_old_values` now returns
`Result<RawAuditEvent, MutationVersionError>`. It obtains the checked successor
before constructing an event. The runtime propagates failure and preserves the
actual recovery command trace when delivering an event. Update audits, batch
audits and successful graph version backfill also use checked successors.

The internal `detail::ledger_policy_plan` now returns
`Result<MutationPlan, RuntimeError>`. Save owners handle its failure before Policy
or provider activity. Handwritten tests and active probe adapters consume both
fallible interfaces. Frozen 5.0.6 references, corpora, comparison scripts and old
receipts remain unchanged; recompiling an adapter does not qualify its old oracle
against the new baseline. Full active/historical registration remains an M7 exit.

The three lifecycle rules have stable wire/debug names and built-in English and
Simplified Chinese message data from the locked source. The historical generated
catalog table is preserved. Complete catalog and model-aware diagnostic migration
remain M5 work.

The obsolete private `detail::mutation_next_version` module export and its
lookup/catalog entries are removed. The active catalog also records seven Core
and twenty-two Runtime declarations added by the earlier migration slices. This
changes export/lookup bookkeeping, not their canonical function bodies. Frozen
source comparisons remain separate from this active catalog.

## Evidence and limits

The native selection passes 20/20, including the nine new admission cases and
existing mutation, Policy, audit, Save, generated Checker and reentrant-close
checks. Three affected handwritten probe adapters also compile. The
[native receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_version_native.json)
records exact test identities, source/binary hashes and commands. The initial
native run rejected only a translation fixture that constructed an empty catalog
instead of requesting `I18nCatalog::builtin`; its
[outcome is retained separately](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_version_native_initial.json).
The correction changes the fixture's setup, not the acceptance requirement.

| Additional candidate selection | Result | Evidence |
| --- | --- | --- |
| Command, graph/ledger admission, audit, Save and callback cleanup under ASan/UBSan | 19/19 | [Sanitizer receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_version_sanitize.json) |
| Independent runtime consumer and complete module import/lookup contract | 2/2 | [Module receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_version_modules.json) |

The module catalog verifies 1,552 names across seven modules under ordinary and
optimized Python. A first build exposed the stale private export; its
[failed-build receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_version_modules_initial.json)
is retained. Header/library sources used by native and sanitizer acceptance did
not change during this module-only cleanup. Package-path verification retains
the historical 5.0.6 ownership/provenance scope and does not qualify 8.2.0 behavior.
Formatting applies and checks all 1,869 handwritten C++ files. Leak scanning stays
disabled; this slice does not run MIPS/QEMU.

The original, unmodified Rust `version_lifecycle` selection passes 15/15. It
includes eight in-memory execution tests that do not establish C++ in-memory
acceptance. The other selected source tests cover graph input, recovery audit and
graph/ledger rejection order. The receipt retains the exact source identity and
command, and records removal of 384,634,936 bytes of disposable probe outputs.

The [artifact lifecycle receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_version_artifact_lifecycle.json)
also records a separate, successful original-source recovery-correction audit
probe, removing another 384,635,274 disposable bytes. That probe prepares the next
implementation; it is not C++ recovery-field acceptance. Stable preset build
directories remain for reuse, with measured growth; shared caches, source,
databases and logs are preserved.

This slice does not complete recovery scalar edits, recovery audits containing
those edits, explicit graph/ledger recovery, versioned private-memory oracle alignment, cancelled
children, the shared finalized change plan, broad rollback/retry or complete M2.
Generator delivery remains M6. The entire M0-M7 migration remains active.

The next recovery implementation must carry distinct `MutationValues` through
`RecoverCommand`, allocator-aware copies and request diagnostics. SQL must bind
the one checked recovery successor, then modeled field assignments, identity and
the original tombstone guard; unknown fields and identity/version edits reject
before execution. `recovered_with_changes` must retain the Recover audit kind,
field corrections, original snapshot, one version change and actual lineage.

That command foundation is followed by explicit graph/ledger Recover roles:
loaded tombstone proof, type-qualified recovered identities, preservation of
pending field edits, mutual exclusion with deletion, finalized Policy admission,
one persistence transition, authoritative readback and retryable state after
rollback. Neither ordinary UPDATE nor a second write after recovery satisfies
that contract. In-memory execution and generated model methods need their own
corresponding source dispositions and acceptance.
