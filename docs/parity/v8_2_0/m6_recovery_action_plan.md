# Generated recovery and graph-composition actions

This is a concrete M6b/M6e gap found during the locked source/action review.
It does not add a new runtime feature or change the migration scope.

## Source requirement and existing runtime owner

Generator 4.3.0's `rust-assist-delete/prompt.md.stg` documents recovery by
loading a complete tombstone with `deleted_rows_only`, marking recovery and
performing the ordinary audited Save. Its create/update actions also document
explicit pending-ledger composition and child-local audit reasons.

The C++ runtime already owns recovery intent, original-version checks,
complete-target admission, joined persistence, Policy, rollback and audit.
The [M2 audit](m2_exit_audit.md), [recovery contract](graph_recovery.md) and
[inherited lifecycle qualification](inherited_graph_save_checkpoint.md) retain that
qualification. The current generated support model only exposes
`markForDeletion`; progressive delete guidance has no recovery operation.
The common index describes composition, but create/update actions provide no
complete composition function.

## Implementation

1. Preserve exact producer preimages. Add current-generation-only
   `markToRecover()` as a thin call to the existing Context-bound
   `EntityRuntimeState::mark_as_recover(entity_key())`. Expose the runtime
   recovery-status protocol and carry its `_is_recovered` intent in values,
   as required by the existing typed Save extraction. Keep historical
   generation bytes unchanged. Do not implement another lifecycle planner.
2. Extend the complete delete action with a lowerCamelCase recovery function
   using the exact generated Q entry, complete scalar loading, a managed editable
   copy, `markToRecover` and one audited Save. Retain one `user_context` argument.
3. Add complete, checked pending-composition helpers to current create/update
   actions. Explain modeled parent IDs, original-ledger retention, re-inclusion
   after further edits, child-local audit reasons and the joined-child Checker
   boundary. Keep runtime protocol spelling and existing public members intact.
4. Regenerate through the producer from sealed current compiler facts. Compile
   complete emitted action blocks without rewriting their bodies. Execute
   ordinary and joined delete/recover, missing/live-row handling, partial/stale
   refusal and actual composed child persistence on SQLite. Preserve Context
   reclamation checks. Use actual module and isolated installed consumers for
   the changed emitted adapter.
5. Run focused producer regressions and pinned C++ formatting. Compare generated
   implementation changes against the predecessor; only the recovery adapter is
   authorized to change. Runtime production owners must remain unchanged.

The original Rust action source and existing runtime comparisons establish the
semantic owner. Emitter replays are explicitly development checks, not new
original compiler jobs. Any newly discovered runtime difference requires its
own source investigation before proceeding. The pending inherited sample-ID
and committed-state decisions remain pending. Full source/action reconciliation,
M6/M7 final delivery, portable evidence and baseline promotion remain required.
