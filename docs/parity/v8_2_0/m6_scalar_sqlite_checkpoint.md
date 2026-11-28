# Builtin SQLite fields and current String API correction

This implements the [SQLite continuation](m6_scalar_sqlite_plan.md) after the
[builtin metadata/codec checkpoint](m6_scalar_configuration_checkpoint.md).
The runtime remains unchanged. The producer correction changes two conditions
in `CppCoreGenerator.java`; no dependency or compatibility exception is added.
M6/M7 remain open.

## Source boundary and correction

The locked request template admits String pattern methods only for
`isString && !isText && !isPassword` (request template lines 2010–2051).
Current C++ emission applied this restriction to negated/phonetic operations but
emitted positive contains/start/end methods for Text and Password. Field Assist
recommended the same unavailable source operations.

The corrected current branch applies the source condition to both positive
method emission and field Assist. Required/optional LargeText and password
fields lose twelve method names, each with two ref-qualified overloads.
Equality, ordering, NULL state and ordinary/unique String operations remain.
Historical emission takes its existing branch.

The actual old/new service artifacts differ in ten paths: `queries.hpp`, six
corresponding guidance pages and three provenance/marker files. The retained
transition proves the request header equals its predecessor after removing
exactly those 24 method lines. The guidance equals its predecessor after
removing only the corresponding pattern lines. Every other emitted
implementation byte remains equal. A C++ concept checks absence of all twelve
methods in actual compiled consumers.

## Original observations

The first proposed input has 67 requests over three rows and 33 physical SQLite
columns. It contains no expected outcomes. Original observer compilation
reports fourteen `E0599` errors: six unsupported pattern calls and eight NULL
calls using C++ aliases instead of Rust's `is_unknown`/`is_known`. This is an
observer API error; the original generated library itself compiles. The source,
input and diagnostic remain retained rather than labeling the model unsupported.

The separate admitted fixture preserves the schema/cells and all 61 supported
requests. It partitions six unsupported calls as compile boundaries, not
discarded successful executions. The corrected Rust observer uses the actual
NULL method spellings. Its complete original execution observes:

- Thirty individual scalar projections and the minimal projection.
- Four String kinds' admitted filters, optional NULL filters, and ordinary/
  unique String negation and phonetic operations.
- 118 loaded rows, complete generated values, typed E reads and model JSON.
- Every parameterized SQL statement, typed diagnostic binding, intent and
  independent query-metadata callback. E and JSON issue zero extra statements.
- Six actual row-conversion errors for required/optional Decimal, JSON and Date
  stored in the declared physical Text representation. These exact source
  failures remain compared; no successful value replaces them.

C++ native execution matches all 61 complete observations. Only the E root,
getter and `tryEval` spellings in the three minimal-row diagnostic expression
strings change to the agreed C++ naming. SQL, errors, values, NULL/load state,
locations, result order and metadata remain exact. No runtime fix was needed.

## Naming and regression checks

The paired model declares the same String/scalar/boolean fields on Person and
Device, with explicit `_cat="human"` on Person. Its original compilation
supplies complete native configuration to the Java regression. The test
compares actual Java request vocabulary and current C++ output, checks field
availability and Assist, and retains the historical surface separately. All
316 selected C++ producer and predicate-vocabulary tests pass, with zero
failures, errors or skips.

The first paired input mistakenly used unprefixed `cat`, a business field;
its original result remains retained. A separate `_cat` model corrects
classification. The Java observer also initially filtered `Request` paths
case-sensitively; corrected discovery uses `Locale.ROOT`. Failed runs remain
in their logs. An independent pre-fix test demonstrates the actual LargeText
availability regression; the final full producer run passes after correction.
The producer's AGENTS.md now distinguishes canonical category metadata from
its reserved KSML XML spelling.

Ordinary and optimized Python each pass 26 imported corruption refusals,
one actual CLI admission and five CLI refusals. Source admission, complete
result shape, boolean/integer distinctions, exact SQL/metadata, no implicit
execution, native spellings and non-overwriting validation use unconditional
checks.

## Consumer status and evidence

Native, actual importing, isolated installed-header and isolated
installed-module consumers all pass. These four executions each retain all
61 results, 118 loaded rows and six source errors. Consumers
compile the current real service SDK and twelve API-absence checks. Each
installed mode separately rejects old and unversioned runtime targets.
Retained results are copied explicitly into the report Context before each
request Context closes. The probe verifies zero live User bytes after all work
finishes, with default PMR allocation disabled.

Evidence uses the prefix
`measurements/migration/2026_11_23_rust_8_2_0/m6_scalar_`:

- `sqlite_original*`: the failed first observer; `sqlite_admission.json` binds
  the separate 67/61/6 input partition and corrected Rust NULL spellings.
- `sqlite_admitted_original*`: complete unchanged original execution.
- `predicate_vocabulary_original*`, `predicate_fixture_correction.json` and
  `predicate_vocabulary_human*`: initial and corrected category fixtures.
- `predicate_generator_preimage.json` and `predicate_generator_transition.json`:
  exact source transition, removed method lines and matching Assist.
- `predicate_java_{before,availability_before,core,all,final}.log`: initial
  failures, actual pre-fix regression, focused checks and final full success.
- `sqlite_generation*`, `sqlite_cpp/` and `sqlite_source_binding.json`: formal
  generation and complete raw-XML/source-package proof.
- `sqlite_{native,modules,installed,installed_modules}*`: complete consumers.
- `sqlite_controls.log`: ordinary/optimized imported and CLI controls.
- `sqlite_checkpoint.json`: compact source/artifact, execution and cleanup
  manifest; `sqlite_final_audit.json` retains ordinary/optimized artifact checks
  and source snapshots for later migrations.

Validate inputs without compilation or replacing evidence:

```bash
source scripts/toolchains/activate.sh
python3 tests/migration_8_2_0/scalar_sqlite_controls.py
python3 -O tests/migration_8_2_0/scalar_sqlite_controls.py
```

Execution receipts retain exact compiler and consumer commands. No ASan/UBSan
or MIPS/QEMU was rerun: this correction changes generator availability and
guidance, with all 497 runtime owners unchanged. Remaining source/configuration
and action Assist reconciliation, pending inherited compatibility decisions,
other generated delivery, historical SQL routing, portable evidence and final
baseline promotion remain required.
