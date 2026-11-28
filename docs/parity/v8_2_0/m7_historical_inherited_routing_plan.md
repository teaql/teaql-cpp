# D5 historical inherited Business-ID routing

The final integration selection exposed a version-selection error:
`inherited_business_extensions_rust_parity` runs a retained Rust 5.0.6
comparison against the active C++ 8.2.0 implementation. All 450 observations
differ. Preserve that failed invocation and its complete records; it is not
an 8.2.0 reference and must not drive a runtime rollback.

## Verified evidence

Evidence is retained under
`measurements/migration/2026_11_23_rust_8_2_0/`:

- `m7_focused_ctest_historical_failure.log` preserves the actual five-pass,
  one-failure invocation.
- `m7_inherited_business_legacy_gaps.json.gz` preserves all 450 complete
  original/current pairs without rewriting their fields or values.
- `m7_inherited_business_legacy_diagnostic.json` inventories the exact
  difference paths: diagnostic entity/message data, clock-field flags, and
  logical `tenant` versus storage `tenant_id` plan keys. The first printed
  mismatch alone did not describe the complete failure.

The retained CLI source/corpus verifier passes for all 450 adapted original
outcomes. The separate inherited driver verifier passes for the 60 governed
and 20 update outcomes. These checks validate previously executed original
records; they do not start a new Rust build or execute the current C++ runtime.
The historical source bridge remains explicitly adapted, not untouched
generator acceptance.

## Remaining implementation and qualification

1. Establish the complete native and importing fixture closures for the three
   historical observers at immutable C++ checkpoint
   `77652acb641c07a42546b4d90240b38bafd92e61`. Reuse existing qualified execution
   only where it covers the exact frontend, complete inputs and source identities;
   independently replay any missing closure. In particular, an older one-test
   module summary is not proof of all three importing observers.
2. Route only those qualified historical tests to their bounded, read-only
   receipt validators. Retain historical labels, exact input/output hashes,
   source-control checks and fixture consumers. Preserve standalone old
   comparators and historical reference locks. Keep actual current runtime
   tests executable rather than replacing their behavior with historical receipts.
3. Preserve exact preimages for changes to routing and registration guards.
   Verify valid and corrupted receipts, source transitions and complete test
   registrations through direct/imported helpers and ordinary/optimized Python.
   Earlier validators may receive an original registration view only after the
   actual replacement routes have been verified.
4. Re-run the affected current integration closure. Report historical receipt
   checks separately from actual current native/importing executions, including
   any still-failing original or current test.

The authentic Generator 4.3.0 / Rust 8.2.0 inherited Business-ID model separately
fails original compilation with sixteen E0425 and four E0433 errors. No SDK is
published for that model, and its 48 lookup and 530 extension/update/governed
inputs remain unexecuted. A historical route must not turn this current source
refusal into behavioral parity. Ordinary Business-ID and current inherited
graph workflows retain their independent component evidence.

## Execution tools and current state

`tests/migration_8_2_0/historical_inherited_business_replay.py` runs the unchanged
checkpoint in a separately owned worktree with the locked local tools. The
actual original inventories establish nine native fixture checks and six
importing fixture checks. The three comparators cover 450 extension, 60
governed-creation and 20 update/retry inputs, for 530 distinct observations per
frontend. The native CLI fixture additionally re-executes its complete 450-case
comparison. Compilation, linking and execution remain sequential within each
frontend. Source reads, complete logs, binary identities and cleanup outcomes
are recorded; the original generated binding adaptation remains explicit.

`historical_inherited_business_contract.py` validates complete original
execution, while `check_historical_inherited_business_contract.py` supplies
direct/imported, CLI, corruption and relocation controls in both Python modes.
These new tools are not wired into active CTest routing before their actual
execution and controls qualify. Their ordinary/optimized preflight preserves
both fixture closures and refuses an unknown frontend. Preflight is not
runtime execution acceptance.

The first independent native replay compiled all three observers and passed
the extension comparison, source fixture, CLI controls and complete CLI replay.
Its driver fixture and dependent checks failed because the old script uses
both a resolved repository root and its unresolved `__file__`. The original
script bytes remain unchanged. The failed invocation and its 2,094,181,171-byte
removed source tree remain recorded under
`m7_historical_inherited_original_native/`; its full closure is not qualified.

The narrow location adapter now records the original script location for both
main and imported execution. An independent probe executes the actual unchanged
script in each form: ordinary and optimized Python each pass two valid cases
and refuse two cases (unknown module and changed script bytes). All probe
directories are removed. The first probe's missing dependency-path failure is
retained separately; the final probe explicitly supplies the real dependency
directory. These location controls do not substitute for original C++ execution.

The second replay, `m7_historical_inherited_original_native_location/`, passes
eight of nine checks, including all three complete C++ comparisons. Its remaining
assertion-rewrite check starts Python with `-I`, which deliberately ignores the
audit-hook environment. The isolated imported driver therefore retains the old
location mismatch. This failed invocation and its complete fixture results stay
unchanged; it is not admitted as a fully passing frontend.

The exact-byte location adapters now also cover the original driver-control
script. Its existing isolated launcher resolves that symlink to the unchanged
original script at its required location. A bounded probe uses the actual
`CHILD` launch program extracted from the original assertion-rewrite script;
ordinary and optimized Python each pass all three main/imported/isolated cases
and reject both invalid cases. No original script body, result or C++ function
changes. The later replay will retain all three actual adapter source reads.

The third independent native replay now passes all nine checks in one actual
CTest invocation, including all 530 distinct comparator observations. Its
`original_LastTest.log`, linked registry, JUnit, binary identities, unchanged
602-file original package map and actual source reads are retained under
`m7_historical_inherited_original_native_isolated/`. Its 528,620,269-byte build,
2,094,181,171-byte source checkout and 145,224-byte support directory are removed.
The earlier failed invocations remain failed records.

The native execution contract passes direct and imported verification in both
Python modes. Each mode admits four valid checks and one real CLI selection,
rejects 88 changed receipt/selection/artifact inputs and one invalid CLI
selection, and removes its 484,151-byte owned evidence copy. The current C++
runtime is not executed by these admission controls.

The importing replay now passes all six checks in one actual invocation,
including all 530 distinct observations. Its 1,063,231,953-byte build,
2,094,181,171-byte source and 667,145-byte support outputs are removed. Both
Python modes pass the same four positive, 88 refusal and two actual CLI
decisions, each removing an 891,671-byte evidence copy.

The combined execution qualification is
`m7_historical_inherited_original_qualification.json`, SHA-256
`22e5b2281fc4489fb95386e10e8b3fe53ab359b678745fe62f142947ceab920d`.
It seals fifteen artifacts per frontend. The read-only admission program
permits nine native and five importing receipt routes. It explicitly refuses
the shared current `module_source_contract_bindings` guard. Ordinary and
optimized admission controls each pass ten direct/imported positives, reject
48 substitutions, exercise two valid and two invalid CLIs, and remove their
1,506,492-byte owned mirror. Original execution remains distinct from current
runtime acceptance.

Exact preimages of the three routing owners and both complete current CTest
registries are retained in `m7_historical_inherited_routing_predecessor.json`.
The staged candidate retains 1751 native and 2639 module-configuration test
registrations. It changes only nine native routes, plus five importing routes
in the module configuration. Existing fixtures, dependencies and timeouts stay
intact; explicit historical labels are added. The shared current module source
guard remains outside this family.

The preparation controls validate exact source restoration and synthetic
complete-registry transitions through direct/imported helpers in both Python
modes. They also refuse unchanged old commands, malformed routes, missing or
duplicate rows, lost fixtures, unqualified callers and changes to current or
unrelated checks. This is preparation evidence, not actual CMake configuration
or execution. Apply the exact candidate only after the active native build
finishes, then verify real registrations and the affected CTest closure.

The exact three prepared afterimages are now active. Both configurations
complete successfully. Actual complete registries retain all 1751 native and
2639 module-configuration tests; direct/imported validation passes in ordinary
and optimized Python. Only the nine native and five importing historical routes
change, with their original fixtures, dependencies and timeouts preserved.

An initial module inventory incorrectly used the test preset's `^module_`
filter and contained only 883 tests. The complete-registry validator refused it;
that failed diagnostic remains unchanged. The corrected capture uses
`ctest --test-dir build_modules_native --show-only=json-v1`, preserving the
unfiltered actual registry without weakening the validator.

The active native historical closure passes 9/9. The module-configuration
closure passes 15/15: fourteen historical receipt checks plus the actual current
`module_source_contract_bindings` check. The current guard still executes its
source-validation command and is not delegated to a historical receipt. This
does not claim execution of current importing C++ binaries. Commands, original
CTest logs, JUnit and registry checks are retained in the
`m7_historical_inherited_*routed_execution.json`,
`m7_historical_inherited_modules_route_execution.json` and
`m7_historical_inherited_actual_*routing.json` records.

Status: original execution, sealed admission and active historical routing are
qualified for this family. The two preceding global registration checks below
and final D5 integration remain open. D1/D2 decisions and D6/D7 remain separate.

## Other D5 failures retained by final integration

The complete native `-k 0` build exited 1 with two failed translation units:
the JSON graph observer assumed an owning vector field type and used missing
metadata methods; the Core model test still asserted that recovery had no
fields. The [bounded compatibility fixes](m7_metadata_facade_compatibility.md)
now compile all three affected targets and pass their five-check CTest closure.
Full native compilation is resumed on that corrected candidate.

Two read-only global registration checks also fail before inherited routing
changes: the custom comparison join reaches the historical Option policy's
`exact tested source image` rejection; the paired source join rejects a
changed source prerequisite. Full stderr is retained in
`m7_legacy_registration_join_diagnostic.json`. They need explicit version-aware
source/registration ownership, including the existing current keyword evidence;
passing inherited receipts do not resolve these separate checks.

The bounded correction for those two joins is
`tests/migration_8_2_0/current_comparison_bindings.py`. It keeps the original
160 comparisons, 35 source/native cohorts, 180 source-member selections and
376 narrow-integer observations. It validates the complete actual registration
against the qualified preceding native/module registries, preserves every
fixture/dependency/timeout, and binds current production and acceptance sources
through the existing current-source guard. Historical source contracts and
outcomes retain their exact bytes and declared 5.0.6 origin.

The old 393-test Java keyword execution is historical evidence. The new join
keeps the separate current ten-observation keyword result and explicit current
keyword source identities; it does not require upgraded Java source to equal
the older tested implementation. The two original join scripts remain unchanged.

`m7_current_comparison_binding_predecessor.json` preserves the two routing
preimages, both old join scripts, complete registries and input identities.
The new program prepares exactly two CMake command changes and a narrow adapter
for the preceding routing validator. Direct/imported source/registry corruption
controls run under ordinary and optimized Python before activation. Activation
and real CLI/CTest execution remain pending until the native build is terminal.
This work belongs to D5 and does not add another migration stage.

Both preparation modes now pass: each executes ten valid direct/imported
checks and rejects forty changed source, registry or source-member inputs.
`m7_current_comparison_binding_candidate.json` retains the exact two proposed
afterimages and both control receipts. The CMake dispatch and preceding helper
remain unchanged while compilation is active; prepared checks are not reported
as actual configured join execution.

The subsequent complete current integration run exposed an older positive
extension contract: independent current tests may be added without consuming
historical evidence. The staged join now validates those rows as current,
non-skipping and independent of fixtures, dependencies and historical receipt
programs. Only after that validation does it provide the earlier immutable
registry view to older guards; actual CTest registrations are unchanged.
Historical callers and changes to every preceding registration remain rejected.
Ordinary and optimized controls each pass fourteen positives and fifty-six
refusals. Original preparation receipts remain unchanged.

`m7_current_comparison_binding_extension_candidate.json` is now active. Both
configurations succeed, preserve their complete 1751/2639 registrations, and
pass all eight real join CLIs across both Python modes. The two previously
failing historical entity-runtime registration controls also pass in one
actual 2/2 CTest follow-up. The old global-join scripts and their failed
diagnostics remain retained. The two new global checks still need their full
CTest fixture closure; direct CLI success is not reported as that execution.

The first full global-join closure now completes 39 checks. Thirty-five pass;
two retained source fixtures reject changed current C++ support bodies, leaving
both dependent joins unexecuted. `parity_runtime_error_cli_source_contracts`
rejects the current `teaql_runtime/tests/runtime_completion_tests.cpp` hash;
`parity_logging_cli_source_contracts` rejects the current
`tests/parity/audit_event_probe.cpp` hash. Their 5.0.6 source contracts and actual
failed output remain in `m7_current_comparison_binding_ctest_execution.json`
and its referenced original log/JUnit. These source epochs must be reconciled
explicitly before rerunning the affected closure. No prerequisite is removed,
and the two dependent joins are not reported as passed.
