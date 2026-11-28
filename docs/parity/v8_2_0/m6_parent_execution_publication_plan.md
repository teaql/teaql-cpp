# Parent execution publication

This runtime-first continuation follows the bounded facade checkpoint. It must
close the parent execution path before generated live roll-up adapters are
qualified. The reference remains the exact Generator 4.3.0 / Rust 8.2.0 lock.

## Required ordering

The original public execution future is lazy. Staging purpose, creating an
execution future, or dropping it before polling does not publish purpose lineage.
At first poll, the generated wrapper checks comment, adds a Purpose trace frame
and publishes the unresolved parent selection and links. Its execution then
resolves roll-ups, authorizes the query and enters repository/observation work.
The first/one entries also publish their source `limit(1)` modification. A failed
repository lookup still leaves that completed parent publication visible to
linked queries. A comment failure leaves the preceding publication intact.

Preserve the C++ Context-owned operation and freeze the request's own local
description when creating it. Retain checked live target identities; resolve
those targets at first poll, then freeze that execution's working graph.
The earlier C++ call-time resolution test is predecessor evidence, not the Rust
contract: actual Rust SQLite execution sees a target changed before first poll.
Publication must occur when a linked operation starts polling, before its
resolution result or repository work is delivered.
Unpolled cancellation must not publish. Keep ordinary request behavior and
already-qualified observation ownership intact. Factories must hold checked
Context/reference IDs; captured closures must not own Context payloads through
default allocation or shared ownership.

## Work and acceptance

1. Retain original public observations of staging, future creation/drop, seven
   execution entries and invalid-comment refusal. Compare full raw selections;
   the outcome projection intentionally records success, failure or panic text,
   not full repository-error diagnostic parity.
2. Preserve the preceding 483-input production checkpoint and exact changed
   preimages. Add a small deferred runtime owner and connect the facade through
   frozen Context-owned execution plans, without duplicating SQL/service logic.
   Preserve the separate compact and enhanced row paths: Rust 8.2.0 dispatches
   object grouping, child/relation/aggregate enhancements and continuous pages
   through the rich owner, including its outer list limit. Compare all physical
   SQLite statements, not only root row counts.
3. Qualify allocation/cancellation failures, Context deletion, Global source
   publication, wake forwarding and parent publication before graph/lookup errors.
   Use native and selected ASan/UBSan for these changed lifetimes.
4. Preserve the complete earlier publication/request-state corpora, affected
   observation tests and unconditional direct/imported Python admission controls.
   Retain compact receipts and remove owned disposable compiler/probe outputs.
5. Return to typed generated parent-return methods and multi-step publication
   scopes, then actual generated SQLite, Assist and module/installed consumers.

Passing this component does not close the remaining M6/M7 requirements.
