# SQL, audit and basic operation logger routing

This partial M5 checkpoint follows the [routing plan](runtime_logging_routing_plan.md)
against Rust 8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
It builds on the qualified Context logger assembly. The complete M0-M7
migration remains active.

## SQL and diagnostic ownership

SqlExecutionCorrelation and SqlTelemetryState preserve the SDK-neutral identity
and mutation-lineage payload in the data-service layer. The rare payload stays
outside ordinary SqlLogContext frames. C++ uses a registered arena payload and
a scoped value wrapper; the arena runs destruction and the wrapper cannot keep
its Context alive. Context copies recursively own correlation and lineage text
in the destination domain and isolate mutable state. Plan templates discard the
execution telemetry payload. Value equality compares the payload contents.

RuntimeDiagnosticEvent and RuntimeTelemetry's records_sql_diagnostics and
record_diagnostic protocols provide the independent diagnostic destination.
Retaining implementations explicitly copy events into their own Context.
No SDK or network exporter is added.

Context metadata logging now preserves request-owned comments when request
ancestry exists. Unified history uses business ancestry when available rather
than replacing it with the physical SQL path. The final metadata's audit-reason
frames replace stale mutation lineage on a private telemetry copy. Privacy
projection scrubs that lineage and request trees along with existing SQL/intent
fields. The private safe-reprojection fingerprint includes telemetry state so
retargeted correlation or lineage cannot reuse an unrelated safe alternative.

Ordinary SQL output uses the Context-bound RuntimeLogger, including safe SQL,
outcome-based severity, integer microseconds, request/physical traces, omission
reason, result counts and available physical trace identity. It does not infer a
physical identity from the UserContext trace label. Sensitive SQL output keeps
its separately selected, acknowledgement-controlled debug destination.

Diagnostic export runs independently of local SQL retention. Metadata adapters
and transaction query requests preserve capture/observer intent when a telemetry
provider requests diagnostics with local logging disabled. Export contains safe
SQL, intent, traces, request tree, current mutation lineage and exact correlation.
Elapsed/affected-row diagnostic attributes follow the reference's signed limits.
Provider capability and diagnostic callbacks fail open and cannot free active
Context storage. Trusted final logging during existing Context quiescence does
not attempt to start another work pin.

## Audit and basic operation records

Runtime audit projection explicitly disables plaintext upgrade. Raw/custom sink
ordering and rejection remain intact; a customer-owned safe sink retains its
existing acknowledgement semantics. Successful ordinary audit output uses model
mask fields, truncation and credential protection. The independently selected
audit debug destination remains separate, including the source's behavior when
the legacy ordinary endpoint is off. Transaction enqueue/commit delivery is
unchanged.

UserContext operation scopes now compose local logging with the configured SDK
delegate. The logger is a checked Context borrow; scoped payloads and native SDK
cleanup belong to the request domain. Completion writes the local record before
forwarding success/failure and optional completion attributes. It records a
stable error category and actual delegated correlation without serializing
arbitrary operation metadata. Completion and native cleanup happen once. Closing
an uncompleted scope does not invent a successful result. A broken ordinary
destination cannot replace successful SQL/audit delivery or suppress SDK finish.
Cancellation and mixed error-type categorization use the 8.2.0 precedence.

The retained standalone LogManager entry points and complete historical logging
gate remain separate work. This checkpoint changes Context routing and separates
sensitive audit delivery without claiming full standalone 8.2.0 migration.

## Evidence and remaining owners

The public Rust observer executes transaction-owned queries through a controlled
metadata provider and sends real Context audit events. It does not patch private
production methods or claim a live SQLite run. The complete 45-case corpus
covers SQL outcomes/operation kinds, logging/diagnostic switches, absent physical
identity, request ancestry, audit acknowledgement/rejection, json/human output
and destination failure. All 45 scoped observations match after basic local
operation routing; the initial 35/45 report retains the missing-operation defect.

The exact excluded standard-telemetry startup notice remains in original
evidence and has the already documented explicit scope classification. Other
diagnostics, record bodies and files remain observable. Earlier public logger
corpora remain separate. Native tests additionally cover provider capture flags,
scrubbed request trees, source isolation, sink retention after User destruction,
reentrant close rejection, delegated correlation/completion attributes, once-only
cleanup and shutdown logging. Ordinary/optimized gate controls reject corrupt
receipts, corpora and CLI input before candidate execution.

Evidence uses the `runtime_logging_routing_` prefix in
`measurements/migration/2026_11_23_rust_8_2_0/`. Read the qualification receipt
and JUnit for completed profile outcomes: native 75/75 and ASan/UBSan 75/75,
with final leak scanning disabled. All 45 public routing observations match
within the explicit scope. The unchanged original executes 31 parent logger
tests and 14 nested process workers. Retained failures include the original
missing local-operation records and a work-pin rejection of trusted final
logging during quiescence. Structure checks do not establish semantics.

Typed-error classified scopes and no-SDK inline result observation, generated
list/request/stream poll/cancel ownership, physical statement-scope capture,
remaining telemetry callback contracts and stream lifecycle still require their
shared owners and acceptance. Umbrella/module exports, installed consumers,
the complete historical logging transition and the deferred broad native audit
remain open. Full M5/M0-M7, a new release, MIPS/QEMU and physical-device
acceptance are not claimed.
