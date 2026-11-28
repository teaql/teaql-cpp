# Statistical SQL executor dispatch and cursor decoding

This checkpoint follows the [Core plan](statistical_plan.md) and
[shared SQL compiler](statistical_sql.md). It implements the SQL executor's
responsibility. Runtime population governance, numerical provider kernels,
inheritance and the complete M0-M7 migration remain open.

## Source and execution boundary

The reference is Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`, particularly
`teaql-sql/src/executor.rs`, its diagnostic owners, the data-service request and
stream contracts, and the SQLite transport. Production reference sources are
unchanged. Direct executor acceptance does not establish UserContext Policy
admission or generated application acceptance.

`SqlExecutorState` now collects registered descriptors for the complete
statistical request graph, including nested expressions. Unknown entities and
incompatible routes fail before transport invocation. The statement metadata
snapshot belongs to its explicit compilation destination. The Core plan keeps
its additional exact descriptor route check; statement-level normalization of
empty/default routes does not waive that check.

Statistical result requests build one decoder plan and compile with complete
metadata. Nested statistical membership receives the same metadata while its
outer ordinary result keeps ordinary row labels. Both paths bypass the
ordinary normalized-binding cache. Ordinary requests retain that cache and its
existing explicit Context ownership. Diagnostic intent compilation uses the
same schema-aware dispatch.

## List, cursor and transaction behavior

- List execution decodes internal SQL labels into logical scalar/nested fields
  before reporting success. A decoder failure is a persisted-record error,
  distinct from compilation and transport errors.
- Native cursor mapping decodes each chunk, preserving its index and final
  marker. A failed decode cancels the cursor before delivering the error.
- Transaction list and buffered transaction streams use the same statistical
  dispatch and decoding. Transaction streams retain their existing buffering
  and borrow rules; this change does not claim a native transaction cursor.
- Successful list metadata returns with the result without duplicate observer
  delivery. Failure/cancellation observers and cursor diagnostics keep their
  original delivery boundaries and count only delivered logical rows.
- Dynamic-field streams retain the source's separate compilation/provider path;
  this checkpoint does not claim statistical DTO decoding for that entry.

The optional decoder plan is allocated only for statistical result requests.
It belongs to the operation/cursor Context. No ordinary wrapper prolongs that
Context. Pending native work is cancelled before diagnostic delivery and arena
reclamation. Explicit fault tests disable the default PMR resource and verify
that closing a UserContext returns its complete user-arena byte count to the
pre-request value.

## Evidence and remaining work

The shared execution corpus exercises list, native stream, transaction list and
buffered transaction stream. It covers independent populations, parent/root
bounds, nested membership, NULL/empty results, parameter reuse, sensitive fields,
route/metadata failures, capture switches and early close. Results include
logical rows, exact chunk boundaries, diagnostic counts/outcomes and source
request immutability.

The [original receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_execution_original/report.json)
records 30 unmodified provider roll-up tests and 464/464 matching public-executor
observations: 412 successful real SQLite executions and 52 explicit errors.
These are four execution paths over shared query inputs, not 464 distinct
business scenarios. The owned original source/build tree was removed after
retaining its commands, hashes and outcomes; shared Cargo caches were untouched.

The [checkpoint qualification](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_execution_qualification.json)
records 35/35 selected native, 27/27 ASan/UBSan and 3/3 independent module/import
checks. Native acceptance includes ordinary/optimized corpus replay and imported
validation/corruption controls. Formatting passes for 1,903 handwritten C++
files. Earlier Core/compiler receipts retain their original scope and identities.

The initial lifetime fixture left a stack-owned query's Context-backed
containers alive after closing that Context. ASan detected the fixture's late
destruction; the corrected fixture registers the query through
`user_context.make<SelectQuery>()`. The independent module fixture also adds
its explicit standard exception header. The retained
[diagnostic record](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_execution_initial_diagnostics.json)
and hash-checked fixture patch preserve both failures. Production source and
original outcomes were unchanged by these corrections.

Next, preserve the new request-scope and operation abstractions through runtime
preparation, scope and authorize every statistical population/membership, and
wire EntityDataService's statistical result path. Provider exact Decimal,
bounded statistical/bitwise kernels, joined inheritance and generated delivery
still require their own implementation and acceptance.
