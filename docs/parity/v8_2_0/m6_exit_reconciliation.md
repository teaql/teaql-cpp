# M6 source responsibilities and finite remaining work

This review follows the original [M6 delivery requirements](m6_generator_delivery_plan.md).
The agreed M6/M7 exits are complete; the [final handoff](final_baseline_handoff.md)
records the explicit dispositions, qualified source baseline and retained history.
Generator 4.3.0 and Rust 8.2.0 remain at the exact commits in
`migration_targets.lock.json`. Historical reports keep their original source
checkpoints, outcomes and limitations.

## Source-review boundary

The [source index](generator_source_inventory.json) contains 121 files, 167 core
template condition locations, 66 other template condition locations, 66 literal
attribute reads and 18 builtin scalar mappings. The accompanying
`m6_source_responsibility_review.json` routes every indexed file and condition
to the responsibilities below. Routing is a source review, not executed branch
coverage. Referenced component reports retain the actual models, inputs,
profiles, original source refusals and accepted spelling adaptations.

The review also checks the direct `ReverseRelationNaming.oneToOne` dependency:
it reads `relationType=oneToOne`. Both the current model-JSON fixture's
`school_profile` and the current request fixture's `profile` declare that
attribute; the corresponding JSON/query checkpoints include their actual
to-one behavior. This is an additional bounded helper review, not a claim to
have inventoried every transitive Java utility.

## M6 requirement reconciliation

| Original slice | Authoritative component evidence | Current disposition |
| --- | --- | --- |
| M6a: compiler/reference assembly | [Compiler/metadata](m6_compiler_metadata_checkpoint.md), [current formal delivery](m6_current_consumer_delivery_checkpoint.md), [scalar configuration](m6_scalar_configuration_checkpoint.md) | Exact current pair, compiler/sysroot/dependency identities, complete current configuration, scalar carriers, source manifests and actual formal jobs are qualified. Historical/mixed/unknown inputs retain their own refusals. |
| M6b: metadata and generated execution | [Shared metadata foundation](m6_compiler_metadata_checkpoint.md), [governed graph](m6_checker_model_delivery_report.md), [inherited consumers](m6_inherited_consumer_checkpoint.md), [scalar SQLite](m6_scalar_sqlite_checkpoint.md) | Runtime-first mechanics and thin adapters have component qualification. Both inherited decisions below are accepted as precise compatibility exceptions. Source refusals are explicit terminal boundaries, not successful behavior. |
| M6c: regenerable implementation boundary | [Library delivery](m6_library_delivery_checkpoint.md), [current consumers](m6_current_consumer_delivery_checkpoint.md) | `lib/`, complete source manifest, outside guidance/markers and exact C++ 0.2.0 dependency/version refusals are implemented and exercised. Public C++ 0.1.0 remains immutable. |
| M6d: editable console | [Console](m6_console_delivery_checkpoint.md), [fresh console delivery](m6_current_consumer_delivery_checkpoint.md), [complete application workflow](m6_domain_workspace_checkpoint.md) | Real local target registration, source/package selection and regeneration preservation pass. D3 adds the complete twelve-case graph workflow beside the unchanged smoke: both tests pass in source and installed-candidate modes. |
| M6e: progressive guidance/markers | [Query/E](m6_progressive_assist_checkpoint.md), [runtime customization](m6_runtime_custom_assist_checkpoint.md), [recovery/composition](m6_recovery_action_checkpoint.md), [Debug traces](m6_debug_trace_checkpoint.md) | Current action examples, model/field discovery, explicit capability boundaries and durable markers are qualified by their declared models/profiles. The field/configuration review must retain each evidence scope. Public Agent Kit/service deployment is separate. |
| M6f: runtime selection and consumers | [Formal delivery](m6_current_consumer_delivery_checkpoint.md), [matching/rollup/IDs](m6_remaining_consumer_checkpoint.md), [inherited](m6_inherited_consumer_checkpoint.md), [JSON/E](m6_json_expression_consumer_checkpoint.md) | Actual current imports, isolated installed headers/modules and incompatible-target refusals pass for the declared workflows. Final domain workspace and release-format handoff remain explicit; individual matrices are not renamed as one complete migration gate. |

## Configuration responsibilities

| Responsibility | Source interpretation and evidence |
| --- | --- |
| Builtin and configured carriers | `RustTypeNaming` has 18 builtin mappings; Integer uses an i64 carrier with a distinct i32 business range. [Builtin/scalar](m6_scalar_configuration_checkpoint.md), [SQLite](m6_scalar_sqlite_checkpoint.md), [sample aliases](m6_generated_sample_types_checkpoint.md) and [candidate scalars](m6_generated_scalar_candidates_checkpoint.md) retain actual values, narrowing and source refusals. An arbitrary `rustType` is not promised C++ support. |
| Optional/required and loaded state | Metadata, JSON, E and generated Checker checkpoints preserve Value/NULL/NotLoaded, complete-target admission, raw storage identity and canonical diagnostic identity. [Configured JSON/E delivery](m6_json_expression_consumer_checkpoint.md) carries its complete declared workflows through all current frontends. |
| Scalar bounds and SQL shape | `min`/`max` are variable getter keys in `rustHasBound`; string lengths, signed/unsigned bounds, floating underflow/overflow and exact Decimal literals have distinct source rules. SQL precision/scale and LargeText remain metadata responsibilities. [Checker/model](m6_checker_model_delivery_report.md), [scalar](m6_scalar_configuration_checkpoint.md) and [SQLite](m6_scalar_sqlite_checkpoint.md) own those contracts. |
| JSON naming and mappings | CamelCase/SnakeCase/PascalCase, inherited fields, aliases, typed arrays and strict decode authority belong to [model JSON](m6_generated_json_checkpoint.md), [configuration/batch](m6_json_configuration_batch_checkpoint.md) and [current consumers](m6_json_expression_consumer_checkpoint.md). Canonical metadata and wire names remain distinct. |
| Symbols and fixed layouts | Per-entity dictionaries exist independently of opt-in shared model symbols. Sorting the shared dictionary does not reorder execution. [Compiler/metadata](m6_compiler_metadata_checkpoint.md), [M4](m4_exit_audit.md) and both [scalar symbol modes](m6_scalar_configuration_checkpoint.md) preserve this distinction. |
| Inheritance and relation cardinality | Parent storage, shallow child hints, full identity projection, to-one/to-many descriptors and read-only runtime identity are separate responsibilities. [Views](m6_generated_views_checkpoint.md), [inherited consumers](m6_inherited_consumer_checkpoint.md), [JSON](m6_generated_json_checkpoint.md) and the pending graph disposition retain their exact boundaries. |
| Context-managed functions | `contextRoot`, create/update function names, argument-name lists and Clock/Context provenance are model data. [Generated Checker](m6_generated_checker_checkpoint.md), [configured factories/model](m6_checker_model_delivery_report.md), [outer transactions](m6_outer_transaction_checkpoint.md) and the M2 exit retain Fix eligibility and failure ordering. |
| Business-ID profiles | `profile`, prefix, split/date/reset, preserved digits, separator, namespace and policy version remain independent definition fields. [Typed values/E](m6_business_id_variants_checkpoint.md), [lookups](m6_business_id_lookups_checkpoint.md), [samples](m6_business_id_sample_checkpoint.md) and [allocation/graph](m6_generated_business_id_checkpoint.md) retain their actual coverage. See the explicit inherited compiler boundary below. |
| Candidates/constants | Candidate identity, seeded references, declaration/dependency ordering and bootstrap reconciliation remain distinct. [Required](m6_generated_candidates_checkpoint.md), [nullable](m6_generated_nullable_candidates_checkpoint.md), [topology](m6_constant_topology_checkpoint.md), [metadata](m6_constant_metadata_checkpoint.md), [identity](m6_constant_id_checkpoint.md), [governance](m6_constant_variants_governance_checkpoint.md) and [temporal](m6_constant_temporal_checkpoint.md) retain full raw observations. |
| Sample recipes and progress | Root/constant/business classification, dependency skips, seed/index recipes, wall-clock inputs, repeated calls and partial commits belong to [sample fields](m6_generated_sample_fields_checkpoint.md), [types](m6_generated_sample_types_checkpoint.md), [workflows](m6_sample_workflows_checkpoint.md), [operands](m6_sample_operands_checkpoint.md), [custom samples](m6_custom_sample_checkpoint.md) and [Info provenance](m6_sample_info_checkpoint.md). Default inherited family allocation remains D1. |
| Requests, publication and statistics | [Request state](m6_request_state_checkpoint.md), [execution](m6_request_execution_checkpoint.md), [matching](m6_matching_checkpoint.md), [rollup](m6_generated_rollup_checkpoint.md), [page convenience](m6_page_convenience_checkpoint.md), [Top-N](m6_generated_top_n_checkpoint.md) and [metadata observation](m6_query_metadata_observer_checkpoint.md) own their distinct states and execution paths. C++ `executeForPage` is a retained convenience over shared execution, not a claim that the current Rust generator emits it. |
| Audit and diagnostics | Audit masks/length, raw provider observation, projected operator evidence and source coordinates remain separate. [M5](m5_exit_audit.md), [query metadata](m6_query_metadata_observer_checkpoint.md), [Info](m6_sample_info_checkpoint.md) and [Debug](m6_debug_trace_checkpoint.md) preserve those owners and their explicit callback/value lifetimes. |
| Runtime providers and versions | SQLite SQL/transaction branches are in scope. Credentialed SQL, Linux `/proc` and concrete Meilisearch branches are excluded implementations; the generic executor, schema, dynamic-field, observation and extension protocols remain. At the locked 8.2.0 ABI, layered aggregation/joined/graph flags are true. Historical false branches and unknown future ABIs are not counted as current execution. |
| Language/workspace settings | Rust crate/workspace/web names, Cargo paths and dependency/compiler versions are language packaging settings. C++ uses its approved underscore packages, `lib/`, CMake and workspace/release selection. The model-derived database environment key still uses the actual naming helper. Rust `Arc`/boxing/cost-layout knobs do not authorize another C++ ownership domain. |

## Inherited Business-ID source boundary

The whole authentic current model fails at original compilation with sixteen
E0425 and four E0433 errors for inherited number/slot bindings. The
[lookup disposition](m6_business_id_lookups_checkpoint.md) and
[sample continuation](m6_business_id_sample_checkpoint.md) retain that complete
unchanged source refusal. Formal C++ generation publishes no SDK when this
required original compile fails. The 48 lookup and 530 extension/update/governed
inputs remain unexecuted; no historical binding repair is reused.

This is source-admission evidence, not inherited Business-ID behavioral parity.
The earlier broad “remaining Business-ID variants” label must not hide the
already executed ordinary 1,140 value/E, 480 lookup and 128 sample inputs, nor
turn this source refusal into an invented successful runtime result.

## Scope dispositions

The 18 concrete web templates are excluded by the agreed edge scope. Shared
workspace and Context responsibilities remain in scope. The seven Tool module
documents describe the separate `teaql-tool-context` 2.0.0 facade; current C++
guidance explicitly reports absent facade operations instead of translating
them into nonexistent Context APIs. Core Decimal/JSON/time/ID and injected
HTTP contracts keep their independently qualified runtime responsibilities.

The 15 inference files belong to the separate `rust-lib-inference` target.
Its generator accepts a frozen Order POC plus separate inference artifacts;
it is not a generator selected by `rust-lib-core`. No C++ inference target or
acceptance is claimed here. The retained `request/index.stg.patch` is an inert
patch artifact, not an emitted template. These dispositions do not remove a
runtime abstraction.

## Finite remaining work

| ID | Required next result | Completion evidence |
| --- | --- | --- |
| D1 | Decide the default inherited sample family-ID difference. | Accepted: explicit user choice preserves common family IDs; the default original and separately configured 132-input/206-call comparison remain retained; [current decision record](m6_sample_progress_disposition.md). The original defect is reported as [teaql-rs#348](https://github.com/teaql/teaql-rs/issues/348); the separate user decision approves this bounded exception. |
| D2 | Decide the two prepared inherited graph committed-state differences. | Accepted: explicit user choice keeps committed child intent cleared; complete original/native records remain unchanged; [graph report](m6_generated_inherited_graph_report.md). The original defect is reported as [teaql-rs#349](https://github.com/teaql/teaql-rs/issues/349). Raw 28-case and prepared 26/28 results remain distinct. |
| D3 | Qualified: complete business execution inside the generated editable workspace. | [Checkpoint](m6_domain_workspace_checkpoint.md): fresh formal console/library jobs; application-owned CMake/test integration executes all twelve complete graph observations in workspace and installed-candidate modes, preserves edits/markers and records actual runtime origins. Each mode passes exactly the smoke and domain tests. |
| D4 | Qualified review: M7 examples and historical decisions reconciled. | [Review](m7_examples_compatibility_review.md): five current native examples pass, the retained current generated application passes both tests, all five historical compatibility items have explicit current dispositions, and 31 responsibilities/16 ledger rows retain their actual component scope. Original Rust example failures remain separate. D1/D2 and final D5–D7 exits stay open. |
| D5 | Qualified: final relevant integration gates on the settled production candidate. | The complete native checkpoint passes 1,759/1,759 (1,071 current/shared and 688 historical); later test-only changes retain their separate 18/18 and 5/5 follow-ups and syntax checks. MIPS/QEMU passes the complete selected 755/755 (742 current direct, ten current host-driven and three historical MIPS units), followed by its affected 1/1 example check. The exact module selection passes 897/897 (424 current/shared and 473 historical). Installed Graph and JSON module consumers pass all twelve and 143 observations, respectively. `m7_d5_integration_exit.json` joins the actual source epochs without claiming another full native/MIPS invocation. The [execution report](m7_test_execution_plan.md) retains original failures and collection corrections. Physical router and final leak scanning remain deferred/disabled. |
| D6 | Qualified: portable evidence without changing its bytes or meaning. | Three immutable snapshots and the [catalog](evidence_catalog.json) retain all 27,489 files and 9,263,611,024 original bytes. All payloads are verified; a fresh combined restoration and every restored file match exactly. The existing raw tree is verified without overwrite. [The final receipt](evidence_finalization_receipt.json) records 9,301,131,719 disposable staging/restoration bytes reclaimed. Development preparation is documented before configuration; raw files stay local and ignored by Git. D1/D2 and D7 remain separate. |
| D7 | Complete: qualified source baseline and handoff. | [Final report](final_baseline_handoff.md) and its receipt retain the exact two status-only lock transitions, all accepted dispositions and unchanged historical references. Publication is a separate milestone. |

## Baseline handoff sequence

The [upstream tracking record](upstream_bug_tracking.md) links both published
reports and the current decision state. A fresh read-only comparison against
the successful final importing execution finds all 497 production owners,
716 protected acceptance inputs and 11,509 project inputs unchanged. The
[readiness receipt](continuation_readiness_receipt.json) also verifies the
final catalog/handoff bindings. This is source identity and report tracking,
not a new runtime test or a semantic disposition.

After D1/D2 decisions and the complete D5 results are available, finish D6
before promoting the baseline. Freeze the dated raw evidence directory, pack
its final delta, verify the complete catalog and restore its selected files
byte-for-byte. Keep catalog verification and subsequent promotion receipts
outside that raw directory so they can bind the final catalog without a
self-reference. Preserve the earlier progress file as a dated observation.

The D7 change then updates the status of both workspaces' existing
`migration_targets.lock.json` files, without changing either locked source
commit. Retain the exact before/after lock bytes because earlier execution
receipts bind the pre-promotion hashes. Keep `upstream.lock.json`, the dedicated
5.0.6 lock and their historical entry points unchanged.

Update the current README, development constraints and stage status to identify
the qualified Rust 8.2.0 / Generator 4.3.0 source baseline, the final evidence
preparation commands and the precise compatibility/source-refusal boundaries.
The C++ 0.2.0 source/package candidate remains unpublished. Current native and
module presets already select the migrated implementation; their historical
routes must remain explicit. A status-only handoff must not rewrite old
observations, relabel historical checks as current execution or imply a new
release, external integration or physical-device qualification.

New implementation work must name the missing source responsibility or a
failure in these exits. A repeated old remaining-work paragraph, missing
Cartesian product or already-qualified consumer matrix is not a new gap.
