# Builtin scalar, projection and field-checking checkpoint

This continuation fills the explicitly identified `text()`, `password()` and
`uniStr()` execution gap in the
[source/configuration review](m6_source_configuration_inventory.md). It follows
the [declared scalar plan](m6_scalar_configuration_plan.md). No runtime owner,
generator implementation, external integration or locked reference changed.
M6/M7 remain open.

## Models and original compilation

The initial shared-symbol and per-entity-symbol models declare a custom numeric
type with `rustType="u64"`. Both actual locked-original compilations produce
seven `E0308` errors: generated defaults and text accessors conflict with the
unsigned carrier. Both jobs publish no C++ SDK. The exact failed inputs,
original diagnostics and terminal worker receipts remain retained. This is a
generated-code compiler boundary, not a runtime safety review or a newly
accepted semantic compatibility exception.

Separate builtin-only models omit that custom type and its two fields. Their
derivation record preserves the exact difference; the rejected models remain
unchanged. Both builtin models pass real public `cpp-lib-core` service
generation and original Rust compilation. Synthesized IDs and versions and the
declared fields collectively cover the eighteen builtin mappings. This does
not establish support for the rejected non-ID unsigned override.

Two additional raw-XML original jobs execute the JSON/projection observer, one
per symbol mode. A third executes the generated E/finalized-Checker observer
on the shared-symbol model. These maintenance observers remain distinct from
the actual public service jobs. Three independent source-package proofs bind
their raw XML to the public single-file packages, complete compiler facts and
every original source file. Only measured `@source` comment paths differ.
No reference code, source hash or observed result is rewritten.

## Executed behavior

The common source-neutral corpus contains 140 inputs: missing, NULL, value and
different JSON shapes for all thirty declared scalar fields, alternate naming
profiles for the four String kinds and Unicode length examples. Expected
outcomes come from executing the unchanged original. An array is valid JSON
for a `jsonMe` field; the input label does not predetermine rejection.

Both symbol modes match all 140 complete codec results and ten complete
`QuerySelection` states. The latter retain default/self/all/children/any
projections for a forward reference and reverse collection, including repeated
projection entries, relation requests, options and trace state. The sole
adaptation is five actual relation-method spellings from Rust snake_case to
the agreed C++ lowerCamelCase. Every other Debug byte is compared exactly.

Two native metadata consumers compare both entities' complete configuration,
fixed descriptors, field aliases, indexed layout, context-root admission,
shared/per-entity model dictionaries and audit configuration. The ScalarProbe
layout contains 33 fields. Each entity also executes the typed identity,
changed-ID and generated row-dictionary checks in the retained observer.

Important measured distinctions remain explicit:

- `text()` is nullable even without `?`, has `LargeText` metadata and no
  descriptor maximum length. Its generated finalized Checker still enforces
  the declared string bounds.
- `password()` and `uniStr()` retain their actual Text metadata and String
  carriers; optionality follows the compiled original. Audit masks for the two
  password fields and value-length limit 17 are declared explicitly rather than
  inferred from field names.
- `jsonMe()` is nullable by default. Its array/object values remain actual JSON.
- `float` uses an f32 carrier with F64 metadata. `time` uses String. Decimal
  scale, Date and signed-millisecond Timestamp representations stay exact.
- The generated Checker declares `unique_text`, `optional_unique_text`,
  `created_at` and `updated_at` as managed fields.

The generated E/finalized-Checker observer matches all 140 original records in
native execution: 98 admitted inputs and 42 exact decode failures. Successful
decodes retain actual loaded state, typed E values or complete NotLoaded
diagnostics, the full generated-value row and twelve structured bound findings.
The observed empty/eight/nine-character Unicode cases preserve scalar-length
validation for all four String kinds. Numeric carrier and bound findings remain
separate from codec admission; this fixture does not replace the existing
[numeric Checker qualification](m6_generated_checker_checkpoint.md).

E diagnostic adaptation changes only the E root, selected getter and
`tryEval()` spellings in the three diagnostic expression strings. Locations,
canonical fields, break points, values, outcomes and findings remain untouched.
The C++ observer uses the generated typed getters, does not issue SQL, copies
retained observations explicitly into the report Context and verifies zero live
User bytes after closing all Contexts. The default PMR resource rejects hidden
managed allocations.

## Delivery and validation

The two JSON/projection workflows pass all four current delivery profiles:
native headers, actual module imports, isolated installed headers and isolated
installed modules. The E/Checker workflow also passes all four profiles. These
are twelve complete workflow/profile executions, plus the two native metadata
consumers. All six installed configurations separately reject both old and
unversioned targets, for twelve actual negative configuration checks.
Installed consumers use the current 0.2.0 candidate and reject the old 0.1.0 and
unversioned target configurations independently. Installed module BMIs come
from installed sources without fallback to workspace runtime headers or PCMs.

`run_scalar_configuration_workflow.py` validates the sealed originals and
source-package proof before invoking the unchanged historical workflow gate in
exact-output mode. Its receipts retain the full original and expected records,
the adapter/validator source and the complete compiled output. Historical gates
and earlier qualification receipts remain unchanged.

Ordinary and optimized Python each pass two actual validation CLI admissions,
five CLI refusals and 33 imported corruption controls. Checks use unconditional
decisions. Existing evidence cannot be overwritten by validation. The first
control harness did not catch the dynamically loaded worker's `JobError` class;
it now checks the declared `BINDING_MISMATCH` code through RuntimeError, without
treating arbitrary runtime errors as expected refusal.

The first E observer compilation failed because its test serialization helper
did not unwrap `std::optional`. The failed receipt and exact source preimage
remain retained. A recursive optional overload fixes the observer; the runtime,
generated SDK and original observations do not change.

The component uses focused current native execution and its required delivery
consumers. No ownership implementation or architecture/toolchain changed, so
ASan/UBSan and MIPS/QEMU were not rerun. Physical-device testing remains outside
this checkpoint.

## Evidence and reproduction

All measured receipts and logs use the prefix
`measurements/migration/2026_11_23_rust_8_2_0/m6_scalar_configuration`:

- `_shared_generation` and `_entity_generation`: original unsigned-override
  compiler refusals and their worker diagnostics.
- `_builtin_{shared,entity}_generation`: real formal builtin service jobs.
- `_builtin_{shared,entity}_original`: complete original codec/projection jobs.
- `_reads_original`: complete original E/finalized-Checker job.
- `_builtin_{shared,entity}_source_binding` and `_reads_source_binding`: exact
  public-package/original-source proofs.
- `_{shared,entity}_{native,modules,installed,installed_modules}`: complete
  JSON/projection consumers.
- `_{shared,entity}_metadata`: complete native metadata consumers.
- `_reads_native`: failed first E observer compilation;
  `_reads_observer_correction`: exact preimage and diagnostic binding;
  `_reads_optional_native`: corrected, successful native E/Checker execution.
- `_reads_{modules,installed,installed_modules}`: complete E/Checker delivery
  consumers.
- `_controls.log`: the initial ordinary/optimized controls;
  `_controls_final.log`: the final controls including altered SDK source bytes.
- `_checkpoint.json`: compact component manifest, source bindings, execution
  counts, retained source sizes and owned build-output cleanup accounting.

For example, repeat validation without compilation or replacement of evidence:

```bash
source scripts/toolchains/activate.sh
python3 tests/migration_8_2_0/scalar_configuration_controls.py
python3 -O tests/migration_8_2_0/scalar_configuration_controls.py
```

The compiler/workflow receipts retain exact commands for execution. Reproduction
uses distinct receipt destinations and owned temporary compilation outputs;
existing sealed evidence must remain intact.

## Remaining scope

The declared continuation still requires focused SQLite projections and
field-specific predicates, source/Assist reconciliation and any genuinely
uncovered configuration branch. This component is not full generator parity.
Inherited default-ID and committed-pending-state decisions, remaining generated
Business-ID/rollup/matching consumers, historical SQL routing, portable evidence
and final baseline promotion remain separate M6/M7 obligations.
