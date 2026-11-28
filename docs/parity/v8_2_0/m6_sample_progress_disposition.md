# Inherited sample progress: current open disposition

Current disposition (2026-11-29): the user explicitly chose correct C++ behavior. D1 and D2 are accepted as the two bounded exceptions in [the decision receipt](accepted_inherited_exceptions.json). The [final handoff](final_baseline_handoff.md) completes D7. Earlier pending statements below retain their pre-decision checkpoint meaning; original observations remain unchanged.

This continuation remains open for the default-reference identity decision.
The locked default original has executed all 132 retained inputs. A separate
configured-original/native experiment now matches all 132 inputs completely.
The raw default original worker and its SDK sources remain unchanged.

The original run records 206 sample rounds, 17,427 SQL entries and 231 actual
sample Info messages. All 132 schema calls succeed. Sample outcomes include
139 inherited primary-key failures, six configured trigger failures and 61
successful reports. These original results remain separate from the C++ result.

The first C++ collector, configured with a 1 GiB User allowance, exhausts a
Context byte budget at the normal Medium scene after writing 124 complete cases.
Its full failed receipt and observer preimages remain retained. Recovering that
complete JSON prefix for diagnosis does not turn it into full acceptance:
40 outcomes match and 84 differ. Focused replay measures the failure in the
User arena: 1,047,212,160 peak bytes and 242,813 registered objects, with only
23,744 Global bytes. The stage still included execution and observation
collection; it was not an isolated runtime footprint measurement. The collector
now has an explicit 2 GiB User allowance and records finer sample/collection/
serialization peaks. The initial two-GiB replay finishes sample execution but
fails while copying its large observation tree. The observer now moves JSON
containers within the same checked Context, preserving every field. A complete
focused Medium replay then matches the configured original exactly: sample and
final User peaks are both 1,570,819,648 bytes, with 23,744 Global bytes and
295,272 User objects. This includes SQL capture and prior collector state;
it is not an isolated runtime or deployment-footprint claim. Production defaults
remain unchanged. This focused result preceded the full replay below.

The first full replay with those container moves still fails at the Medium
scene, this time during serialization after all runtime execution and observation
collection for that case have completed. Its full failed receipt is
`m6_generated_sample_progress_json_moves_full_native.json`. The observer now
streams the complete JSON tree directly, avoiding a second large string in the
measured User arena. Nine independent wire fixtures agree with public
`Json::dump` values and scalar types, including integer boundaries, floats,
Unicode, control characters and nested containers; an output failure is rejected.
The initial control incorrectly compared a float's second parse directly with
its pre-serialization binary value; its retained diagnostic shows identical
runtime/streamed text. The qualified control compares both actual wire paths.
No runtime float formatting or parser behavior is changed. The complete streaming
replay now succeeds for all 132 inputs and 206 calls against the explicitly
configured original, including 68,408 SQL entries, 485 actual Info messages and
six deliberate sample-trigger errors. The maximum observed User peak is
1,570,819,648 bytes, including runtime, SQL capture and collection. All 132 Context
summaries are retained, and the binary/owned directory have been removed. The
full 727,328,669-byte sealed receipt is retained for complete parity audit;
`m6_sample_progress_stream_experiment.json` provides its compact summary and hash.
Default-baseline acceptance and compatibility approval remain false.

## The concrete identity difference

For `inherited/000` (plain module, normal root, Tiny, seed 0, one round), the
default original commits 20 School records and then fails while inserting the
first Academy's parent School row. C++ successfully reports all three generated
business models, retaining 60 School, 40 Academy and 20 ResearchAcademy physical
rows. Its ID-space table uses the common School family sequence. The source
original instead has a separate Academy counter at 1 and School at 20.

The original MIR contains both an inherent, lower-case `ENTITY_NAME` and the
derived Entity trait's class-style `ENTITY_NAME` for each generated model.
Generated `new_entity` calls the inherent constant; Context metadata lookup is
exact and family resolution follows a matched descriptor. The trusted module
does install its metadata. This distinguishes the observed mismatch from
simply omitting metadata during test assembly. The exact MIR constant lines,
first reports, ID-space rows and counts are retained in
`m6_sample_progress_partial_disposition.json` in the migration measurement
directory.

The user has been asked whether to preserve the correct C++ family identity
behavior as an explicit compatibility exception. No exception is accepted yet,
and no C++ behavior has been changed to imitate this failure.

The exact original failure is now reported upstream as
[teaql-rs#348](https://github.com/teaql/teaql-rs/issues/348). The English report
contains the unchanged model and Rust observer, selected executed input,
observed ID-space rows, source analysis and proposed regression checks. Its
[local copy](../../issues/rust_8_2_0_inherited_sample_ids.md) and the
[verified submission receipt](../../issues/rust_8_2_0_submission.json) retain
the published body identity. Reporting the defect does not decide D1 or change
the locked reference. See the [current tracking record](upstream_bug_tracking.md).

## Independent continuation

Observe a separate unchanged original SDK with a model-specific family-ID
adapter installed through the public InternalIdGenerator SPI. The adapter maps
the two child-model names to School for allocation and floor reservation, and
otherwise delegates unchanged. Retain this explicitly configured reference
separately from the default original; do not rewrite its failed results or
label the configured reference as the default runtime behavior. This experiment
has compiled and executed all 132 inputs with the same exact SDK source manifest,
model, runtime, configuration and native metadata. It retains 485 actual Info
messages. The final complete native replay matches every row/report/error/SQL/
message across all 132 inputs, extending the earlier 124-case diagnostic prefix.
This isolates the observed difference to public identity routing. Baseline
exception approval remains separate from the successful configured experiment.

Existing native sample state/logging/lifecycle contracts pass 4/4. Current-worker
regressions pass 26/26 in both Python modes. Current default-original gates reject
86 corruptions per mode through direct and imported validators. Compiler input
controls also check logger selection and restoration of temporary diagnostic
endpoints on exceptions. These components do not establish complete native
sample/progress acceptance, M6/M7 completion or a router footprint.
