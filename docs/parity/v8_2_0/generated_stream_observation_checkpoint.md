# Generated stream observation checkpoint

This runtime-first M5 slice follows the
[implementation plan](generated_stream_observation_plan.md) and the exact
Rust 8.2.0 / Generator 4.3.0 references. Native and ASan/UBSan each pass 44/44
focused CTest entries. The unchanged nine
original Rust stream tests pass. This document does not
establish complete M5, generator or migration acceptance.

## Ownership and cancellation

The generated stream helper retains the source's disabled-SDK passthrough and
lazy `<Entity>.stream` root. The outer async query operation selects the helper
when it produces the stream handle; obtaining a handle does not fetch rows or
start the root. SDK, Context identity and captured statement-factory activation
exist only during a poll or synchronous cleanup.

WakeSignal carries cancellation ancestry through the generated, typed, entity
and SQL adapters. Optional contextual hooks preserve the existing no-argument
state interface. An existing matching forwarding edge is reused; conflicting
owners and cycles remain programming errors. No TLS or shared mutable Context
execution flag supplies this ancestry.

The logical observer gives its existing quiescence registration priority after
each nonterminal poll. Context close therefore enters the owner before stopping
children registered by that poll. Trusted cleanup can inspect borrowed diagnostic
capabilities while the arena is closing. New async work and public object
publication remain forbidden. All children stop before arena reclamation.

Stream handles remain Context-owned borrows. Destroying or copying a handle does
not own, cancel or extend the stream. Applications finish consumption, cancel
explicitly, or close the Context. This is the established C++ ownership boundary
for Rust's source-drop responsibility, not implicit shared ownership.

## Results and admission

Successful entities count only after publication in their destination Context.
An object-identity limit failure reports `stream_query_error` without counting
an unpublished entity. Physical SQL chunk publication and logical entity
publication have separate counters. Buffered rows do not become delivered
entities until the consumer requests them.

EOF succeeds; source errors and exceptions retain their original business
identity and use the fixed `stream_query_error` export tag. Explicit cancellation
uses `stream_cancelled`, or the query-error tag during consumer unwinding. Source
cleanup occurs inside the carried root before its single terminal outcome.
Never-polled cancellation does not invent an execution or outcome.

The entity-stream facade rejects aggregate/grouped shapes before producing a
handle or starting provider work. A deferred repository failure remains one
original typed error followed by EOF. Generated artifacts are unchanged.

The preceding list checkpoint is also refined at its generated facade boundary.
Rust's generated list error type is RuntimeError. C++ preserves the typed
DataServiceError carrier, but its implementation-specific nested SQL type name
must not change that boundary's generic classification to `provider`. Direct
generic helper calls retain their actual error-type fallback. This is a runtime
role adaptation, not a new compatibility exception.

## Evidence and remaining work

The native selection includes seven generated-stream executions, eight pure
Python corruption-control entries, the retained activation comparisons in both
Python modes and the affected list/request/SQL/async/transaction/facade checks.
The pinned formatter applies and checks 1,956 handwritten C++ files.
Both profiles rebuild sixteen selected executables and retain their hashes,
exact test selections, build/test source hashes and JUnit outcomes. The unchanged nine locked
Rust tests use an owned temporary workspace, preserve all 794 Rust source files
and remove their 406,083,935-byte disposable checkout/target after recording
commands, hashes and outcomes. No shared generated-stream differential is
claimed. Leak scanning remains disabled.

Retained initial diagnostics identified missing test-only declarations/includes,
an unavailable generated facade helper, and a fixture assumption that two
independently created statement factories had the same address. The corrected
fixture uses documented generated APIs, checks stable activation within one
stream, and independently verifies that a captured factory retains its original
SDK after the Context selects a replacement SDK. Business implementation was
not changed to satisfy that invalid pointer-identity assumption.

Exact source replay, source/input/binary hashes, commands, initial diagnostics
and artifact-lifecycle measurements are recorded in
`measurements/migration/2026_11_23_rust_8_2_0/generated_stream_observation_checkpoint.json`.
The stable preset build directories remain available. Owned replay and parent
material is removed after verification; no shared cache or other session is
cleaned.

Complete dynamic metadata and extension boundaries, shared original/candidate
observation corpora, standalone logging, HTTP/storage contracts and M6/M7
delivery remain required. The full M0-M7 goal stays active.
