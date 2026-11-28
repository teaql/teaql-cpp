# Generated query metadata observation

The Top-N continuation requires separate metadata and physical-provider evidence.
The locked 4.3.0 runtime template supplies a trusted, default-disabled
`with_query_metadata_observer` capability on its generated service executor.
The C++ shared adapter currently forwards per-call observers but lacks this
independent executor capability. Actual original execution shows that ordinary
non-diagnostic queries notify with minimal metadata, while non-diagnostic
streams do not notify. The callback must not force diagnostic capture. Qualify
this exact boundary before using metadata observation as Top-N evidence.

1. Compile a fresh original observer on the authentic current native-metadata
   model. Exercise list/count and full/early-closed typed streams, SQL diagnostics
   enabled/disabled, no/recording/throwing callbacks, normal/empty/missing-table
   results and independent callback configuration on executor clones. Retain
   complete callback metadata Debug, raw clocks, outcomes and safe SQL records.
2. Extend the shared `GeneratedServiceRuntimeExecutor` before changing emitted
   adapters. Preserve the historical branch. A configured copy retains its own
   callback choice; configuring a new executor must not mutate an existing
   executor or its pending work. Context-owned callback state may be borrowed
   within its scope or from Global into its User child; sibling/User-to-Global
   retention requires an explicit destination copy and must otherwise reject.
3. Combine the persistent callback with the existing upstream observer, preserving
   call order, success/error/cancellation metadata and existing stream protocols.
   Callback exceptions must retain the locked source's isolation behavior.
   Normal query/audit logging remains independently configured and masked. Raw
   metadata is a trusted provider/test SPI, never an operator-log replacement.
4. Preserve every raw original and current result. Compare complete metadata and
   outcomes; separately validate clock fields that represent actual executions.
   Qualify ordinary/optimized direct/imported admission and corruption controls.
   Test Context deletion, callback copy domains, pending work and cleanup with
   relevant native/sanitizer checks. Keep source transitions and actual module
   exposure changes separate, then check formatting and owned artifact cleanup.
5. Use this qualified capability for generated Top-N metadata comparisons. Add
   a fixture-owned SQLite statement trace for physical query plans when runtime
   diagnostics are disabled; keep that instrumentation outside production APIs.
   Continue the complete configuration/Assist,
   inherited dispositions, historical SQL and final M6/M7 delivery requirements.

SQLite remains the only provider. No new C++ dependency, external integration,
physical-device run or release is part of this continuation.
