# Physical SQL telemetry implementation checkpoint

This is a partial M5 implementation against the locked Rust 8.2.0 reference.
It follows [the statement telemetry plan](sql_statement_telemetry_plan.md).
The checkpoint receipt in
`measurements/migration/2026_11_23_rust_8_2_0/sql_statement_telemetry_checkpoint.json`
records the final commands, outcomes and exact source transition. This document
does not establish complete M5 or M0-M7 acceptance.

## Implementation boundary

`PollContext` carries typed, allocation-domain-checked capability borrows along
the existing awaiting/wake topology. Stack bindings restore their predecessor
on return or exception; no binding is installed between polls. Native completion
threads continue to signal wakes without reading or mutating the bindings.
Global-to-User borrowing is allowed, while sibling UserContext borrowing fails.
This is execution metadata, not a new ownership domain or a Context lifetime
extension. It replaces the reference's concrete TLS activation mechanism.

Data-service retains separate statement-factory and statement-scope protocols.
Fresh scope boxes belong to the requested Context and are claimed once. Start,
correlation and completion faults cannot replace the provider's business result.
A completed Pending poll is distinct from a callback that never ran. The
statement protocol retains the reference's callback behavior, while the existing
runtime SDK wrapper retains its separately qualified duplicate suppression.
Callback and destruction guards protect the owning arenas against reentrant
closure. Explicit correlation retention copies into the destination allocator.

Runtime request/provider observation supplies raw SDK statement factories only
when the injected telemetry adapter requests SQL diagnostics. The SDK receives
`sqlite.statement`, provider kind/execution/operation attributes and individual
physical identities. Statement scopes do not add another local operation logger.
Concrete OpenTelemetry SDKs and network exporters remain excluded integrations.

SQL query, mutation/readback and diagnostic-cursor owners capture individual
statement scopes and activate them around provider polls. Terminal completion
consumes a scope once. Cursors stop before SDK completion and observer delivery.
Success metadata retains its existing return path; failure journals retain their
existing observer path. Template caches do not own statement identities.

The synchronous streaming SPI gains default-compatible `_in_context` entry
points for explicit WakeSignal propagation. Runtime stream opening and SQL
transaction adapters use these entry points. Existing extension implementations
continue to compile through defaults; extensions forwarding to another SQL
streaming executor must propagate the explicit execution context to obtain
physical telemetry. Complete extension-path qualification remains open.

## Focused evidence and limits

The new C++ acceptance covers nested and throwing activation, inherited wake
capabilities, between-poll restoration, native notifications, sibling Context
rejection, callback faults, Pending handling, claimed/foreign boxes, explicit
correlation copies and exactly-once destruction. Actual SQLite queries, a write,
cached template reuse, complete and partially cancelled cursors exercise physical
correlation and resource release. Python corruption controls execute ordinary
and optimized validators, both directly and after import.

The unchanged locked Rust crate tests separately exercise the two statement
factory tests and seven diagnostic-stream tests. Their raw logs and source/cleanup
receipt are retained under `sql_statement_telemetry_original/`. These original
tests and the C++ acceptance are separate observations; this checkpoint does not
claim a shared differential corpus or exhaustive stream-state equivalence.

The final native and ASan/UBSan selections each pass 21 CTest entries: nineteen
C++ contract/regression executions and two Python corruption-control executions.
The sanitizer preset keeps leak scanning disabled. Exact commands, source and
binary hashes, XML outcomes and initial failures are retained in the checkpoint
directory. Formatting applies and checks 1,951 handwritten C++ files with the
pinned clang-format 18.1.8. The original Rust probe removed its 176,910,329-byte
owned workspace after retaining compact evidence. Stable native/sanitizer build
directories remain in use; no shared cache or unrelated session was cleaned.

Retained initial failures include a missing low-level arena declaration, an
unavailable operation-name overload, test resource-allocation entry mistakes,
and a test SDK adapter that omitted its SQL-diagnostics capability. The latter
left the eleven existing request-observation tests passing. A subsequent test
incorrectly expected physical capture for a mutation without an observer; the
locked source deliberately skips that capture. Source inspection also identified
that C++ had not retained successful observed-write metadata in the returned
mutation result. The implementation now keeps that metadata directly, or as the
write child before physical readback diagnostics. Acceptance covers both capture
opt-out and observed write/readback identities. Corrections do not alter the
locked reference sources.

Remaining obligations include generated list ownership/suppression, generated
stream root observation, complete dynamic SDK/metadata boundaries, all relevant
stream and transaction fallback/extension paths, callback-close negative probes,
diagnostic export/privacy integration and the shared differential corpus.
Standalone logging, optional HTTP/storage contracts, modules, consumer delivery,
the historical logging transition and the broad release audit also remain open.
No GPU adapter, external service or physical-router execution is claimed.
