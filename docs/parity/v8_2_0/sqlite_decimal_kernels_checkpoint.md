# Exact SQLite Decimal callbacks

This qualifies the second step of the [numerical plan](sqlite_numeric_kernels_plan.md)
against Rust `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It adds native exact
comparison, canonical validation and SUM. Modeled SQL lowering, generated schema
checks, existing-column validation, bindings/decoding and full M3 remain open.

## Implementation and ownership

The provider installs `TEAQL_DECIMAL`, `teaql_decimal_valid` and
`teaql_decimal_sum` on first native connection access under its existing lease.
Registration precedes the bounded statistical callbacks, is shared by borrowed
providers/clones and later UserContexts, and remains retryable after partial
failure. Preliminary transaction-lease acquisition preserves bind-before-lock
failure order. No new scheduler or synchronization mechanism is introduced.

Comparison uses the existing lenient Core parser, with bytewise fallback when
either value is invalid. Canonical validation accepts TEXT only and compares
the parsed signed display with the entire original byte sequence. SUM accepts
TEXT or NULL, reuses the existing exact parser and provider UTF-8 validator,
and preserves static driver/parse/overflow errors without rendering data.

A private Core helper exposes its existing allocation-free exact parser. The
public Result/error API, unsigned inline string carrier and all existing Core
parser/format method bodies remain unchanged. The SQLite adapter adds the
display sign outside that carrier, using fixed stack storage.

SUM has a signed base-2^32 coefficient and observed scale. Its exclusively owned
limb buffer grows with SQLite's allocator, permitting cancellation after
intermediate precision overflow. It imposes no new row-count limit, creates no
private arena and retains no Context values or shared ownership. All-zero input
needs no limb buffer. Scale alignment reserves only its necessary growth bound.
The final value keeps its scale if representable; otherwise only trailing
fractional zeroes may be removed before exact revalidation. Nonzero digits are
never rounded away.

Step failure and finalization both release the limb buffer and clear its native
state. SQLite guarantees finalization after aggregate steps even if execution
aborts; applications must release aggregate substructures themselves. See the
[aggregate callback contract](https://www.sqlite.org/appfunc.html#the_aggregate_function_callbacks).
Statement reset/finalize and Context quiescence therefore complete cleanup before
arena reclamation. No third-party dependency is added.

## Executed evidence

- The original public-provider observer matches 233 canonical cases: 192 result
  sets and 41 explicit errors. Preserve TEXT and scale, signed boundary values,
  NULL, grouped ordering, comparison results and exact error messages. All four
  original Decimal tests pass with 794 Rust source files and Cargo.lock unchanged.
- The pre-implementation provider reports missing functions/collation for all
  233 inputs. The first implementation matches 217/233; sixteen differences
  expose omitted negative display signs. Preserve that implementation, every
  mismatch and the initial CTest report. The corrected adapter matches 233/233.
  This fixes C++ adapter use of the unsigned carrier, without changing its Core
  contract or the original expected results.
- Native passes 37 selected CTest entries: nine new Decimal checks, the eight
  bounded-kernel checks, thirteen retained SQL executor checks, five provider
  regressions and two Core Decimal/inline-carrier units. The 199 bounded-kernel
  observations and 464 SQL executor observations remain exact.
- Selected ASan/UBSan passes eighteen entries: both kernel groups and native
  transport. Five Decimal contracts cover lazy/retryable registration,
  intermediate/final precision, late invalid data, stream/Context-close cleanup,
  native interruption and forced coefficient-growth allocation failure. SQLite
  live bytes return to their prior value after each lifetime/fault fixture.
  Recovery queries prove that failed/interrupted work releases its connection.
  Final leak scanning remains disabled.
- Imported helpers reject thirty-one corruptions under ordinary and optimized
  Python in both candidate profiles. Three invalid CLI/evidence cases cannot
  execute an observer. Actual comparison rejects a validly encoded changed
  Decimal result. Pinned clang-format formats/checks 1,986 handwritten C++ files.
- Native API probes/tests explicitly use the pinned SQLite include/library
  target. The initial new interruption-test callback returned bool instead of
  the required int; its compiler diagnostic and successful correction remain
  recorded. No production kernel compiler error was involved.

Active module-path/provenance verification passes. No new module, installed
consumer, full-suite, MIPS or physical-device qualification is claimed here.

## Records and reproduction

Read `sqlite_decimal_kernels_checkpoint.json` in
`measurements/migration/2026_11_23_rust_8_2_0/` for exact source transitions,
commands/JUnit/binaries, source integrity and measured artifact sizes. Its
predecessor is `sqlite_statistical_kernels_source_freeze.json`. Existing Core
and provider files change through the recorded transition; the bounded callback
implementation, previous observers/expected results and historical gates remain
unchanged. The registration CMake update also pins the earlier native probes'
SQLite headers explicitly.

```bash
source scripts/toolchains/activate.sh
cmake --preset native
cmake --build --preset native --target \
  teaql_sqlite_decimal_kernels_8_2_0_tests \
  teaql_sqlite_decimal_kernels_8_2_0_probe
ctest --test-dir build_native_current \
  -R '^migration_8_2_0_sqlite_decimal_kernels_' --output-on-failure
```

`run_sqlite_decimal_kernels_oracle.py --report-directory <new-owned-report>`
replays the original in a registered temporary source/target directory, removed
after every child exits. The original run reclaims 359,743,347 measured file
bytes. Observer/control and source-replay directories are removed. Stable
native/sanitizer preset outputs remain for reuse; no shared cache, database,
other-session artifact or service is cleaned.

Continue step 3 with SQLite-specific aggregate/expression admission, exact
schema generation and existing-column validation, then typed binding/decoding
and runtime execution. Joined inheritance, metadata/ledger work, generator
delivery, wider audits and every other open M0-M7 exit remain required.
