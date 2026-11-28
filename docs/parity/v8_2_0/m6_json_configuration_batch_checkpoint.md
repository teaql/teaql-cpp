# Configured model JSON and batch checkpoint

This follows `m6_json_configuration_batch_plan.md` and the qualified generated
JSON checkpoint. Its evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_json_configuration_batch_checkpoint.json`.
The full M6/M7 migration remains in progress.

## Configured naming

Two independent models declare `json_field_naming="snake_case"` and
`json_field_naming="PascalCase"`. Each is generated and compiled with the
unchanged locked Rust 8.2.0 / Generator 4.3.0 pair. Current C++ generation uses
that model's complete compiler facts and executes the same public observer.

Each configured model compares 143 complete records: the actual generated
default profile, complete inherited canonical-to-wire mappings, empty aliases,
strict JSON serialization text and values, and structured/rendered failures.
All 286 new native records match without normalization or method adaptation.
There are 55 successful roundtrips and 88 rejected inputs per model. The
preceding CamelCase checkpoint remains separate evidence; these new runs
establish actual configured artifacts rather than only runtime profile arguments.

## Typed batch decoding

The public generated model already exposes the qualified runtime
`deserialize_many` operation. A new public original/generated observer compares
102 complete array operations. All match in native and selected ASan/UBSan
runs: 43 successful batches and 59 failures. Array order, every entity's exact
serialization and JSON scalar types, wire errors, canonical/indexed locations
and human messages are retained.

The corpus covers empty arrays, partial/nullable rows, forward and reverse
relations, empty child lists, two inheritance levels, JSON values, dynamic
properties, repeated root IDs and shared targets. Repeated IDs retain their
separate row values. Invalid roots/elements, missing reference IDs, unknown
members, duplicate fields/aliases and type/range errors retain the original
failure. All four module variants execute. Missing Context metadata fails typed
hydration for both nonempty and empty input arrays.

C++ runs with a null default PMR resource. Each operation uses its own
UserContext; serialized output is copied explicitly to a report Context before
the operation Context is destroyed. No implicit Context lifetime extension is
introduced. Leak scanning is disabled.

## Guidance and unchanged implementation

Current Assist now documents
`generatedEntityJsonModel(user_context).deserialize_many<Model>(user_context, payload, generatedJsonFieldNamingProfile())`.
The naming pass preserves the runtime method's snake_case spelling. Thirty-four
related Java tests pass, including the emitted guidance check.

No runtime production algorithm or dependency changes are needed. All four C++
workflows retain the same 489 production inputs. A byte comparison verifies that
all ten generated C++ and CMake files for the CamelCase model are unchanged from
the preceding JSON checkpoint; the producer change is guidance only. New
configured artifacts carry their own model profile and mappings.

Ordinary and optimized Python each validate the complete originals through
direct/imported helpers and reject 96 altered records, source bindings or shared
input copies. Every owned input copy is removed after use. Pinned formatting
applies/checks 2,108 handwritten C++ files. No semantic compatibility exception
is added, and the locked references remain unchanged.

## Remaining scope and artifacts

This qualifies the configured naming and generated typed batch portions of the
JSON plan. Complete subtype/dynamic-field/configuration combinations, remaining
E alias/candidate cases, Checker/Fix and mutation integration, current generated
module/installed delivery and the final M6/M7 gates remain pending.

Three original compiler jobs and four disposable C++ observers remove
1,538,364,016 bytes after saving commands, revisions, artifact/source hashes and
complete results. Six generated source fixture directories totaling 19,488,072
bytes remain as inputs and evidence. Stable profile builds and shared caches are
preserved. There is no new MIPS or physical-router execution claim.
