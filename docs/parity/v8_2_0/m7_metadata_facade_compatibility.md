# D5 metadata facade compatibility corrections

Final integration exposed C++ compatibility gaps around the shared metadata
field facade. Preserve the original field syntax and explicit Context
ownership rather than requiring application/test callers to replace ordinary
string operations throughout their code.

## Required corrections

- Add constrained string-view-compatible constructors to `Json` and `Value`.
  They delegate to the existing allocator-explicit string-view constructors;
  no source storage is retained and no default allocator owns Context data.
- Forward `MetadataField.assign`, `append` and `operator+=` through its COW
  write view. Rename the private replacement helper to keep ordinary public
  string assignment callable. Existing allocator-aware field replacement stays
  unchanged. Mutating one descriptor must preserve an unchanged shared peer.
- In `InMemoryMetadataStore::register_entity`, explicitly read the previous
  symbols pointer before the conditional expression. GCC 14 rejects mixing
  `nullptr` and the field-wrapper class, while Clang accepts the old expression.
  The explicit pointer read preserves lookup, validation and layout behavior.

These are compatibility/portability corrections. They add no provider, ownership
domain, runtime dependency, implicit Context retention or business-policy rule.

## Source and acceptance

Complete predecessor sources, failed build logs and exact candidate afterimages
remain under `measurements/migration/2026_11_23_rust_8_2_0/` using the
`m7_registry_portability_` and `m7_metadata_facade_` prefixes. Source admission
keeps the historical metadata transition unchanged and validates the explicit
later candidate layers. Every unrelated production owner remains exact.

The collection regression must cover the actual descriptor fields and a type
with both string and string-view conversions; ordinary literal/numeric
construction; embedded NUL bytes; COW mutation isolation; destination allocator
identity; source Context destruction; and a null default PMR resource.

Required execution is targeted native and ASan/UBSan collection checking,
compilation of the previously failing observers/SQL compiler fixture, and
resumed final native/module/MIPS integration. Pure source validation is checked
through ordinary/optimized Python and imported controls. It does not establish
execution acceptance. Sanitizer leak scanning remains disabled.

The native collection regression and all twenty-six original SQL compiler
contracts pass. Both previously failing observer targets compile. The focused
ASan/UBSan collection execution also passes with no diagnostic; its exact
command, candidate identity and binary hash are retained in
`m7_metadata_facade_sanitize_execution.json`. Leak scanning was disabled.
Registry, facade and original metadata source controls pass in ordinary and
optimized Python, including imported validation helpers.

The focused CTest invocation passes five of six checks. The remaining inherited
Business-ID comparison uses the historical adapted Rust 5.0.6 corpus against
the current runtime. Its complete 450-case differences and original failed
CTest log are preserved in `m7_inherited_business_legacy_gaps.json.gz` and
`m7_focused_ctest_historical_failure.log`; the diagnostic summary also records
diagnostic and clock-field differences, not just the first storage/logical-name
example. The old source/corpus/original-execution verifier still passes.
Historical routing needs reconciliation before final integration acceptance;
no current inherited Business-ID parity is inferred from that receipt.

Status: targeted source, native and sanitizer corrections are qualified. Final
native/module/MIPS integration and historical test routing remain in progress;
M6/M7 and the complete goal remain open.

## Range overload and physical-schema caller follow-up

The resumed full native build then failed in two additional translation units.
`m7_final_native_build_retry3.log` retains both compiler diagnostics. The
unconstrained metadata `operator*` caused a hard error while `std::ranges::count`
considered its iterator overload for a metadata collection. Both const and
mutable dereference overloads now require an underlying dereference expression.
Collections therefore use their range interface, while optional and pointer
fields retain their existing dereference behavior. A regression exercises the
actual mutable/const range algorithm and optional-field COW isolation.

The direct physical-schema fixture still called the earlier internal signature.
Its flat model list now supplies both the ordered physical entities and the
complete logical model list. Existing foreign-key/order/error expectations stay
unchanged; this is a current fixture adaptation, not a historical result edit.

All task-owned native/module/MIPS compiler processes were terminal before the
shared header edit and pinned formatting. The new single-production-owner
transition is sealed by `m7_metadata_range_predecessor.json` and
`m7_metadata_range_candidate.json`. Earlier registry/facade controls retain their
original stage expectations and independently check the qualified successor
chain. No old receipt is relabeled as execution on this new candidate.

All eight ordinary/optimized source-control programs pass: 24 direct/imported
positive decisions and 328 rejected corruptions across the original metadata,
registry, facade and new range stages. The three affected native targets compile.
The first execution passes collection and runtime registration, but rejects the
schema fixture's historical `NUMERIC` Decimal declaration. That failed three-test
invocation remains in `m7_metadata_range_execution.json`.

The locked Rust 8.2.0 provider tests use `DECIMAL_TEXT`, `TEAQL_DECIMAL` collation
and `teaql_decimal_valid` checks for both covering/narrower shapes and emitted
DDL. The current C++ fixture now retains those exact three source declarations;
its physical and logical descriptor spans are identical because these fixtures
describe flat tables. No production schema behavior changes. Rebuilding and
running the affected schema test passes; commands, both source hashes and the
actual command log are in `m7_schema_fixture_execution.json`. The earlier two
passing tests are not rerun or relabeled as one successful three-test invocation.
All 2234 handwritten C++ files pass the pinned formatting check.

The complete native build is resumed with Ninja `-k 0` to collect independent
remaining compilation failures in one run. Modules/MIPS resume after native
source compilation is settled. Their previous interrupted invocations remain
explicitly interrupted. The earlier targeted sanitizer result belongs to its
recorded facade candidate; it is not a new range-candidate execution claim.
Final native/module/MIPS integration remains open.

## Remaining native compilation fixes

The complete `m7_final_native_build_retry4.log` records exactly two failed
translation units and exit code 1. The build and its children are terminal.

- `teaql_json_graph_decoder_probe` needs reverse iteration and `pop_back` on
  collection fields. The correction adds constrained forwarding through the existing
  read/COW-write views, and constrain `operator->` to pointer-like fields.
  Standalone reversed collections in the probe must remain explicitly
  allocator-bound `Vector<PropertyDescriptor>` / `Vector<RelationDescriptor>`
  values; a field facade is bound to its descriptor, not a new owning container.
- `teaql_core_model_tests` still asserts that recovery has no mutation values.
  Locked Rust `teaql-core/src/mutation.rs:643` defines `RecoverCommand.values`
  and its `value` builder. The obsolete test contract now requires the
  current fields and builder, without removing recovery edits from the runtime.

The source edit followed the terminal build. All 2234 handwritten C++ files
pass pinned formatting. The collection regression covers reverse iteration,
mutation/removal isolation from shared metadata, optional arrow access with the
explicit allocator and raw-pointer arrow access. The exact one-production-owner
change is recorded in `m7_metadata_collection_predecessor.json` and
`m7_metadata_collection_candidate.json`; earlier checkpoints remain unchanged.
All three affected native targets compile and link. The focused CTest invocation
passes all five checks: Core model, Core collection, both required source
fixtures and the historical JSON graph decoder comparison. The latter matches
all 24576 observations against its retained 5.0.6 corpus; it is not relabeled as
8.2.0 parity. Exact commands, binary identities, JUnit, original CTest log and
complete registration are retained in `m7_metadata_collection_native_execution.json`
and its referenced files.

The changed source gate passes direct/imported controls in ordinary and optimized
Python: each mode admits four valid decisions and rejects sixty corruptions.
`m7_metadata_collection_source_controls.json` preserves both actual outcomes.
These fixes remain inside D5; they do not introduce another stage or platform
requirement. Full native/module/MIPS integration and the other finite exits stay
open.

The two affected Core targets also compile and link with the locked OpenWrt
GCC 14.3 MIPS preset. Both executables are ELF32, big endian, MIPS artifacts.
Their actual CTest commands use the configured QEMU emulator, and both tests
pass in one invocation (2/2). This covers the new collection/arrow constraints,
COW isolation, explicit allocator regressions and updated recovery contract on
the cross toolchain. `m7_metadata_collection_mips_execution.json` retains the
complete build/test commands, ELF headers, sizes, hashes, actual registry and
original logs. It is focused MIPS/QEMU evidence, not full cross-profile acceptance
or execution on the physical router.

The complete native default build now succeeds at exit code 0. Its unmodified
log, active source candidate, toolchain/reference lock hashes and complete
1751-test registry are retained in `m7_final_native_build_retry5_execution.json`.
The same two Core targets also compile/link through the named-module frontend
and pass 2/2 actual importing executions, recorded in
`m7_metadata_collection_modules_execution.json`. These are focused module checks,
not the complete module suite.

The current native migration selection completes 641 checks: 638 current
entries and three automatically included historical fixtures. It passes 633
and fails eight. The complete failed invocation remains in
`m7_current_native_migration_execution.json` and its original logs/JUnit.

Four failures came from an obsolete test assertion calling `back()` on the
intentionally omitted inner request trace. The projected outer chain already
owns that business intent. The assertion now checks the retained outer chain
and the empty duplicate; production projection behavior is unchanged. All
twenty query-request checks pass in the affected follow-up, including ordinary
and optimized Python controls. `m7_query_request_fixture_execution.json` binds
the corrected fixture, binary and exact invocation.

Two registration-control failures concern the older independent-current
positive extension contract; their versioned routing follow-up passes 2/2.
The remaining two inherited graph checks reject Checker label-fallback
diagnostics rather than a failed runtime process. Actual replay exits 0 for
all 24 workflows. The retained stdout still passes the unchanged 108-observation
comparison with its existing explicit recovery exceptions. Per-case evidence
identifies exactly one fallback diagnostic in each lifecycle, governance,
partial-parent and recovery-rejection scene, twelve in total. The active
diagnostic contract is now qualified: all four ordinary/optimized differential
and control CTest entries pass. Its direct/imported source-transition controls
admit six positive decisions and reject eighteen corruptions in each Python
mode. `m7_inherited_graph_diagnostic_execution.json` and
`m7_inherited_graph_diagnostic_source_controls.json` retain the actual results.
The gate requires the exact twelve known diagnostics and rejects missing,
extra or unknown output; raw observations remain unchanged.

All eight failures in the initial 641-check invocation have therefore passed
their affected follow-ups. This does not relabel that invocation as 641/641.
The complete 1751-test native run subsequently finished; its terminal result
is recorded below. Two
previously observed legacy source fixtures still compare current support
files against their old 5.0.6 identities. The old runtime-error Debug corpus
also lacks the `CheckResult.presentation` field present in locked Rust 8.2.0.
These are version-selection and compatibility issues, not security approval
failures. Preserve both source epochs and diagnose the complete test results
before changing runtime behavior. Full D5 acceptance remains open.

The runtime-error Debug difference now has a direct current-reference check.
The unchanged observer and value fixture execute all 1174 retained inputs
against clean locked Rust 8.2.0, then against the current C++ binary. All 1174
outputs match; both complete raw streams also have the same SHA-256. No output
normalization is applied. The original build uses its locked standalone example
resolution with only the already-locked Core/SQL dependencies added to the
observer root. Its temporary source/build tree is removed. Full provenance,
commands and raw outputs remain in
`m7_runtime_error_debug_8_2_0_original/`, including `current_comparison.json`.
This requalifies those inputs on 8.2.0; the historical 5.0.6 corpus stays intact.

## Native fixture follow-up

The complete run exposed three additional fixture issues. Their corrections
are in `m7_native_fixture_transition.json`; production remains at the same
497-owner candidate.

- The Context reference test must count the two managed Global objects used by
  default logging. Its two application objects therefore require four Global
  identities, while the User limit, bitmap-page boundary and exhaustion checks
  stay unchanged. Initialization fault injection uses an explicitly managed
  logger; Global string fault injection uses a User-owned logger. Both keep
  logging-cache allocation and failure state outside the memory scenario.
- Unique-identity JSON hydration measures 95, 691 and 60253 arena requests for
  1, 100 and 10000 children: one more fixed request than the old ceilings.
  The source still appends an additional native view only for a repeated
  identity. The corrected ceilings retain the per-identity allocation bound.
- Core's HTTP/storage protocols depend on the existing asynchronous foundation.
  The layer checker now expects `teaql::async` beside `teaql::memory`; it still
  rejects SQL/provider dependencies and direct SQLite symbols in the runtime.

Before application, both full C++ tests pass independently, and the layer
checker passes four valid and sixteen invalid decisions across direct/imported
and ordinary/optimized execution. Their owned outputs are removed: 2105791,
15598876 and 22498 bytes respectively. Source-mode target validation remains
separate. The ongoing complete run retains its earlier binaries and failures;
these corrections cannot turn it into an all-passing invocation.

Both affected native targets now rebuild successfully. Their four configured
commands pass directly: Context references, early Global-close rejection,
unique-identity JSON allocation and compiled runtime layer boundaries. This is
recorded in `m7_native_fixture_execution.json`; it is not another CTest run.
Pinned formatting passes for all 2234 files and the production map is unchanged.
The layer gate also passes four direct/imported positives and sixteen refusals
across ordinary/optimized Python. The three successful preflights remove
17,727,165 bytes of temporary outputs; their compact sources and reports remain.

## Current runtime-contract fixture checkpoint

Eight further existing binary checks now pass after their expectations are
aligned with the locked sources. No production function changes are required.
`m7_runtime_contract_fixture_checkpoint.json` binds their current binaries,
eight fixture owners, complete before-images and actual successful commands.

- Rust Core's `Value::try_i64` rejects fractional Decimals. Dynamic reads and
  sample assignment retain the original Decimal operand without truncating
  native integer storage.
- `SelectQuery::prepare_for_list` bounds the outer materialized result. Nested
  relation/enhancement populations keep their declared limits and offsets;
  the outer limit still rejects overflow.
- Generator 4.3.0 converts a request through its complete `QuerySelection`.
  Consuming ordinary and marker queries retains options, projections and child
  enhancements; `coreQuery()` remains the explicit bare snapshot. Relation
  membership uses the complete converted child query as the template specifies.
- Counter exhaustion checks require the same `IdGeneration` error repeatedly
  without wrapping. SQLite's type fixture covers Binary explicitly
  and requires `DECIMAL_TEXT`, its collation and its validation constraint.

All 2234 handwritten files pass pinned formatting. Earlier failed runs remain
failed records, including the intermediate query invocation that passed Core
pagination before reaching the obsolete marker expectation. The successful
follow-up records cover the corrected marker and all remaining request checks.
These eight focused results do not close D5 or replace the complete native
invocation recorded below.

## Complete native invocation

The existing complete invocation has terminated at exit code 8: 1616 tests
passed, 108 failed and 27 did not run because their required fixtures failed.
All 638 `migration_8_2_0`-labeled entries passed. This selected result does not
make the complete registry green and does not close D5. The original registry,
JUnit, log and every failed/not-run entry remain in
`m7_full_native_ctest_execution.json` and `m7_full_native_ctest_failures.json`.
Some obsolete fixture failures have separately passed rebuilt follow-ups; they
remain failures in the original invocation.

The finite continuation is documented in `m7_test_execution_plan.md`: isolate
current test processes, complete the pinned SQL fixture transition, select the
correct current or historical reference for each gate, then execute the settled
current selection and consumer milestones. A shared `off.lock` was left intact
because its owner was not established. No security-approval rejection was
observed; these are source-version, test-isolation and C++ lifetime issues.

## Graph, SQL and process-isolation follow-up

Six existing native commands now pass together in individually owned temporary
directories. `m7_isolated_fixture_checkpoint.json` binds their source identities,
binary hashes, exact commands, complete output and cleanup results. Production
remains at the same 497-owner candidate.

- Ledger snapshot checks retain frozen write values while later callback changes
  stay pending. Required-field checks supply an explicit modeled NULL rather than
  an unknown field. Version exhaustion rejects before mutation dispatch.
- Graph planning rejects an unknown entity before provider access, including a
  Remove operation; the known-entity Remove path keeps its delete intent.
- The entity-save fixture declares the payment and payment-attempt scalar and
  relation fields present in the locked Rust fixture. All seventeen original
  entity-save contracts pass.
- Validation expects the current Chinese Required message, including its object
  location. The state-bridge fixture follows the current core-hook-before-pending
  order and rejects missing state without invoking a typed fallback.
- SQL dialect fixtures separate ordinary function calls from statistical queries
  and order only by selected statistical results. The test hook implements its
  simulated GBK behavior instead of calling an unsupported default.

The SQL test also exposed a test-harness lifetime error: a Context-borrowed
`SqlCompileError` reached its destructor after the Context had been destroyed.
The fixture now handles that error within the live Context and converts the
diagnostic to an owning standard exception when retention is required. A focused
regression inspects that standard exception after Context destruction. The same
SQL dialect binary passes under ASan/UBSan with leak scanning disabled; its exact
options and zero exit status are in the checkpoint. This is one targeted
sanitizer execution, not a complete sanitizer suite or a runtime error-ownership
redesign. The seven executions remove 24,738 bytes of disposable child output.

The separately pinned SQL executor fixture now selects its literal statistical
order expression and checks the resulting additional projection binding. The
exact before-image, source transformation, positive/negative controls and guard
transition are retained in `m7_statistical_fixture_source_predecessor.json` and
the four `m7_statistical_fixture_source_controls*.json` reports. Ordinary and
optimized source binding checks still pass for all 497 production and 716
acceptance owners. All sixteen original SQL executor contracts pass in
`m7_statistical_fixture_execution.json`; its cache, binding-order and private-value
checks remain active.

`scripts/run_isolated_test.py` and `cmake/isolated_tests.cmake` now provide the
development-only process runner and registration helper. Real process controls
pass in ordinary/optimized Python through direct/imported execution: success and
failure status, exact arguments, standard input/output/error, inherited
environment, separate concurrent directories, SIGINT/SIGTERM forwarding,
cancellation escalation and wait-before-cleanup. The CMake controls configure
and execute five real CTest registrations in each mode, preserving empty and
semicolon arguments, fixture properties and environment. External, disabled and
cross commands retain their ordinary invocation. All owned control directories
are removed. The main dispatcher does not include the helper yet; registration
integration and the corresponding qualified transition remain open.

## Main test-launcher integration

Native test isolation is now registered through CMake's `TEST_LAUNCHER`
property. The property is set only on project executable targets in a native
test configuration. Historical receipt dispatchers, external tools and cross
executors keep their existing invocation. The source dispatcher gains only the
isolation include; the comparison join validates the exact successor registry
before exposing its preceding view to older guards.

`m7_isolated_native_launcher_predecessor.json` retains the complete source
before-images and both original registries. Native has 1751 original entries;
modules has 2639. CTest omitted 743 unbuilt module-program commands from its JSON.
The original generated test files were interpreted by CMake before activation
to recover those configured arguments. Every already visible command matches
that extraction exactly. Raw registries and generated test files remain in
`m7_isolated_native_launcher_generated_commands.json.gz`; missing programs are
not represented as executed tests.

The qualified native/module registries now have 1755/2643 entries. All 748/1123
configured binary commands gain precisely the runner prefix, while their
arguments and properties remain unchanged. Exactly four independent current
registration/control tests are added per frontend. Ordinary and optimized
controls reject nine corruptions, including a missing launcher, altered
argument, wrong runner, missing/duplicate test, fixture change, disabled test,
changed control command and unrelated addition. Four actual module CLIs pass;
this is registration evidence, not module C++ execution. The existing source
guard still passes for all 497 production and 716 acceptance inputs.

The first actual native selection runs 756 entries and passes 751. It preserves
five failures in `m7_isolated_native_launcher_execution.json`: one historical
example-log expectation and four constructor fault sweeps. No common logging
lock is removed and no failed invocation is relabeled as passing.

The constructor diagnostic records a scheduled ninth failure after only eight
upstream allocations in a successful independent construction. The fault did
not occur. The test now records whether the allocator actually threw: every
reached fault must reject publication; an unreached fault must lie beyond a
successful construction. User-block release, explicit recovery, Global teardown,
typed object limits and a nonempty actual fault sweep remain required. All
twelve actual isolated constructor CTest entries pass at exit code 0 in
`m7_isolated_constructor_fixture_execution.json`. The original source, failed
diagnosis and complete follow-up output remain retained.

The example-log expectation has fresh current-reference evidence. An independent
observer uses the unchanged locked 8.2.0 example models, adds explicit query
comments and continues CRUD from returned saved state, matching the retained
C++ application adaptation. Four complete original observations succeed:
business rows and provenance for both CRUD and relations. External packages
match the original Cargo lock; original source and lock stay clean. The owned
332,432,195-byte build directory is removed. The initial lock-collection failure
and successful retry remain separate records.

`runtime_examples_provenance_8_2_0.json` preserves those exact current results:
twelve CRUD log records and twenty-three relationship log records. CRUD has
one additional post-delete state-load Select relative to 5.0.6. The current
C++ test compares full rows and the exact current provenance; its existing
historical argument still checks unchanged business mutation operations and
audit intent. Context deep-copy retention and graph rollback checks stay active.
Historical original logs and the D4 unchanged-stock example failures remain
unchanged. This is an application adaptation and source-version correction,
not another runtime compatibility exception.

## Complete binary retry and remaining observer-parent integration

The rebuilt selection passes all 756 entries in one invocation at exit code 0,
including the corrected example test and all constructor paths.
`m7_isolated_native_launcher_execution_retry.json` retains its exact source
identities, selection, JUnit and log. Final pinned formatting applies/checks all
2234 handwritten files and preserves those verified fixture hashes.

The separate complete migration-label invocation runs 645 entries, including
three automatically required historical fixtures. It passes 629 and fails
sixteen; the original failed run stays in
`m7_isolated_current_migration_execution.json`. Fourteen failures come from
external Python comparison parents whose C++ child processes still inherit the
shared build directory. `TEST_LAUNCHER` on a C++ target does not apply when a
Python comparator starts that executable directly. The remaining two failures
come from older controls that add a legitimate independent current row to the
logical parent registry.

The registry correction keeps actual successor admission strict, while logical
parent views reuse the already-qualified independent-current extension rules.
The native and module preflights pass ordinary/optimized, direct/imported
execution: exact registered rows stay protected, independent script/native
extensions pass, and eleven invalid extension roles are rejected. Historical
fixture consumption and ownership, disabled/skipping peers and historical/join
callers remain forbidden. All six actual native registration/control tests pass
in `m7_isolated_registry_extension_execution.json` after activation. No CMake
command, fixture edge or production source changes in this correction.

All fourteen unchanged configured comparison commands also pass when their
Python parent runs through the isolated runner. Their exact commands and complete
output remain in `m7_isolated_observer_parent_followup.json`. The comparisons
retain their original cases, expected records and diagnostics; no observation is
normalized. Main CTest registration of these parents is still open, so these
follow-ups do not relabel the 629/645 invocation as passing.

The next bounded change is to give the seven known comparison families an
explicit imported Python test target with the existing `TEST_LAUNCHER`. Use it
for the fourteen ordinary/optimized observer invocations; retain ordinary
control invocations where the declaration shares a gate loop. Qualify the exact
`tests/migration_8_2_0/CMakeLists.txt` and source-guard transition, then verify both
actual registries and the affected CTest entries. Keep comparator code, cases,
expected outputs and runtime behavior unchanged. The runner/helper is a test
facility and does not become a runtime dependency.

A read-only audit also locates the complete retained 5.0.6 native epoch:
`current_full_native_after_receipt_repairs_terminal_5_0_6.json.gz` contains all
1103 distinct successful registry/JUnit entries, zero failures/skips, unchanged
source/native artifacts and the exact old runtime/generator references. Every
one of those test names remains in the current 1755-entry native registry, which
adds 652 names. `m7_historical_full_epoch_diagnostic.json` records the checked
identities and set comparison. This supplies an original evidence basis for
reference classification; it changes no routing and claims no current 8.2.0
execution. Applicable current kernel regressions must stay current.

## Observer parents registered and current selection qualified

The fourteen Python comparison parents are now registered through the imported
`teaql_isolated_probe_python` test target. CMake applies the existing launcher
to that Python parent, so the C++ subprocess inherits its owned directory.
The seven comparator implementations, their cases, expected observations and
diagnostic comparisons remain unchanged. Gate-loop control invocations keep
their existing interpreter. Historical routes and cross executors keep their
previous commands. The Python target is a development test facility and is
absent when testing is disabled.

The transition preserves exact source before-images in
`m7_observer_parent_predecessor.json`. Its current source guard admits only the
bounded declaration change, while retaining all 497 production and 716
acceptance obligations. Both complete registries retain 1755/2643 entries and
748/1123 native/module binary launchers, adding the runner prefix to precisely
fourteen observer parents each. No existing argument or fixture property
changes. Ordinary/optimized and direct/imported controls admit the two exact
source transitions and reject fifteen source corruptions, eleven registration
corruptions and eleven invalid independent-row extensions per profile.

Real CMake controls also execute the imported Python parent with empty,
semicolon and whitespace arguments, then check disabled/cross variants without
the launcher. All nine child executions pass in each of the four control modes;
their temporary directories are removed. Four actual module registration/control
CLIs pass; module binary execution remains a separate D5 requirement.

All twenty affected actual native CTest entries pass in
`m7_observer_parent_execution.json`. The complete follow-up uses every added
current migration name rather than labels alone: five current checks lacked
the migration label. It passes all 647 selected current entries plus three
automatically required historical fixtures, **650/650 at exit code 0**, in
`m7_observer_parent_current_execution.json`. The full selection, log, JUnit and
LastTest output are retained. Previous failed invocations remain unchanged.
No new sanitizer, MIPS or physical-device execution is claimed for this
test-registration change.

`m7_test_epoch_review_inventory.json` inventories every current native entry
against the original 1103-name epoch. It leaves unresolved source epochs explicit
instead of selecting a role from a test name or a passing result. The separate
`m7_test_epoch_current_regression_review.json` records eight original-origin
checks that must remain current, including C++ API compilation, current path
validation, log privacy and callback-close behavior. This is partial source
responsibility review; default test selection and historical routing have not
changed. Final reference classification, installed/importing consumers,
cross-architecture qualification and D6/D7 remain open.
