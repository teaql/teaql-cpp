# Bounded SQLite statistical kernels

This is the first step of the [SQLite numerical plan](sqlite_numeric_kernels_plan.md)
under M3. Rust remains fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
It qualifies bounded statistical/bitwise callbacks and their provider bootstrap.
Exact Decimal, modeled-type admission, joined inheritance and complete M0-M7
acceptance remain open.

## Implementation

The SQLite provider now registers `stddev`, `stddev_samp`, `stddev_pop`,
`var_samp`, `var_pop`, `bit_and`, `bit_or` and `bit_xor` as deterministic,
one-argument aggregates. A connection records successful installation once and
shares it across borrowed providers/clones and later UserContexts. Installation
occurs under the existing lease on first native access, before preparing SQL;
neither construction nor unpolled/cancelled work installs callbacks. Preliminary
transaction-lease acquisition preserves parameter-binding error precedence.
Partial registration failure releases the lease and remains retryable.

Moments keep an origin, count, mean and squared-deviation state per group.
Integer high/low-word differences are computed before floating conversion;
adjacent i64 observations therefore remain distinct above 2^53 and at both
integer boundaries. Floating contraction is disabled for this source to retain
the original operation order. No observation vectors are accumulated. Bitwise
state contains one signed integer. All native aggregate storage is fixed-size,
statement-owned, pointer-free and copied through aligned C++ numeric values.
Callbacks cannot throw across the C ABI and use static, value-free errors.

NULL, empty and singleton populations retain distinct source behavior. Moments
reject non-finite REALs, TEXT/BLOB and out-of-range intermediate arithmetic.
Bitwise callbacks accept INTEGER only. This storage-level rule does not yet
qualify modeled Decimal/Boolean admission in SQL compilation.

## Executed evidence

- The unfixed provider fails all 199 canonical inputs with missing-function
  errors. The final provider matches all 199 original observations: 133 result
  sets and 66 explicit errors. Comparison retains SQLite storage class, exact
  decimal i64 text, every f64 bit, NULL, row/group order and error messages.
- The observer calls the original public provider to install functions, then
  queries its connection. All 794 original Rust source files and Cargo.lock
  remain unchanged. All seven original `statistical_functions` tests pass.
- Native passes 26 selected CTest entries. These include four new provider
  contracts, ordinary/optimized differential and corruption gates, the existing
  464-observation SQL executor comparison and relevant schema, binding, decoding,
  transport and transaction-stream regressions.
- Selected ASan/UBSan passes ten entries: the eight new checks plus transport
  and transaction-stream regressions. Leak scanning remains disabled. The
  lifetime contract independently verifies zero increase in SQLite-managed
  live bytes after connection close, zero retained User bytes, a 100,000-row
  aggregate and twenty cancelled/Context-closed grouped streams.
- Imported validators reject thirty corruptions in each Python mode. Three
  malformed CLI/evidence cases cannot execute the supplied observer. A validly
  encoded changed numerical result fails actual comparison.
- Pinned clang-format formats and checks 1,981 handwritten C++ files. Active
  module-path/provenance validation passes; this is not a new module, installed
  consumer, full-suite or MIPS qualification.

The first original-observer run handled only rusqlite runtime errors and rejected
its separate SQL-input error variant for a wrong-arity query. Preserve that
failed observer, report and logs. The corrected observer extracts native code
and message for both driver variants; no original implementation was changed.
An initial C++ observer compile also required its missing Context definition
include; both build outcomes remain recorded.

## Evidence and reproduction

Records live in
`measurements/migration/2026_11_23_rust_8_2_0/sqlite_statistical_kernels_*`.
Read `sqlite_statistical_kernels_checkpoint.json` for exact source transitions,
command/JUnit/binary bindings, original source integrity and artifact sizes.
The predecessor is `historical_logging_routing_source_freeze.json`; only its
provider implementation changes among previously covered production files.
Two new private production files implement the callbacks. Original migration
scripts, expectations and historical logging receipts remain unchanged.

```bash
source scripts/toolchains/activate.sh
cmake --preset native
cmake --build --preset native --target \
  teaql_sqlite_statistical_kernels_8_2_0_tests \
  teaql_sqlite_statistical_kernels_8_2_0_probe
ctest --test-dir build_native_current \
  -R '^migration_8_2_0_sqlite_statistical_kernels_' --output-on-failure
```

Use `run_sqlite_statistical_kernels_oracle.py --report-directory <new-owned-report>`
for a fresh original replay. Its source/target directory is registered for cleanup
at creation and removed after all child processes exit. Both original attempts
reclaim 719,470,992 measured file bytes in total. Observer/control working
directories are also removed. Stable native/sanitizer preset outputs are retained
for reuse, with no shared cache or other-session cleanup.
