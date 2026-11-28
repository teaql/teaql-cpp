# Public in-memory query engine migration

This is M3 runtime work, with fallible public-error responsibilities shared with
M1. Rust 8.2.0 remains locked at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. See the
[memory module disposition](in_memory_scope.md): the public row engine remains
in scope; the private test executor is not a production provider.

## Source contract and implementation order

1. Preserve `InMemoryQueryErrorKind` and `InMemoryQueryError` as distinct public
   types. The five SUM errors identify non-numeric input, mixed floating/exact
   domains, non-finite input, overflow and Decimal precision loss. Errors retain
   field and alias names, never an input row or operand.
2. Make public execution fallible, matching the locked `execute -> Result`
   contract. Maintain explicit destination allocation for consuming and borrowed
   C++ inputs. Do not substitute a silent NULL, floating result or exception-only
   compatibility path for a structured failure.
3. Accumulate exact SUM coefficients before checking the final carrier. Preserve
   signed, unsigned, Decimal and floating domains and the source's precedence of
   errors. Mixed signed/unsigned input promotes to Decimal. Exact cancellation
   must not depend on input order or intermediate Decimal rounding.
4. Use standard C++ integer limbs rather than a new arithmetic dependency.
   Derive an accumulator bound from the 96-bit Decimal coefficient, encoded
   scale range and maximum input cardinality; retain portable 32-bit limbs for
   the MIPS target. Verify ordinary and extended-scale inputs, final overflow,
   exact scale reduction and precision-loss rejection against the source.
5. Preserve exact Decimal/integer comparisons in HAVING and ordering. Implement
   the source's COUNT DISTINCT identities, including NULL/typed NULL exclusion,
   normalized exact numbers and signed floating zero. Preserve existing AVG,
   MIN/MAX and explicitly unsupported aggregate boundaries.
6. Apply filter, aggregation, HAVING, aggregate-result sorting and result paging
   in that order. An error in a contributing aggregate must not disappear merely
   because HAVING or paging would later discard its result. Non-aggregate
   sorting, paging, projection and metadata retain their existing responsibilities.

The shared implementation belongs to the runtime package. Query construction,
SQL compilation and the SQLite provider remain separate. Owner-grain
StatisticalPlan/SQL lowering, bounded SQLite statistical kernels and joined
inheritance remain subsequent M3 work, not implicit acceptance of this slice.

## Consumers and historical evidence

Active native and module consumers must use the fallible 8.2.0 contract. Preserve
5.0.6 oracle corpora, hash-bound historical scripts and the published C++ 0.1.0
checkpoint (`77652acb641c07a42546b4d90240b38bafd92e61`). Historical expectations
must be replayed against that checkpoint or explicitly classified as historical;
they must not be edited into new numeric expectations while retaining a 5.0.6
acceptance label. Add baseline-specific active probes and record any necessary
observer/API source transitions.

Qualification requires exact-source Rust observations, actual candidate results,
typed values/errors, grouping/HAVING/order/page cases, cancellation/overflow and
Context ownership. Use native tests first, relevant lifetime checks for changed
allocation paths and module consumers for changed public declarations. No
performance improvement is claimed without measurement. M3 and M0-M7 remain
incomplete until their complete exits have evidence.

## Implemented runtime responsibilities

`teaql_runtime/src/inmemory_engine.cpp` now returns
`Result<QueryResult, InMemoryQueryError>`. Its successful and error payloads use
the requested destination allocator. The consuming and borrowed overloads retain
their explicit cross-domain copy behavior. Application queries and SQLite
execution do not route through a new in-memory database provider.

`inmemory_sum.cpp` owns exact SUM independently of grouping. A signed-magnitude
coefficient uses 32 portable 32-bit limbs. The largest encoded Decimal scale is
255: aligning a 96-bit coefficient requires at most 944 bits; at most `SIZE_MAX`
contributions add no more than 64 bits on the supported 32/64-bit targets. The
1024-bit accumulator therefore preserves every possible prefix and cancellation
without a bigint dependency or compiler-specific 128-bit arithmetic. Final
conversion, exact trailing-zero reduction and error classification follow the
locked source. No fixed count smaller than the input container's cardinality is
introduced.

Exact Decimal/integer ordering, normalized COUNT DISTINCT keys and aggregate
HAVING/order/page execution share the existing row engine. Identity expressions
delegate evaluation and resolution. Core query/aggregate construction and SQL
lowering independently expose Identity and COUNT DISTINCT; SQLite execution
tests use the resulting SQL. Existing C++ enum values retain their numeric
positions, with new members appended. The new cross-language probe uses named
functions rather than relying on equal enum ordinals.

The source's capability boundaries are intentional: SUM rejects typed NULL as
non-numeric, ordinary COUNT counts it, and COUNT DISTINCT excludes both NULL
forms. AVG remains best-effort floating evaluation. Public row-engine
variance/stddev/bitwise aggregates remain NULL, as in the locked source; bounded
SQLite kernels remain separate M3 work. Errors never retain input rows or
operands. Aggregation failure is observed before HAVING or pagination can hide
the offending group.

## Qualification checkpoint

The isolated Rust run executes 23 unmodified `inmemory_engine` unit tests and
observes 1,114 shared public-API inputs. All 1,114 candidate outcomes match the
original, including exact Value carriers, Decimal scale, all five error codes,
identity evaluation and final result metadata. Source files and the dependency
lock remain unchanged. Only an example target and its observer source are added
inside an owned disposable export. The run removes 445,993,140 bytes of
disposable files after retaining compact source identities and observations.

The initial native C++ selection passes 11/11 after correcting one new test
expectation. `Decimal::MAX + 0.1` is an actual mathematical overflow; the test
now uses `Decimal::MAX - 0.1` to exercise representational precision loss. The
initial failed JUnit output remains retained. No production arithmetic change
was needed for that correction.

Post-format native integration passes 18/18, selected ASan/UBSan passes 12/12
with leak scanning disabled, and independent module/import contracts pass 2/2.
Their separate terminal receipts are `inmemory_native.json`,
`inmemory_sanitize.json` and `inmemory_modules_native.json` under
`measurements/migration/2026_11_23_rust_8_2_0/`. The source snapshot retains 419
production files and 13 additional acceptance inputs; each profile verifies
them unchanged. Module catalog checks cover 1,562 declarations across seven
modules. The pinned formatter has applied and checked 1,881 handwritten C++
files.

Acceptance controls verify complete output, error privacy, exact carrier
distinctions and corrupted inputs with ordinary and optimized Python, including
imported validators. The original oracle also repeats successfully under
optimized Python: 23/23 original tests and 1,114/1,114 typed outcomes. Both runs
produce byte-identical original observations. Four additional negative controls
reject missing candidate binaries and incorrect source commits before building,
using both CLI and imported helpers. Both disposable Rust builds are removed,
reclaiming 891,986,280 file bytes in total; redundant retained observation copies
are removed after their identities and equality are recorded.

The qualified selection does not close M3 or the complete migration. Owner-grain
statistics planning/lowering, SQLite exact/statistical kernels, joined
inheritance, M4 metadata/indexed ledger work, M5 capabilities and M6 generation
remain on their stage exits. M0/M7 must route retained 5.0.6 observers and their
hash-bound gates to the preserved C++ 0.1.0 checkpoint. Their old infallible SUM
expectations must not become active 8.2.0 evidence; a full current-target build
and full-suite acceptance are not claimed by this slice.

See the [remaining M3 work breakdown](m3_remaining_work.md) for the next owners,
ordering and exit evidence. The per-responsibility ledger is
[`inmemory_query_engine_contracts.json`](inmemory_query_engine_contracts.json).
