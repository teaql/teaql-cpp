# Governed inherited graph Save

This continues joined inheritance I3 after the readonly-subtype foundation.
The complete M0-M7 migration remains required. Rust is fixed at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.

## Source owners and order

1. Follow the locked runtime `entity_save.rs`, graph/ledger save owners and the
   retained `examples/inheritance-save` lifecycle/rollback proof. C++ typed
   fixture adapters delegate shared runtime mechanics; they do not implement
   persistence, relationship loading or business governance locally. Generated
   delivery remains a later M6 qualification.
2. Create a child through the Context-bound query facade and audited Save,
   without manually inserting ancestor rows. Query native child and parent
   views through typed runtime execution. Preserve model-owned ID allocation,
   original rows, field completeness and independent query ledgers.
3. Exercise no-op Save, inherited/own field changes, parent-only changes,
   stale child and parent views, soft deletion and recovery with/without edits.
   Check root versions and physical tables independently. Runtime subtype tags
   remain presentation data and cannot select a Checker, repository, Policy
   identity or mutation key.
4. Review finalized static-model plans through Checker/Fix and Mutation Policy;
   deny before writes and publish safe audits only after commit. Add a selected
   relationship graph with multiple logical participants and an owned late-write
   fault. Require evidence that an earlier participant wrote inside the same
   transaction, followed by complete rollback, no committed audit, unchanged
   retry intent and successful retry of the same graph.
5. Retain original source tests and shared observations, native integration and
   appropriate sanitizer lifetime checks. Hash source transitions, verify gates
   with ordinary/optimized Python and remove owned disposable oracle outputs.
   Explicitly retain any incomplete diagnostic, module, generated or stage exit.

The test database is in-memory unless a disposable original example requires a
file. SQLite is the only backend; no new runtime dependency or external service
is introduced. Existing frozen fixtures and source checkpoints remain intact.

## Findings from expanded acceptance

The unloaded SmartList must count recovery as pending intent, including when no
scalar was edited. The locked original recovery-list test supplies that contract.
The deep own-field-only update also exposed the
[ID-only physical update defect](inherited_id_only_update_exception.md) in the
reference itself; retain the original failure and qualify the C++ correction.

The handwritten model Checker must delegate `GeneratedFieldChecks::require_loaded`
with metadata-owned canonical fields. Omitting that generated validation cannot
establish partial-target parity. Application mutation audit checks begin after
schema initialization; schema event timing is a separate contract. Finally,
Context undo restores automatic Context fields while retaining business Fix
repairs, as required by the original `entity_save/context_undo.rs` test. Do not
change the runtime to erase those repairs on Policy denial.
