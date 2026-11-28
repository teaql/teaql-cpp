# Metadata statement factory checkpoint

This runtime-first M5 slice follows the
[implementation plan](metadata_statement_factory_plan.md). The reference is
Rust 8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`, with Generator
4.3.0 at `2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`. Native and ASan/UBSan
each pass 56/56 focused CTest entries.
This document does not establish complete M5 or migration acceptance.

## Restored contract

MetadataStore has a separate optional `sql_statement_telemetry` capability.
The default is absent. UserContextMetadata delegates to the current UserContext
SDK configuration. Existing stores keep their default behavior without an
implementation. The factory is a borrowed Context resource; it does not extend
its owner's lifetime or merge metadata, data-service and SQL responsibilities.

Generic mutation execution constructs the provider operation before selecting
the metadata factory. Each physical command keeps its selection through Pending
and repeated polls. A batch's next physical command selects again. Activation
surrounds the provider poll and restores before generic result logging. An absent
factory leaves ambient activation intact. A Global factory can lend to User
work; a sibling User factory is rejected and the constructed unpolled provider
operation is cancelled before the error propagates.

This follows `data_service/base.rs::mutate_observed`. The generic base query
helpers do not select this mutation capability in the source and retain their
existing ambient observation boundary. Context request/provider wrappers remain
independent. No generated artifact or locked reference source is edited.

## Dynamic configuration and failure behavior

Metadata views read current select/mutation logging flags and SDK diagnostic
capability. Query capture uses select logging or SDK SQL diagnostics; mutation
observer presence uses mutation logging or SDK SQL diagnostics. Factory presence
depends on SDK SQL diagnostics. SDK noop is a separate operation-observation
decision. An exception from the optional SDK capability is contained as absence.

Missing mutation intent fails before observer, executor and factory callbacks.
Typed provider errors and provider/metadata exceptions retain their identity;
already-created work is stopped on exceptional selection or allocation-domain
rejection. Unpolled cancellation creates no provider or factory work. Pending
work stops before Context memory is reclaimed.

## Evidence and remaining work

Each profile passes 56 CTest entries, including five new C++ executions,
ten pure Python corruption controls, retained observation/activation checks and
the affected generic completion, foreign-work, intent/trace and logging checks.
Each profile rebuilds twenty-one selected executables. The unchanged original reference separately passes
seven Context observation tests and two statement-factory tests. All 794 Rust
source files remain unchanged. The owned 459,418,477-byte original probe directory
is removed after retaining logs, commands and hashes. Those tests qualify their
own observation contracts; they are not original private-base mutation tests or
a shared differential against the new C++ metadata fixture.

The C++ fixture exercises current configuration combinations, deferred capture,
Pending retention, batch reselection, ambient fallback, typed failures,
exception/cancellation cleanup and actual SQLite persistence/correlation through
a custom metadata store without a UserContext SDK. It also preserves the source's
distinct generic query boundary.

Source inspection also identifies an extra capability read in C++ entity-stream
observer construction compared with the locked stream branch. The C++ stream
passes an already-decided capture flag to a helper that checks the live flag
again; the Rust branch constructs its observer from the saved decision. A shared
changing-capability corpus must establish and qualify the observable effect
before closing that boundary. This slice does not relabel the stream checkpoint
as exhaustive dynamic-configuration acceptance.

The pinned formatter applies and checks 1,957 handwritten C++ files. Exact source
replay, reference/source/input/binary hashes, commands and artifact-lifecycle
measurements are retained in
`measurements/migration/2026_11_23_rust_8_2_0/metadata_statement_factory_checkpoint.json`.
Owned replay and parent material is removed after verification. Stable preset
build directories remain available; no unrelated session or shared cache is
cleaned. The original and focused C++ tests pass on their first executions;
the final candidate adds the SDK/metadata exception cases before the complete
selected-profile runs.

Complete dynamic metadata/privacy and extension boundaries, shared observation
corpora, standalone logging, HTTP/storage and M6/M7 delivery remain required.
The full M0-M7 goal remains active. Leak scanning stays disabled.
