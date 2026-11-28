# Classified query and mutation requests

This partial M5 implementation follows the
[request observation plan](runtime_operation_observation_plan.md) against Rust
8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. The preceding
[activation checkpoint](telemetry_activation.md) remains separate evidence.
The complete M0-M7 migration remains active.

## Classification and local output

The RuntimeError overload classifies the variant without formatting its payload.
Check, RequestIntent and DynamicField map to validation; Policy to authorization;
OptimisticLockConflict to conflict; SqlCompile and Transaction to provider.
Other variants, including AuditAfterCommit, map to internal. DataServiceError
delegates Runtime variants and maps Entity to validation and Executor to provider,
regardless of the concrete executor error's message or native type name.

ClassifiedRuntimeScope owns an operation-specific category slot in UserContext.
It delegates activation and finish to the existing fail-open scope. The local
record consumes the slot while the SDK retains its fixed query_error or
mutation_request_error identifier. The internal/unknown override retains the
reference's fallback behavior. No category is stored as shared Context state or
added to SDK attributes. Scope and slot must have identical allocation domains.

The disabled-SDK path writes a local operation record only after a returned
Result. Success omits error_code; both outcomes omit trace_id. It creates no SDK
scope and does not invoke the entity-name factory. It does not claim that the
C++ async wrapper itself allocates nothing: its state belongs to UserContext.
SDK records keep the independently qualified nullable error/correlation fields.
Destination failure cannot replace the business result. Neither path includes
the private error message, audit reason or arbitrary operation attributes.

## Request and resource boundaries

RuntimeRequestObservation surrounds each poll and restores activation before a
result or suspension reaches its caller. It forwards wakes, preserves typed and
move-only errors, and cancels native child work before completing/releasing its
scope. Unpolled work does not start metadata or SDK execution. An abandoned or
panicking mutation reports the reference's distinct fixed error identifier when
instrumented; abandoned queries and disabled-SDK work invent no returned result.
Context close follows the same resource barrier before arena reclamation.

Request-path selection preserves the source's call boundaries. Direct Context
helpers capture the SDK branch when called. Public async query and ledger-save
entries defer that choice until first poll. AuditedSaveExt captures its branch
at construction. Entity names still remain lazy in every case. Diagnostic query
scoping completes before creating the request observer, preserving rejection
before request execution. Existing inner query/provider, Fix, transaction,
rollback/retry and commit-time audit responsibilities remain separate.

The common query boundary covers ordinary and enhanced lists and separately
supplied relation aggregates. The three audited Save entry functions wrap their
existing graph Fix scope, including the caller-owned executor path. An outer
transaction retains its commit/rollback ownership. Generated list ownership
suppression and physical statement-factory propagation are subsequent owners;
these wrappers alone do not establish their behavior.

## Evidence boundaries

The original runner executes nine unmodified Rust unit tests: typed local
categories with unchanged SDK errors, disabled-SDK output/failure behavior, and
the seven mutation-request lifecycle tests. Those original tests also exercise
generated ownership and statement factories that remain unfinished in C++.
An original test passing is source evidence for those responsibilities, not C++
acceptance of them. No shared differential corpus or complete telemetry parity
is claimed by this checkpoint.

Native contracts cover all seventeen RuntimeError variants, query Entity and
Executor variants, private-message canaries, independent pending requests,
construction/first-poll SDK changes, cancellation, panic, Context close,
cross-domain rejection, move-only errors and logging failure. Separate provider
fixtures exercise the actual public query and audited Save entries; they do not
claim live SQLite execution. Relevant retained SQLite/Save/query regressions
are recorded independently in the selected profile receipts.

The initial native report records a fixture that counted the already qualified
runtime.start header as an operation. The corrected fixture retains the initial
file prefix and inspects records appended by the tested operation. The initial
Rust parser diagnostic retains a successful test with its SDK notice interleaved
in the harness status line. The active parser requires successful command exit,
the exact complete selected names and an authoritative zero-failure summary;
ordinary/optimized direct and imported controls reject corrupted evidence.

Read the runtime_operation_observation qualification, JUnit, source transition,
freeze and artifact lifecycle records under
`measurements/migration/2026_11_23_rust_8_2_0/` for executed outcomes. The selected
native profile passes 193/193 against 43 rebuilt binaries, including the retained
98-test M2 selection and query/Save regressions. ASan/UBSan passes 99/99 against
30 rebuilt binaries. Eleven native request contracts and ordinary/optimized
gate controls are included in those selections. Disposable
reference/replay outputs are removed after compact evidence is retained; stable
native and sanitizer directories are reused. Final leak scanning is disabled.
Generated/physical/stream observation, optional HTTP/storage contracts,
standalone logger migration and complete module/consumer delivery remain open.
Complete query metadata assembly under dynamic SDK/diagnostic reconfiguration
and a shared original/candidate request-observation corpus also remain to be
qualified; the selected SDK-branch tests do not establish those wider contracts.
