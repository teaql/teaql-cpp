# Generated trusted query metadata observer checkpoint

This implements the [metadata observer plan](m6_query_metadata_observer_plan.md)
against the unchanged Rust 8.2.0 / Generator 4.3.0 references. The component
index is `measurements/migration/2026_11_23_rust_8_2_0/m6_query_metadata_observer_checkpoint.json`.
Complete M6/M7 delivery remains open.

## Actual source boundary

The current generated service executor supplies a trusted, default-disabled
`with_query_metadata_observer` capability. Its callback receives provider
metadata, which may include raw bindings. Ordinary operator SQL logs retain
their independent configuration and safe projections.

The complete 144-input original matrix covers list/count, full/early-closed
streams, diagnostics enabled/disabled, absent/recording/throwing callbacks,
normal/empty/missing-table populations and independently configured executor
clones. It produces exactly 64 callback records and 72 complete SQL records.
The generated C++ execution matches all results, errors, callback choices,
metadata and operator logs after the explicit clock and native-name comparison
described below.

With diagnostics disabled, successful ordinary queries notify with minimal,
unrecorded metadata. Provider errors do not notify in this mode, and typed
streams do not notify. The callback does not force SQL capture. With diagnostics
enabled, callbacks retain the original complete SQL, raw parameters, outcomes
and stream completion/cancellation semantics. The masked School name remains
raw in trusted metadata and masked in operator diagnostics.

## Shared runtime and generated adapter

Exactly one of 497 production owners changes:
`teaql_runtime/include/teaql/runtime/generated_service_executor.hpp`.
The shared adapter combines the persistent callback before the existing
upstream observer, isolates persistent callback exceptions and observes ordinary
successful query results once. Error/cancellation and stream delivery retain
the existing executor owners. Mutation and historical query defaults remain
separate and unchanged. Executors without streaming support remain supported.

Configuring an executor returns a value with its own callback choice. Callback
state is a Context borrow; it does not extend Context lifetime. Same-domain and
Global-to-User borrowing are accepted. A sibling/User-to-Global retention needs
an explicit destination copy and is otherwise rejected, including allocator-aware
copies of an already configured executor. Relocatable callback state can be
explicitly copied through the existing ContextFunction allocator contract.

Only after the runtime regression passed did the current emitter add the thin
derived factory that preserves its generated `ServiceRuntimeExecutor` type.
It delegates to the shared configured-copy constructor. The historical emitter
substitutes an empty template token, preserving its previous implementation.
Its focused Java generation regression passes. Current sealed-fact replay
changes only `support.hpp` and the two source/marker manifests; it does not
claim a fresh original compiler run for the replay itself.

## Ownership and asynchronous execution

The native runtime regression checks independent clones, callback exception
isolation, minimal/explicit metadata capture, Global borrowing, sibling rejection,
explicit callback relocation and Context-close stream cancellation.

A separate actual generated SQLite workflow holds a real connection lease,
leaves an observed query pending, configures a new executor, then cancels the
pending query. It verifies the frozen persistent callback precedes upstream,
the lease becomes reusable, and each executor retains its own callback choice.
A second pending query is cancelled by Context close before callback storage
and every User arena block are reclaimed. All six callback positions and both
cancellation outcomes are checked. This is real provider contention, not a
mock Pending operation.

Native runtime contracts and both generated workflows pass. The same runtime
contract, all 144 generated cases and the complete pending-workflow probe pass
ASan/UBSan; leak scanning stays disabled. Results are retained separately in
the component index.
No physical-device or new MIPS qualification is claimed.

## Complete evidence and bounded comparisons

All raw original/current callback metadata and JSON clock values are retained.
The comparator lexically skips quoted Debug strings, validates the sole actual
statement's structural start/end pair, checks nanosecond ranges and ordering,
and binds those instants to both raw JSON clock fields. It preserves the
unrecorded epoch marker and projects only validated physical execution times.
Timestamp-looking content inside string values remains unchanged.

The agreed native naming rule adapts exactly twelve complete metadata operation
frames and eighteen complete SQL trace frames from `execute_for_count()` to
`executeForCount()`. It does not alter operation-looking string data, query SQL,
parameters, callback multiplicity/order, errors or any other metadata/log field.

Ordinary and optimized Python each pass sixteen valid direct/imported oracle
checks and reject 102 corruptions. Controls cover source bindings, input order,
all result/event/SQL fields, numeric JSON types, raw/structural clock mismatches,
metadata fields and quoted clock/native-name canaries. Source-transition controls
pass six valid checks and reject 46 corruptions in each mode.

The initial original fixture assigned an active root twice after ensure_schema;
its failed run and complete panic outcomes remain failed evidence. Removing
that duplicate fixture assignment yields all 144 actual observations. The first
native unit incorrectly expected SQL without capture; the source observation
corrected that test. A later explicit Result-to-bool test conversion and a
self-import in the new source guard were corrected without changing production
behavior. Their exact preimages remain retained.

Pinned formatting, module/source catalogs and owned artifact cleanup are recorded
in the component index. Catalog checks do not claim a fresh named-module consumer.
The [generated Top-N plan](m6_generated_top_n_plan.md) retains 3,072 declared but
currently unexecuted combinations. Complete configuration/Assist, inherited
dispositions and pending decisions, historical SQL routing, portable evidence
and final installed/module/M6/M7 delivery retain their existing requirements.
