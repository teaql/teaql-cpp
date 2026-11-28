# Generated model JSON checkpoint

This qualifies the generated model JSON integration described in
`m6_generated_json_plan.md`, following the generated E checkpoint. The evidence
index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_generated_json_checkpoint.json`.
Complete M6/M7 acceptance remains pending.

## Implementation

Current generation emits `generatedEntityJsonModel(user_context)` with complete
predefined fields, inherited fields, canonical and storage identities, scalar
kinds, nullability and reverse one/many definitions. All four generated module
assembly variants install this model through `RuntimeModule::entity_json_model`.
The schema belongs to the supplied Context; no singleton or hidden cache owns
it. The existing runtime performs validation, encoding and typed hydration.

Generated entities now supply `borrowed_json_values` through the qualified
`GeneratedEntityJson::finish_values` traversal. Presentation JSON uses those same
values. Generated code supplies mappings while the runtime retains traversal,
cycle/limit handling, original scalar carriers and Context ownership. The old
generation branch retains its previous presentation adapter and module surface.
No runtime production implementation or dependency changes are needed here.

Current wire mappings now include inherited fields, matching the locked 4.3.0
template. They remain canonical-to-wire mappings rather than foreign-key
storage aliases. Generated Assist documents the strict Context codec and the
actual runtime method names, including their snake_case spelling.

## Executed evidence

The unchanged locked Rust 8.2.0 / Generator 4.3.0 pair generates and compiles an
actual domain library. A public observer executes 143 shared input records.
The corresponding C++ generated library matches every record in native and
selected ASan/UBSan runs, including exact serialized text, JSON scalar types,
structured errors, human messages, complete inherited wire mappings and the
empty legacy-alias map. No spelling adaptation is used for this corpus.

The records cover three runtime naming profiles; the generated model's default
profile is CamelCase. Scalar kinds include ID, Version, Integer, Long, Decimal,
Boolean, Float, Double, Text, Date, Time, DateTime and Json. Forward references,
reverse one/many graphs, empty lists, nullable members, omitted fields, dynamic
properties, Unicode and two inheritance levels are exercised. Invalid input
includes unknown fields, duplicate fields/aliases, storage aliases, range/type
errors, bad temporal values, malformed JSON and runtime-state keys. All four
module variants work; a Context without an installed model returns the recorded
error. The original has 55 successful roundtrips and 88 input errors, all matched
by C++.

The observers retain the complete shared corpus text. C++ uses a null default
PMR resource, a separate UserContext for every record and explicit destination
copies of output into the report Context. Per-record Contexts are destroyed
before the combined report is rendered.

A second original/generated workflow executes three real SQLite queries and
compares all five physical SQL statements, generated E reads and strict JSON of
the loaded graphs. Identity-only projections omit unloaded fields; selected
forward relations and child lists retain their loaded values and NULL. The
combined JSON/E reads execute zero additional SQL. Native and selected sanitizer
runs match after only the six previously declared native E method spellings
are adapted. JSON values, serialization text and SQL remain exact. A separate
existing SQLite E workflow also passes against newly generated JSON adapters.

Thirty-four related producer Java tests pass. Ordinary and optimized Python each
exercise direct/imported validation helpers: 26 input-corpus/original-record
refusals and 24 SQLite-record refusals. Production remains the same 489 inputs as
the generated E checkpoint. Pinned formatting applies/checks 2,107 handwritten
C++ files. Module path and export checks pass with 1,752 catalog exports.

## Reference behavior and retained failures

The new reference successfully roundtrips generated JSON objects, strings and
NULL. No new JSON compatibility exception is needed. The approved 5.0.6 JSON
payload exception and its original evidence remain historical; their results
are not relabeled as 8.2.0 acceptance.

The first Java run caught the Assist naming pass rewriting a runtime codec
method. Both codec names now retain their protocol spelling. The first Rust
observer imported a runtime crate not exposed by the observer's direct
dependencies; it now uses the generated public ServiceRuntime alias and the
Core naming-profile type. Failed receipts remain separate. Neither issue
requires a patch to the locked references.

## Limits and artifact lifecycle

This component does not qualify generated named-module or installed-package
delivery, configured SnakeCase/PascalCase wire-mapping artifacts, batch decode,
all subtype/dynamic-field/configuration combinations, or the remaining graph,
governance and final M6/M7 gates. It adds no external provider or MIPS/physical
router qualification. Leak scanning remains disabled.

The observers and successful original jobs remove owned compiler outputs after
saving source/artifact hashes, commands and complete observations. Together
with the retained failed original run, measured removals total 1,735,635,469
bytes. Five generated source fixture directories totaling 12,335,609 bytes remain
as source inputs and evidence. Stable profile builds and shared caches remain.
The shared input path used by the observers is supplied through
`TEAQL_GENERATED_JSON_CASES`; its exact bytes and SHA-256 are checked separately.
