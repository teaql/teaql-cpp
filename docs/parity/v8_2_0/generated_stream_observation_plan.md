# Generated stream observation implementation

Continue the full M0-M7 migration and stage 5 of the generated observation plan.
Use the exact Rust 8.2.0 / Generator 4.3.0 locks. Preserve the list checkpoint.

1. Extend async state dispatch with optional contextual finish/cancel, publication
   and failure callbacks. A successful publication callback runs only after its
   Context-owned item exists. A publication failure follows a distinct failure
   cleanup path. Existing states keep their current no-argument hooks.
2. Provide explicit cancellation ancestry through WakeSignal. Reuse an existing
   matching forwarding edge, reject conflicting ownership/cycles, and restore
   temporary edges after native work stops. Propagate this context through the
   generated/typed/entity/SQL stream and opening-operation adapters. No TLS or
   shared Context execution flag supplies the ancestry.
3. Give the generated observer an opt-in quiescence priority. After each pending
   or item poll, move its existing registration ahead of newly created children.
   Context close then enters the logical owner before releasing its physical
   children. Borrowed diagnostic capabilities may be inspected during trusted
   shutdown while the arena remains live; starting asynchronous business work in
   a closing Context stays forbidden.
4. Implement UserContext::observe_generated_stream. Disabled SDK returns the
   original source without an observation wrapper. Enabled SDK captures its
   statement factory at helper invocation and starts `<Entity>.stream` at first
   item poll. Restore SDK, ownership and factory activation before every return.
   Count published successful entities with saturating arithmetic. Preserve
   typed/move-only errors, fixed private-safe error tags and source exceptions.
   Release the source under its carried Context before root completion; complete
   exactly once for EOF, error, exception, cancellation and Context shutdown.
   C++ Context-owned borrow handles retain their established explicit cancel or
   Context-close resource boundary; copying/destroying a borrow never extends
   Context lifetime or silently transfers stream ownership.
5. Wire the generated facade when its outer async operation produces a handle.
   Reject aggregate/grouped entity-stream shapes at that boundary, matching the
   locked generator, before any stream root or provider work. Preserve deferred
   repository lookup and one-error-then-EOF behavior inside the stream itself.
   Do not hand-edit generated artifacts or change their producer yet.
6. Exercise publication limits, nested/overlapping streams, pending/empty/error/
   panic outcomes, explicit cancel, Context close, callback faults, source IDs,
   original-source passthrough and actual generated SQLite buffering/lease
   release. Execute the unchanged nine locked Rust stream tests. Keep exact
   source transitions, failure diagnostics, native/sanitizer receipts and owned
   temporary-artifact cleanup. Leak scanning remains disabled.

This stage does not remove dynamic metadata/extension qualification, shared
request differentials, standalone logging, HTTP/storage contracts or M6/M7.
Neither source inventory nor a focused stream checkpoint closes those exits.
