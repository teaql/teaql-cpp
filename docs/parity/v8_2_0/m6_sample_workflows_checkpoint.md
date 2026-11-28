# Current sample execution, failure and state checkpoint

All 190 retained execution/failure/state inputs now have fresh locked
Generator 4.3.0 / Rust 8.2.0 observations and matching complete C++ results.
A separate automatic-schema input preserves the actual failure and resulting
schema state in both runtimes. No historical expected outcome is reused.

| Observation | Current result |
| --- | ---: |
| Explicit execution/failure inputs | 46 |
| Actual sample invocations | 68 |
| Successful invocations | 44 |
| Expected trigger failures | 24 |
| State/reference/report inputs | 144 |
| Reference choices | 2,304 |
| Scalar conversions | 1,152 |
| Separate automatic-schema inputs | 1 |
| Physical changes after operation Context close | 0 |

The execution fixture retains optional and required dependencies, ordinary and
missing roots, root-query failure, repeated calls, preexisting committed rows,
and actual SQLite insert triggers. Complete reports, errors, historical row
views, all modeled/root/ID-space columns, missing tables, versions and transaction
state agree. Repeated calls use the same operation Context, as in the original.
Runtime and generated owners perform planning, Query, Save and persistence.

## Actual automatic-schema boundary

The authentic relation model's default schema entry creates its tables, then
fails its attempted root write with:

```text
graph write error: Transport error: foreign key mismatch - "platform_data" referencing "profile_data"
```

Both runtimes return that exact error and no root identity. The complete empty
business tables and allocated `platform` ID-space row remain identical after
Context close. This is an observed failure boundary, not successful automatic
schema initialization for this model. Its full outcome stays in the original
47-case relation record; the native execution and schema scopes are a verified
disjoint partition of that complete record. No outcome is dropped or normalized.

## Ownership and state helpers

The public generated state alias exercises actual runtime SampleDataState,
SampleDataPlan and report APIs. Observations preserve case-sensitive entity
names, ordered duplicate IDs, full U64 values, exhausted unused-reference pools,
nullable choices, generated counts, complete skipped reasons and conversion
boundaries. The actual small-plan constructor returns Small with seed zero.

C++ uses a null default PMR resource. The execution GlobalContext owns the
SQLite resource and copied observations; each operation UserContext closes
before a separate inspection Context reads the connection again. All 46 final
snapshots and the automatic-schema snapshot agree before and after close.

The state fixture explicitly copies its complete result to Global, destroys
temporary User-owned JSON, closes UserContext, checks that live User bytes are
zero, and then reads only the retained Global copy. All 144 state inputs match
in native and focused ASan/UBSan execution. Leak scanning is disabled as required;
the large execution matrix is not repeated under sanitizer or MIPS.

Execution retains the explicit historical 1 GiB User test allowance. The maximum
observed User arena peak is 1,047,212,160 bytes and the maximum registered-object
count is 270,116; the maximum Global peak is 27,237,376 bytes. These are measured
test-observer arena peaks, not an isolated runtime or router footprint.
Production allocation defaults remain unchanged.

## Source binding and verification

Both authentic model declarations change only namespace/version/symbol flags.
Complete original SDKs are freshly generated, compiled and executed unchanged.
The handwritten Rust value adapter is embedded verbatim in the maintained state
observer and bound by its source hash. All five original observer compile phases
use the same six actual dependency artifacts. C++ source publications remain
sealed; native receipts bind the observer, shared helpers, linked libraries and
all 497 production owners. No runtime owner, emitter or compatibility decision
changes.

Ordinary and optimized Python each admit ten complete positive controls and
reject 190 corruptions through direct and imported helpers. Controls cover full
model/input ancestry, all six artifact aliases in every original compile phase,
terminal outcomes, exact source, complete partitions, physical columns/errors,
schema failure retention, state types, U64 boundaries, duplicate references,
actual default-plan values and post-close results. Acceptance checks remain
active under `-O`.

Pinned formatting and its check cover 2,189 handwritten C++ files. Module-path
verification passes. Owned compiler targets and native/sanitizer binaries are
removed after terminal completion: 876,311,212 bytes removed. Retained generated
sources occupy 1,371,239 bytes; complete evidence occupies about 84 MB before
this final checkpoint. Shared caches are untouched.

The machine-readable checkpoint is
`measurements/migration/2026_11_23_rust_8_2_0/m6_sample_workflows_checkpoint.json`.
It preserves the preceding temporal checkpoint and exact shared-source ancestry.
The [declared sample workflow plan](m6_sample_workflows_plan.md) is complete.
Operand models, separate Business-ID/custom-sample families, pending inherited
sample and committed-pending-state decisions, full current source/Assist/
installed/module delivery and every unfinished M6/M7 exit remain required.
