# D5 native test responsibility review

The retained source review covers the 1,755-entry native registry before the
four new routing checks were added. Its responsibilities are recorded individually in
`measurements/migration/2026_11_23_rust_8_2_0/m7_native_test_epoch_review.json`.
The native routing and shared-check closure now passes 325/325. Full current
integration and the remaining importing routes stay open; see the final section.

| Responsibility | Entries | Acceptance boundary |
| --- | ---: | --- |
| Current C++ binary regression | 748 | Execute current kernel/application checks, including retained generated fixtures where applicable. Origin alone does not make a check historical. |
| Current migration source, control or comparison | 280 | Preserve each current check's exact cases, source binding and fixture obligations. |
| Shared current source/registration guard | 29 | Verify active consumers after independently admitting historical routes. |
| Individually retained current regression | 9 | Keep filename configuration, active module paths and their controls, generated API compile checks, four privacy/cleanup checks and clock boundaries current. |
| Mixed current resource-lifetime / historical business-result regression | 1 | Current cancellation, close and expired-reference checking remain active. The corrected selected-service fixture passes all 143 inputs; unchanged-data business results separately retain the 5.0.6 corpus. |
| Already qualified historical receipt route | 399 | Validate its declared complete original execution; do not count it as current C++ execution. |
| Direct historical corpus comparison | 88 | The literal corpus and baseline-checked helper select Rust 5.0.6 outcomes. |
| Other historical comparison or source/admission prerequisite | 201 | Preserve its version-bound original source, corpus, provenance, registration or corruption-control responsibility. |

The totals are 1,067 current/shared responsibilities and 688 historical
responsibilities. Classification does not imply that all current checks pass,
or that every binary independently proves Rust 8.2.0 parity.

## Evidence and source authority

The 88 direct comparisons cover 132,152 retained observations. Their exact
programs delegate literal corpora to `compare_values.main`; that helper requires
the corpus baseline to match `upstream.lock.json`. Every one of these corpora
declares Rust commit `fe82a18982415f1746df9a2cf7c42f5e9abdc6d3`.
`m7_test_epoch_thin_comparison_review.json` binds the program, helper, corpus and
lock hashes to the original complete native source snapshot.

The remaining 201 entries use 166 programs. The review records the concrete
local source/import paths leading to their historical corpus, source receipt,
baseline lock or version-bound registration. Dynamic transaction family names
and three `import ... as ...` control bindings were inspected directly. The
review retains source hashes and existing authority-asset identities; it does
not infer responsibilities from a filename or a passing result alone.

The original native epoch is
`docs/parity/current_full_native_after_receipt_repairs_terminal_5_0_6.json.gz`
(SHA-256 `069e8f05dee44c09f3c76b6a1471bc9cfdc4dddb56af166bb7ba7ed162d5c6c0`).
Its complete registry and JUnit cover the same 1,103 checks with no failures,
errors or skips. Its source snapshot is
`docs/parity/current_full_native_after_receipt_repairs_inputs_5_0_6.json.gz`
(SHA-256 `f6b1c918896d58719991f69a539d304e2c988463a67b69b2057b70c49500fa5d`).
The terminal receipt binds that exact snapshot and records unchanged inputs and
native artifacts through execution. Historical source-chain checks use this
original snapshot, rather than the migrated producer's current working tree.

## Activation obligations

The static fixture review in `m7_native_epoch_fixture_review.json` finds 40
current-to-historical fixture edges, 40 direct historical dependencies and
19 historical fixture owners still needed by current checks. No fixture owner
is missing. Selecting current names alone would still bring those owners into
CTest execution. The activated route discharges their historical responsibilities
and preserves the current consumer edges.

All existing names and historical data are preserved. The source review alone
did not change CTest selection. Subsequent activation has these obligations:

1. Preserve and validate complete actual registrations and their source
   transitions. Historical source fixtures must still discharge their original
   responsibilities; current consumers must retain their required checks.
2. Provide an explicit historical entry point using matching original execution
   or qualified complete original evidence. Do not run an old comparison against
   the current implementation and treat an expected version difference as a
   runtime defect.
3. Finish the current resource-replacement fixture correction and execute its
   complete current lifetime closure. One corrected source assertion does not
   prove the other profiles or all 143 cases.
4. Reconcile the module registry separately, then execute the complete relevant
   current selection and required MIPS scope. The additional importing source
   review is complete; its 158 remaining historical routes are not yet activated.

The [execution follow-up](m7_test_execution_plan.md) retains the original failed
invocation, successful current selections, installed application and remaining
D5-D7 boundaries. D1/D2 still require their explicit dispositions.

## Qualified standalone historical entry point

The remaining 289 native historical responsibilities now have an explicit
read-only entry point:

```bash
source scripts/toolchains/activate.sh
python3 -B tests/migration_8_2_0/historical_native_epoch.py
python3 -B tests/migration_8_2_0/historical_native_epoch.py \
  --check-test context_defaults_rust_parity
```

It verifies the exact complete original terminal receipt, input snapshot and
source responsibility review. The receipt retains all 1,103 passing native
checks, 708 unchanged executable identities, eight unchanged library/tool
identities and 12,151 original inputs. The admission checks the declared source
authority hashes against that snapshot. It executes neither the current C++
runtime nor importing code and cannot admit a current check or a module test
under this native evidence.

`m7_historical_native_epoch_controls.json` records ordinary/optimized and
direct/imported qualification. Each mode passes three valid admissions, fifteen
refusals and four actual CLI decisions. The controls exercise exact relocation,
missing/changed/aliased input files, current/imported/unknown test refusals and
the emitted 289-name CMake role list. All owned evidence mirrors are removed.
No historical source or observation is rewritten. Actual CTest routing and its
registration/fixture controls now pass as recorded below.

## Activation and importing follow-up

The preceding preparation boundary is now followed by actual native activation.
`m7_native_epoch_routes_and_shared_ctest.json` records a passing 325-entry
closure, including all 289 new historical routes and the shared current guards.
The canonical current resource route separately passes its complete existing
143 inputs and 174 result comparisons. The execution plan retains their exact
source epochs and the original failed invocation.

The importing review is separate: `m7_imported_test_epoch_review.json` assigns
all 888 additional importing entries. It retains 420 current execution/checking
responsibilities and 468 historical responsibilities, of which 310 already have
qualified routes. The other 158 have a standalone matching entry point:

```bash
source scripts/toolchains/activate.sh
python3 -B tests/migration_8_2_0/historical_imported_epoch.py
python3 -B tests/migration_8_2_0/historical_imported_epoch.py \
  --check-test module_document_service_async_rust_parity
```

This checks actual original importing evidence: a complete unchanged 785-test
epoch for 156 entries, plus separate ordinary/optimized narrow-codec execution
for two entries. It refuses current importing checks, header-only names, unknown
names and missing/modified/aliased evidence. Ordinary and optimized controls each
pass six direct/imported positive decisions, 38 refusals and four actual CLI
decisions. Their 11,144,520 bytes of owned evidence mirrors are removed after
execution. `m7_historical_imported_epoch_controls.json` retains the commands and
results. The standalone entry point and CTest activation of those 158 importing
routes are qualified. The actual affected closure passes 180/180, including
current source obligations and three current importing consumers.

The routing implementation adds one project-owned dispatch handler before
the existing native handler. It replaces exactly those 158 module commands
with the qualified importing entry point and append historical labels, retaining
all other arguments, names, fixtures and current commands. Four module-only
registration/control checks verify the complete successor. Native routing
and configurations with historical routing disabled keep their existing behavior.
The exact `cmake/historical_query.cmake` and current native-routing guard
before-images are retained in `m7_imported_epoch_routing_predecessor.json`.
Preparation passes ordinary/optimized and direct/imported validation before
activation. Actual registration contains 1,759 native and 2,651 module-profile
entries and passes the same eight actual-snapshot validations. Four minimal
CMake switch configurations also pass, removing their 144,261-byte owned output.
The actual 180-test closure is retained in `m7_imported_epoch_routed_ctest.json`.
Historical admissions remain distinct from current C++ execution.
