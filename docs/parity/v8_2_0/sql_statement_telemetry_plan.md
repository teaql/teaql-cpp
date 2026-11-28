# Poll-scoped physical SQL telemetry

Continue M5 against the locked Rust 8.2.0 source without reducing M0-M7.
This stage preserves data-service statement telemetry, SQL diagnostics and
runtime-to-SDK delegation as distinct responsibilities.

1. Adapt source TLS/task-local activation with an explicit async PollContext.
   Scoped, typed capability borrows follow the existing awaiting/wake topology;
   scopes restore after each poll, return or exception. No Context-owned data
   is stored in TLS, a singleton or a shared mutable UserContext flag. Native
   notification threads never read or mutate poll bindings. Validate allocation
   domains and retain the existing wake cycle/ownership and cleanup rules.
2. Add the SDK-neutral statement factory/scope protocols and explicit activation
   in data-service. Creation, correlation, activation and finish fail open without
   repeating a completed provider result or leaking native resources. Preserve
   the source's distinct callback contract and checked Context ownership.
3. Bind raw SDK statement scopes through runtime request and existing provider
   observation boundaries. Capture factory configuration at the source's call
   boundary. Statement scopes carry physical correlation; they do not create a
   second local operation-log path or derive identity from diagnostic user labels.
4. Connect every captured query/mutation statement and diagnostic cursor. Scope
   activation surrounds provider polls. Terminal outcomes finish exactly once;
   cursor/transaction leases and native work stop before SDK finish and observers.
   Preserve success metadata versus failure-journal delivery, rare payload copies,
   template isolation and no-metadata/disabled capture behavior.
5. Verify nested/suspended/throwing factories, Context/source identities, adapter
   failures, actual SQLite query/mutation/cursors and their cleanup, correlation
   export and ordinary/optimized acceptance controls. Execute unmodified locked
   Rust source tests and qualify public observations where available. Preserve
   exact source transitions, failed diagnostics and compact artifact receipts.

Generated list ownership/suppression and generated entity-stream observation
remain mandatory following stages. PollContext supplies their execution-scoped
identity transport, not an additional memory ownership domain. HTTP/storage,
standalone logging, module/consumer delivery and all other M0-M7 exits remain
required; this stage cannot establish complete M5 acceptance by itself.
