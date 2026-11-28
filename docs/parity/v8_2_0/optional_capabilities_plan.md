# HTTP and object-storage core migration

Continue M5 and the full M0-M7 objective at Rust 8.2.0
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51` and the retained Generator 4.3.0
reference. Follow the SQL diagnostic privacy checkpoint without changing its
qualified sources or evidence.

1. Migrate the HTTP value contracts: methods, intent/retry kinds, value-free
   failures, immutable validated calls and responses, headers, byte bodies,
   strict UTF-8/JSON reads, masked Debug and explicit business-lineage snapshots.
   Preserve exact source validation. A transport owns profile destinations,
   relative-path policy, limits and retries; the core validator does not parse
   or authorize destination URLs.
2. Add Context-owned HttpCancellation state, lazy cancellation wait operations
   and the provider-neutral HttpRequestService SPI. Shared tokens must wake
   multiple pending calls. Cancellation has priority at each select poll and
   drops native work before returning. Keep the service's override hook.
3. Add trusted UserContext installation/lookup with checked Global/User resource
   borrows. Missing services return ProfileNotConfigured. Provider calls receive
   the complete UserContext, and the default cancellable adapter propagates the
   polling context and rejects foreign operation domains.
4. Qualify HTTP through public locked-source observations and unchanged original
   tests, native request/cancellation/cleanup integration and applicable
   ASan/UBSan checks. Cover pre-cancel, Pending, simultaneous readiness, multiple
   waiters, explicit drop, Context close, provider replacement and typed errors.
5. Migrate separate Core object-storage types and validation: keys, write/read
   options, metadata, byte streams, URLs and value-free error codes. Preserve
   maximum sizes, whole-second URL lifetimes, disposition/header rules and
   masked diagnostics.
6. Add the runtime provider/observer/invocation/facade responsibilities. Reads
   retain their receipt until stream termination. Preserve exact byte-count
   validation, bounded get_bytes, errors, cancellation, telemetry activation,
   safe observer events and source-before-completion cleanup. Unconfigured
   capabilities fail explicitly. Qualify Core and runtime against their exact
   source owners and real Context lifetimes.
7. Record exact source transitions, receipts, compatibility boundaries and owned
   artifact cleanup. Export/installed-module changes follow function-level
   qualification in a separate step; complete M5 and M0-M7 remain open until
   every required owner is qualified.

All dynamic values and operation state belong to an explicit GlobalContext or
UserContext. Copies into a destination allocate there; provider/cancellation
bindings are checked non-owning borrows. A Global cancellation resource may lend
to its Users; unrelated or shorter-lived tokens cannot be retained implicitly.
An explicit native cancellation signal follows WakeSignal's native-borrow rule:
native users must finish before its owning Context closes. It never extends the
Context lifetime. Context quiescence detaches waiters and joins provider work
before registered resources and arena blocks are destroyed.

No HTTP client, S3 SDK, URL library, scheduler or external telemetry exporter is
added. Applications supply their C++ providers. The existing SQLite-only database
scope and all remaining M0-M7 obligations are unchanged.
