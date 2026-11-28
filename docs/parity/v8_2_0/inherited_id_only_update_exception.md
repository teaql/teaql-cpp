# Inherited ID-only physical update exception

`INHERITED_ID_ONLY_UPDATE_8_2_0` records a correctness exception to Rust
8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It follows the session's
established preference for correct C++ behavior with an explicit compatibility
exception. The locked reference remains unchanged.

## Original observation

The retained generated Rust application successfully creates a TrainingAcademy
and updates only the middle Academy campus field. A subsequent update of only
the deepest specialty field fails with
`graph write error: SQL compile error: update requires at least one writable field`.
The exact public-API observer and unchanged source hashes are retained in
`measurements/migration/2026_11_23_rust_8_2_0/inherited_own_fields_original/`.
The observation reports creation at version 1, a successful middle update at
version 2 and the failed leaf update. No generated or original Rust source was
changed; the observer has an isolated manifest using the original library.

The runtime ledger batch carries the target ID as well as changed fields.
SQL `mutation_execution.rs::execute_inherited` retains fields present in each
physical descriptor and skips a child update only when its value map is empty.
An intermediate descriptor retains its ID, so the map is nonempty even when it
has no writable assignments. The SQL compiler then rejects the ID-only UPDATE.
The application-owned transaction rolls back; the error is not successful Save.

## C++ disposition

The shared SQL inheritance planner skips a non-root Update part when none of
its retained properties is writable; a retained ID cannot justify a physical
UPDATE. The root still checks and advances the single optimistic version.
Writable declaring tables remain ordered, the final readback still uses the
complete logical hierarchy, and the existing transaction owner retains atomic
rollback and cancellation. Insert, Delete and Recover planning keep their
separate semantics. This adds no provider or dependency.

This correction permits ordinary own-field-only updates across deep inherited
views. It does not interpret a readonly subtype hint as authority or change
static Checker, Policy, repository or mutation identity. Missing-row, stale-root,
guard and complete-readback checks remain required. Retained source observations
must continue to show the original failure; they are not rewritten as a match.
Native and lifetime qualification are recorded by the inherited graph Save
checkpoint, separately from the exact-source SQL mutation corpus.
