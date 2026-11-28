# Current configured-type sample checkpoint

All 360 historical configured-type inputs now match fresh Generator 4.3.0 /
Rust 8.2.0 execution in native C++. The 552 sample calls retain complete modeled
table snapshots, schema results, reports/errors and 34,258 non-clock SQL entries,
including actual Context diagnostics and both outer trace vectors. Comparison
uses no historical expected results or value/type/diagnostic normalization.

| Configuration | Actual value storage | Scenes | Calls | Error reports | Committed SampleItem rows |
| --- | --- | ---: | ---: | ---: | ---: |
| Equivalent integer | i64 | 60 | 92 | 4 | 2,008 |
| Equivalent string alias | String | 60 | 92 | 4 | 2,008 |
| Per-field `rustType=u64` parameter | i64 | 60 | 92 | 4 | 2,008 |
| Numeric alias | String | 60 | 92 | 30 | 1,004 |
| String alias | String | 60 | 92 | 4 | 2,008 |
| Authentic unsigned recipe token | String | 60 | 92 | 4 | 2,008 |

Actual compiler facts determine these types. The parameter and unsigned token
spellings do not establish u64 storage. Optional values retain the corresponding
Option type. All 360 schema calls succeed. The 11,044 committed business rows
include 44 rows committed before sample failures; successful reports account
for 11,000 rows. Repeated post-call snapshots retain 14,608 rows and must not be
counted as additional distinct creations.

## Complete execution scope

Each model preserves all 60 original inputs and every field/type declaration.
Cases start from the selected generated plain, Checker, behavior or combined
module's fresh Context. Real provider setup, schema/bootstrap, normal/missing
roots, all seeds, Tiny/Small fanout, repeated calls and the retained insert
trigger remain observable. Business tables retain existence, every column,
physical NULL and transaction cleanup. Provider-internal tables are outside
this modeled-table snapshot.

The 50 error reports are 22 real trigger failures and 28 numeric-alias Checker
materialization errors. The latter preserve the generated integer operand when
the compiled field is String; no silent C++ text conversion is introduced.
Earlier commits remain visible after failure. The complete outer business traces,
binding policies, intent and SQL results remain exact. SQL entry clock timing
has its separately qualified runtime contract and is not compared here.

The C++ observer streams each case before closing its UserContext and verifies
that live User bytes return to the pre-case value. Input/result wrappers do not
extend a closed Context's lifetime. The null default PMR resource is enabled.
Each User has the historical observer's explicit 512 MiB budget, with a 1 GiB
live-User allowance for input and case Contexts. This is a test collector setup,
not a deployment-footprint or production-default claim.

## Runtime-first SQL Context correction

The first three native runs differed only in 15,622 SqlLogContext fields.
Everything else, including complete rows, reports, errors, SQL parameters and
both outer trace vectors, already matched. The original receipts remain.

The actual runtime now clears the duplicate provenance request trace after
projecting intent, matching the locked source. Original execution metadata and
the projected outer trace remain intact. Context debug rendering retains all
current fields in source order, including None, Some and empty lists; entry
debug rendering reuses that implementation and retains an empty outer trace.
These are runtime corrections, not observation filtering or compatibility
exceptions.

Only three of the 497 production owners change: SQL privacy projection, Context
debug rendering and entry debug rendering. Exact preimages and complete source
maps bind the transition through `sample_log_context_sources.py`. Source hashes
alone do not establish acceptance. The generated emitter and all six emitted
implementations remain unchanged across this correction.

Existing native and ASan/UBSan selections each pass 7/7: current SQL privacy
comparisons cover 192 cases in both Python modes, formatter comparisons cover
315 cases in both modes, and log contracts exercise safe reprojection and
destination-owned telemetry/tree data after source Context destruction. New
checks preserve duplicate-trace removal, original metadata and complete
Context/entry debug distinctions. Leak scanning stays disabled.

## Compiler tooling and source isolation

The initial maintainer observer could not import two SQLite dependencies. Its
failed report remains distinct from SDK compiler or runtime failure. The new
explicit local `--maintainer-sqlite` option binds the same unique six original
artifacts in every observer phase: domain, Core, Runtime, serde_json, SQLite
provider and rusqlite. It uses public provider setup instead of partially
resetting a preconfigured combined Context. SDK sources remain unchanged.

Missing, duplicate or mixed observer selections are rejected. Public configured
service inputs and private-helper test mode cannot select this option. Default
three-artifact and Runtime four-artifact observers retain their behavior. The
current worker suite passes 25/25 under ordinary and optimized Python. No C++
runtime dependency is added.

Native comparison consumes the actual separate C++ emission already sealed by
each complete original job. Its manifest must equal the worker's emitted source
manifest. The retained explicit emitter-replay path also remains qualified.
Both thin C++ entry and shared observer sources are bound before/after execution.

Ordinary and optimized Python each reject 139 corruptions through direct and
imported validators. Controls cover complete input/model ancestry, current
artifacts, clock-independent results, schema/transaction state, traces, compiler
option admission, generation/replay binding and the exact three-owner runtime
transition. Acceptance uses unconditional checks.

## Module diagnostic and remaining delivery

The first relevant module build crashes inside Clang 23.1.3 while serializing
the data-service module. Its exact command and backtrace remain retained.
An independently owned reproduction compiles both the unchanged header and a
diagnostic-only private-helper variant successfully with unchanged shared BMI
inputs. The variant is never applied to production. The original crash's cause
is not established. The serialized actual-preset retry completes successfully;
the existing module import contract passes 1/1 and module-export verification
passes. No production syntax or toolchain change is made for that retry. This
import check does not qualify the complete generated module consumer matrix.

Evidence uses `m6_generated_sample_types_` and `m6_sample_log_context_` under
`measurements/migration/2026_11_23_rust_8_2_0/`. The final machine checkpoint
binds current sources, complete original/native outcomes, source transitions,
controls, regression results and task-owned cleanup.

Measured disposable compiler, observer and diagnostic outputs reclaim
3,308,481,358 bytes. The original Clang reproducer source/command are preserved
exactly in a 698,369-byte compressed record before their 4,049,825-byte temporary
originals are removed. Stable native, sanitizer and module preset outputs,
generated implementations, complete outcomes and shared caches remain.

Constant topology, remaining configuration carriers/operand and temporal-boundary
variants, inherited/Business-ID samples, progress logging/lifecycle and complete
installed/module consumers remain required by the
[continuation plan](m6_constants_candidates_sample_plan.md). M6/M7 remain open.
No release, GPU/external integration or physical-device acceptance is claimed.
