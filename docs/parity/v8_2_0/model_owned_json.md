# Model-owned JSON migration

The target is the locked Rust 8.2.0 `entity_json` module and its generated model
definitions. This M1 capability remains in progress. The existing Context JSON
reader and the [Binary slice](binary_value_sqlite.md) are separate contracts.

## Qualified traversal foundation

`EntityJsonTraversal` now supports an explicit strict-wire mode alongside legacy
presentation. It records Cycle, Limit and DynamicPropertyCollision failures.
Cycle identity is the active entity/address pair, not a database ID. Node
accounting spans the entire serialization and saturates at the native size
limit. A limit failure takes precedence over a simultaneous cycle; leaving a
path does not clear a recorded failure. Rejected entries still require their
matching leave. The legacy hard expansion cap remains 128.

Path storage and copied names belong to the supplied allocation domain. The
guard never changes the entity ledger or extends a Context lifetime. The strict
factory does not validate model limits: like Rust's low-level constructor, a
zero budget immediately fails on entry. The model configuration performs its own validation, independently of this
low-level constructor.

The error type is exported through the header namespaces and `teaql_core` named
module. The independent module consumer includes the standard headers it uses;
its initial missing `<optional>` comparison failure and corrected build are
retained. This is a consumer include requirement, not a runtime fallback.

Six focused cases and the existing JSON graph allocation regression passed in
both native and ASan/UBSan profiles: 7/7 each, with leak scanning disabled. One
isolated module-import case passed. Four additional assertions against the
unmodified exact Rust core crate also passed. Formatting covered 1,834
handwritten C++ files. These checks qualify the traversal foundation only.

## Implemented model and codec

The runtime retains `Field`, `Kind`, `Definition`, `Limits`, `Model` and
structured `Error` as separate responsibilities. Construction validates entity
and field uniqueness, required ID/version roles, naming-profile collisions,
relation targets, record keys and reference detail keys.

Model dictionaries are immutable registered objects. Trusted RuntimeModule
assembly can lend a Global dictionary to separate UserContext wrappers; their
options and entity ledgers remain independent. An explicit allocator copy
across domains deep-copies the dictionary. Ordinary wrappers remain checked
borrows and never extend Context life. Output values and errors belong to the
destination arena; retention after close requires an explicit destination copy.

Bounded wire input keeps object members in original order, including duplicates
and escaped aliases. It shares the existing JSON lexer, Unicode validation and
numeric conversion. The ordinary presentation JSON parser retains its
historical last-member behavior. The wire policy rejects duplicate native,
rendered and arbitrary JSON members before hydration can erase that evidence.

The codecs retain JavaScript-safe numeric input, full-width ID/Long strings,
exact Decimal text, modeled 32-bit Integer, finite Float/Double, strict dates,
nanosecond Time text and millisecond RFC3339 DateTime. The shared timestamp
parser also accepts the locked reference's Unicode-minus timezone form. The
model precheck now preserves that behavior. Precision loss and out-of-range
output receive explicit errors. `Kind::Json` accepts actual JSON; typed Binary,
Decimal and temporal dynamic values do not silently become untyped data.

Serialization reads the actual selected typed carrier. It preserves omission,
NULL, empty collections, foreign IDs, selected reference details and inverse
to-one relations. Reference detail identities must agree with their foreign
keys. Missing typed carriers, cycles, collisions and resource limits fail
explicitly without a presentation fallback or a partial graph. Context entry
points reject a missing model before parsing input. Hydration uses the existing
shared decoder and produces presentation objects, not authoritative editing
snapshots or Save authorization.

Canonical business locations remain separate from escaped JSON instance paths.
Errors expose codes and expected kinds without echoing rejected values. Synchronous
carrier callbacks cannot close active source, schema or destination arenas.

Default limits are 16 MiB of wire text, depth 64 and 100,000 nodes. Model limits
require positive budgets and depth at most 64. Parsing checks budgets before
constructing each node. Serialization checks traversal and output budgets; its
final byte check follows JSON rendering, as in Rust. The arena's independent
byte budget governs allocations rather than making max_bytes a peak-memory cap.

## Qualified runtime checkpoint

The formatted native selection passed 29/29: 19 new runtime contracts, two
acceptance-gate controls and eight affected existing regression/fixture checks. Input byte, depth and node bounds
have independent exact-boundary positive and first-rejected-value tests. Output
byte/node bounds, real typed graph hydration, ledger isolation, Context expiry,
explicit retention and callback-time close rejection have focused coverage.

All 18 original entity_json unit tests passed against the unmodified locked
Rust runtime. A public-API oracle using the original typed model fixture also
matches 732/732 round trips and structured errors across three naming profiles.
The three initial Unicode-minus timezone mismatches are retained in
`model_json_unicode_offset_before.json`. Their correction changes the strict
precheck; it does not alter the shared timestamp parser or weaken comparison.

The comparison gate preserves Boolean/numeric types, signed zero, exact error
members and property/index location segments. It rejects malformed/duplicate
harness JSON, nonfinite numbers, missing responses, bad exit codes and invalid
corpus/response shapes. Imported and CLI controls pass under ordinary Python,
`-O` and a nonzero PYTHONOPTIMIZE. The temporary-directory failure control also
preserves the original setup error and truthful cleanup evidence.

The focused ASan/UBSan selection passed 24/24 with leak scanning disabled. All
732 reference inputs also matched the sanitizer executable. Two independent
named-module consumers passed: model codec lookup/execution through
`import teaql_runtime` and the preceding traversal API through `import teaql_core`.
Formatting apply/check passed for 1,846 handwritten C++ files.

`model_json_native.json`, `model_json_sanitize.json` and
`model_json_modules_native.json` retain exact source hashes and case outcomes.
`original_model_json_tests.json` records 18 successful unit tests against the
unmodified original runtime. `model_json_differential.json` records all 732
shared public-API comparisons; formatted native and sanitizer replays bind to
those exact original outputs. The initial Unicode-offset mismatch is retained
in `model_json_unicode_offset_before.json`. Earlier traversal receipts remain
their historical checkpoints.

To repeat the public-API comparison after building the native test target,
source scripts/toolchains/activate.sh and run:

```sh
python3 tests/migration_8_2_0/run_model_json_oracle.py --cpp build_native_current/teaql_model_json_8_2_0_tests --record-directory measurements/migration/2026_11_23_rust_8_2_0
```

The runner retains exact reference, dependency, fixture and corpus identities;
it creates an owned temporary Cargo workspace, waits for compilation and probe
completion, and removes its disposable artifacts. Shared Cargo caches and
reference sources remain intact.

## Remaining migration work

The C++ fixture is handwritten runtime acceptance. Existing generated entities
do not gain a strict typed carrier or model definition merely by linking this
runtime. Generator 4.3.0 adapter/model emission and Assist delivery remain M6
work. Locked macro/generator responsibilities still need their complete source
ledger and generated acceptance. This component does not close remaining M1
request/ID-root responsibilities or M2-M7.

Original commands, hashes, failures, outcomes and cleanup details are retained
in the [measurement directory](../../../measurements/migration/2026_11_23_rust_8_2_0/).
