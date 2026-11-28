# SQLite numerical kernels

This continues M3 of the [8.2.0 migration](../../migration_8_2_0_plan.md).
The exact Rust reference is `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
SQL generation, provider callbacks and runtime governance remain separate owners.
Completing an individual step does not complete M3 or the M0-M7 migration.

## Implementation order

1. Implement the bounded kernels from
   `teaql-provider-sqlite/src/statistical_functions.rs`: sample/population
   variance and standard deviation, their aliases and signed integer bitwise
   aggregates. Install them lazily on the first native connection access under
   an acquired provider lease, before statement preparation. The transaction
   lease may precede parameter binding; that preliminary acquisition must not
   install callbacks or change bind-before-lock failure order. Share successful registration across
   provider clones and subsequent UserContexts. Release the lease on registration
   failure and allow a later retry. Construction and unpolled operations remain
   lazy. Qualify native results against public calls into unchanged Rust source,
   retain the original seven unit tests and exercise cancellation/resource
   cleanup with selected ASan/UBSan checks.
2. Implement exact Decimal collation, canonical validation and summation from
   `decimal_functions.rs`. Preserve 96-bit values, scale, exact parsing and
   final overflow. Intermediate sum accumulation must permit cancellation
   without order-dependent overflow or rounding. Choose an explicitly owned
   accumulator without adding a multiprecision dependency or a private query
   arena. Qualify invalid storage, privacy, precision boundaries and cleanup.
3. Integrate SQLite-specific Decimal SQL lowering, schema affinity/constraints,
   binding/decoding and modeled statistical-type rejection. Exercise real
   owner-grain/runtime queries, groups, relations, HAVING and transaction/stream
   paths. Preserve existing SQL/executor/governance qualification and record
   exact source transitions. Joined inheritance and the other M3 responsibilities
   retain their independent acceptance requirements.

## Bounded callback state

Use SQLite's statement-owned aggregate scratch allocation, with fixed-size
numeric state per group. It has no pointers to Context values, growing row
buffers, hidden caches, C++ heap owners or lifetime-extending borrows. Copy the
trivially copyable state between SQLite's byte storage and aligned automatic
values; do not assume a C++ object already exists in the native buffer. Destroy
or reset statements before their owning Context resources and arena blocks.
SQLite documents zero-initialized aggregate storage and reclamation at the end
of aggregate execution in its [aggregate-context API](https://www.sqlite.org/c3ref/aggregate_context.html).

Callbacks cannot throw across the C ABI. Errors use static messages without
rendering input values. NULL is ignored; sample results require two observations;
population results require one. Reject non-finite REALs and invalid storage
classes. Center integer observations using high/low words before floating
conversion, preserving adjacent values above 2^53 and at both i64 boundaries.
Match the reference's floating operation order and disable contraction for this
implementation source. Bitwise aggregates accept INTEGER only and distinguish
empty populations from a zero result.

Registration is per connection, arity one, UTF-8 and deterministic, following
SQLite's [application-defined function API](https://www.sqlite.org/c3ref/create_function.html).
Registration occurs under the existing owner-thread lease and introduces no
new synchronization or scheduler. A failed partial installation is retried;
successful installation is not repeated while later cursors are active.

## Acceptance boundaries

### Exact Decimal implementation

Step 2 retains `TEAQL_DECIMAL` comparison (lenient Decimal parsing with bytewise
fallback), canonical TEXT validation and `teaql_decimal_sum` exact TEXT/NULL
admission. Expose the Core parser's existing exact, allocation-free path through
a private helper; retain the public Context-owned Result/error API unchanged.
This avoids creating a Context or allocating diagnostic objects inside native
callbacks. Reuse the provider's pure UTF-8 validator and preserve driver error
messages without rendering data.

Use a signed, growing base-2^32 coefficient with scale alignment. Input Decimal
values remain 96-bit, but intermediate addition must not impose that limit or a
new row-count bound. SQLite-allocated limb buffers belong exclusively to native
aggregate state. They are freed on step failure and finalization, including
statement reset, interruption and Context-close paths. There is no extra arena,
default C++ allocator or shared owner. SQLite guarantees finalization after a
step even when execution aborts; its [aggregate callback documentation](https://www.sqlite.org/appfunc.html#the_aggregate_function_callbacks)
requires applications to release associated substructures there.

At finalization, preserve observed scale if the coefficient fits 96 bits. On
overflow, remove only trailing fractional zeros, then retry exact representation;
never round a nonzero digit. NULL-only populations remain NULL and numeric zero
retains its observed scale. Register Decimal callbacks lazily under the same
native-connection guard as moments, with a separate successful-installation flag
during this staged migration. Native callback and collation operations cannot
throw across the C ABI. No dependency is added.

Qualify the unchanged original four Decimal tests and canonical cross-provider
inputs, including noncanonical/exact parsing, scale alignment, cancellation,
signed cancellation after intermediate overflow, schema CHECK/collation use,
invalid storage/UTF-8, explicit errors, precision and native allocation cleanup.
Retain the bounded-kernel and related Core Decimal regressions. Step 3 still owns
modeled SQL/schema generation, bindings/decoding and complete runtime acceptance.

### SQL and stored-value integration

Step 3 retains the full Decimal SQL/storage scope:

1. Add the source's provider-neutral comparison-operand SPI, with an unchanged
   default implementation. Invoke it in binary comparisons, BETWEEN and every
   IN operand at the same binding/error points as Rust. Preserve field-aware
   binding provenance and partial parameter state on rejection. SQLite restores
   exact TEXT collation through its own comparison/order/statistical overrides.
2. Lower Decimal SUM through the exact callback; preserve COUNT/COUNT DISTINCT,
   MIN/MAX and source rejection of unsupported functions and indirect Decimal
   expression aggregates. Do not approximate AVG or moments with REAL casts.
3. Generate DECIMAL_TEXT declarations with the actual quoted column, collation
   and canonical CHECK. Validate existing declared type/precision/nullability,
   actual non-indexed comparison collation and the column's tokenized CHECK.
   A phrase in a comment, SQL literal, unrelated column or nested permissive
   expression is insufficient. Reject legacy NUMERIC storage explicitly and
   preserve schema transaction/audit ordering and rollback. No destructive
   data rewrite or automatic reinterpretation is authorized.
4. Recognize DECIMAL_TEXT in physical decoding, retain the source's existing
   NUMERIC/DECIMAL raw-query boundary and qualify existing exact TEXT bindings.
   Exercise actual schema/bootstrap, compiled filters, ordering/grouping,
   typed aggregates and layered execution through their existing runtime owners.
5. Compare public calls into unchanged original source and its selected exact
   Decimal tests. Retain both kernel corpora, SQL executor evidence, Context
   ownership/cancellation and relevant native/sanitizer checks. Keep original
   scripts and receipts; bind any active source/test transition explicitly.

Use the public UserContext schema provider in the original observer; the private
`#[cfg(test)]` DDL helper is not an application API. Adjacent non-finite-number
and strict Boolean decoding/binding changes remain separate M1/provider
responsibilities; Decimal integration does not establish their acceptance.
Joined inheritance and all other M0-M7 obligations remain required.

The first step proves bounded kernels and provider registration only. It does
not establish exact Decimal storage/aggregation, modeled-type admission,
inheritance, generator delivery or complete SQLite parity. GBK remains an
explicitly unsupported optional extension under the agreed scope. No database
driver, encoder, HTTP/cloud SDK, telemetry exporter or other runtime dependency
is introduced.

Retain canonical inputs, typed integer results and exact f64 result bits, error
messages, source hashes and original/candidate observations. Validate positive
and corrupted evidence under ordinary and optimized Python, including imported
helpers. Disposable Rust source/target directories have registered cleanup;
reuse the committed native and sanitizer output directories. Keep compact
evidence and remove owned disposable binaries after consuming their results.
