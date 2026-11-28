# SQLite Decimal SQL, schema and typed execution

This is a selected step-3 checkpoint of the
[numerical migration plan](sqlite_numeric_kernels_plan.md), at Rust 8.2.0
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It follows the
[native callback checkpoint](sqlite_decimal_kernels_checkpoint.md).
M3 and the complete M0-M7 migration remain open.

## Responsibility and ownership

The shared SQL compiler dispatches comparison operands through a dialect hook,
preserving operand compilation, binding order and privacy scopes. Its default
implementation preserves generic SQL and copies foreign allocations into the
explicit destination. SQLite recognizes actual Decimal variants and modeled
Decimal columns; ordinary integers, floating values and numeric strings alone
do not select the Decimal comparison domain. Exact comparisons use TEXT casts
and `TEAQL_DECIMAL`. Inexact peers fail explicitly after the same compilation
and binding steps as the reference.

The SQLite dialect lowers direct Decimal SUM to `teaql_decimal_sum`, retains
exact MIN/MAX and counts, and rejects unsupported modeled aggregates and
indirect Decimal expression aggregates. Statistical operands retain their
logical type through the existing compiler and decoder owners. This does not
combine the provider, SQL executor and runtime layers.

New Decimal columns use `DECIMAL_TEXT`, `TEAQL_DECIMAL` collation and the canonical
`teaql_decimal_valid` CHECK. Existing NUMERIC, DECIMAL and plain TEXT declarations
are rejected rather than rewritten. Schema admission inspects the actual
comparison collation and tokenized column CHECK, without accepting matching
phrases in strings, comments, another column or a weakened nested predicate.
Missing collation/validation requires an explicit migration. Public Context
schema execution retains its transaction: rejection rolls back newly added
columns and restores autocommit.

The provider decodes declared `DECIMAL_TEXT` as Decimal and keeps existing raw
NUMERIC/DECIMAL behavior. The ordinary SQLite SQL executor restores modeled
Decimal aggregate aliases from exact TEXT/integer carriers, preserving NULL and
rejecting missing aliases, invalid values and inexact types. The statistical
decoder retains its independent plan. No provider guesses logical types from
alias spelling. Typed field streams and early close use the existing cursor and
Context cleanup paths.

All dynamic compiler, schema, row and decoder state belongs to its explicit
GlobalContext or UserContext. The default comparison hook supports an explicit
destination copy; value wrappers and streams do not extend Context lifetime.
Native statements are finalized before arena reclamation. No dependency is added.

## Executed evidence

The unchanged original public APIs supply 584 canonical observations: 399
successful outputs and 185 explicit errors. These include 392 expression
comparisons/functions, 78 modeled aggregates, eight order expressions, 48 schema
compiler cases, sixteen schema admissions, twelve raw decoding cases and thirty
actual runtime executions. Quoted and Unicode physical columns, relation-based
owner-grain statistics, grouped SUM/MIN/MAX/count, HAVING/order, precise inserts,
field streams and early cancellation are included.

Seven selected original Decimal tests pass with all 794 original Rust source
files and Cargo.lock unchanged. The observer uses public UserContext schema
execution, not the reference's private test-only DDL helper. It removes only its
explicitly owned bootstrap log after all Contexts are destroyed. The existing
SDK exclusion permits exactly one complete original telemetry startup notice;
candidate stderr and arbitrary or repeated original diagnostics are rejected.

The earlier 548-case run matched 539 cases and exposed nine aggregate values
returned as Text instead of Decimal. Preserve those observations and the
original expected values. Correcting SQL-executor hydration and adding 36
ordinary-type controls yields 584/584 matches under ordinary and optimized
Python. Four new native contracts cover comparison failure order and destination
copies, schema rollback, typed cursor cleanup and exact aggregate hydration.
Imported controls reject 29 corruptions, three invalid reference inputs before
candidate execution, and an actual changed typed result; six subprocess controls
qualify the precise stderr boundary.

The expanded native selection passes 66/67. Its one failure is the unchanged
historical `original_sql_executor_contracts` fixture, which reaches the current
statistical-order guard; it is retained as an unmigrated historical gate, not a
passing current or historical qualification. An isolated rebuild of all 468
parent production files and six hash-bound package assemblies reproduces the
same guard with the fixture unchanged from C++ 0.1.0. This failure predates this
integration change; it is not evidence against or acceptance of the new path.
The new eight checks, both retained
kernel corpora, all 464 statistical-executor observations and the other selected
SQL/provider/Core regressions pass. Selected ASan/UBSan passes 36/36 with final
leak scanning disabled. This is not full-suite, installed-module, MIPS or physical
device acceptance.

## Records and remaining work

Structured commands, source transitions, original runs, initial differences,
JUnit outcomes and artifact ownership are recorded in
`measurements/migration/2026_11_23_rust_8_2_0/sqlite_decimal_integration_checkpoint.json`.
The predecessor is `sqlite_decimal_kernels_source_freeze.json`. Retained gates
and expected results are not edited to hide a changed contract.

```bash
source scripts/toolchains/activate.sh
cmake --preset native
cmake --build --preset native --target \
  teaql_sqlite_decimal_integration_8_2_0_tests \
  teaql_sqlite_decimal_integration_8_2_0_probe
ctest --test-dir build_native_current \
  -R '^migration_8_2_0_sqlite_decimal_integration_' --output-on-failure
```

Original source/target directories and observer/control directories have
registered cleanup. The original attempts reclaim 1,828,969,476 measured file
bytes, and the successful parent fixture replay reclaims 363,686,020 bytes.
Retain compact source revisions, hashes, commands and outcomes; reuse the
committed native/sanitizer build directories. No shared cache or other-session
output is removed.

Joined inheritance, wider statistical population/governance obligations,
historical observer routing, generator delivery and every other unfinished stage
remain required. Adjacent strict Boolean and non-finite REAL binding/decoding
changes retain their separate M1/provider scope. This checkpoint does not
establish complete scalar/provider or Rust 8.2.0 parity.
