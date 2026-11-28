# Generated execution observation plan

Continue M5 against Rust 8.2.0 and Generator 4.3.0 at the exact migration locks.
Preserve the completed physical-SQL checkpoint and the complete M0-M7 goal.

1. Add a typed, scoped scalar-identity channel to PollContext. Unlike capability
   borrows, copied identity tokens may cross Context domains for comparison.
   Use the complete Global/User namespace identity, not a per-Global user number.
   Preserve typed capability ownership checks, wake forwarding and owner-thread
   confinement. No Context data, TLS, singleton or mutable UserContext flag owns
   execution ancestry.
2. Implement the source Context `observe_generated_list` responsibility. Capture
   its SDK branch at the direct helper call, start the `.list` scope lazily, bind
   ownership for every business poll, retain statement-factory activation on the
   SDK branch, and report delivered list cardinality. The disabled-SDK path logs
   one returned local result. Same-Context query requests are suppressed; other
   Contexts and independently constructed requests retain their observations.
   Request failure classification, result ownership and move-only errors remain
   unchanged. Cancellation stops the child before releasing the root.
   Preserve the source's distinction between generic list error-type fallback
   and typed ordinary-request variant classification. The 8.2.0 general matcher
   places timeout/deadline after cancellation and before authorization/transport;
   retain the historical matcher only in its versioned evidence.
3. Wire the handwritten EntityQuery facade without editing generated artifacts.
   The locked generator's `_execute_for_list` is async, so its branch selection
   occurs when the outer execution is polled, not when C++ creates its operation.
   List and one/first share the `.list` owner, including typed lookup failures.
   The retained C++ page adapter owns its count/list sequence as one list.
   `executeForRows` retains its ordinary request path: the locked generator does
   not wrap `_execute_for_rows` in `observe_generated_list`. Scalar count/exists
   entries remain independent requests outside an owned list.
4. Verify nested and overlapping lists, suspension, unwind, cancellation, source
   identity, separate Globals, SDK changes at both direct and facade boundaries,
   classified local output, one/root ordering, metadata laziness and actual
   generated SQLite execution. Execute unchanged locked original list tests,
   preserve source transitions and record focused native/lifetime evidence.
5. Implement the separate generated-stream responsibility next. The generator's
   `_execute_for_stream` is async: capture the SDK branch/factory when it produces
   the stream handle, then start `.stream` only at first item poll. A disabled
   SDK returns the original source. Carry ownership, SDK and statement activation
   during poll and native close, restoring all state before Pending or a yield.
   Count successfully published entities, never buffered chunks or an item whose
   C++ arena publication fails. Preserve typed errors and panic propagation,
   cancel/close the physical source before ending the root, and distinguish
   empty exhaustion, early drop, pending drop, error, panic and Context closure.
   Explicitly qualify any async publication/failure hooks and arena quiescence
   ordering needed for these C++ lifetime guarantees. Activation during trusted
   shutdown must not permit starting new asynchronous business work.

The stream stage, complete dynamic metadata/extension boundaries, shared
differentials, standalone logging, HTTP/storage contracts and M6/M7 delivery
remain required. A list checkpoint alone cannot close M5 or the migration.
