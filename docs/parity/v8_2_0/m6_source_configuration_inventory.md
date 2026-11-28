# M6 generator source and configuration reconciliation

This is the source-entry-point review under the active
[M6 delivery plan](m6_generator_delivery_plan.md), not a new migration scope.
The reproducible [source index](generator_source_inventory.json) is bound to
Generator 4.3.0 commit `2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`
and Rust 8.2.0 commit `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
The [capability ledger](generator_capability_ledger.json) retains semantic
acceptance and remaining integration obligations. No stage is closed here.

The [M6 exit reconciliation](m6_exit_reconciliation.md) now routes all 121
indexed files and all 233 indexed condition locations to 31 named
responsibilities and their actual component evidence. Its machine-readable
review preserves the 66 literal attribute reads and explicitly reviews
variable/fallback keys. This is source routing, not executed branch coverage.
The original M6 slices and remaining work are now listed as D1–D7, including
the two pending inherited decisions and the final application-workspace gate.

## Indexed boundary

The index contains 121 source files, 591,900 source bytes, 233 lexical ST
condition occurrences, 66 literal attribute-getter occurrences and the 18
builtin scalar mappings declared by `RustTypeNaming`. File hashes and line
locations are recorded individually. Discovery uses the locked Git tree and
requires clean references at both exact commits.

| Source family | Files | Disposition |
| --- | ---: | --- |
| Core templates | 10 | Review each responsibility against its capability owner below. |
| Rust generator and naming entry points | 23 | Retain compilation, naming, metadata and generation responsibilities. |
| Named shared model helpers | 14 | Review shared field/domain/type/provider interpretation by section. |
| Console templates and shared workspace generators | 20 | Retain editable console delivery and shared initialization/guidance; web branches of shared generators remain separate. |
| Assist templates and the Rust telemetry guide | 20 | Reconcile the actual C++ API and retained SPIs; do not translate unavailable external facade calls. |
| Web implementation templates | 18 | Concrete Axum/Topcoat implementations are outside the agreed edge scope. This does not exclude shared Context, telemetry, policy or cleanup contracts. |
| Retained request patch | 1 | `request/index.stg.patch` is a patch artifact, not an active `.stg` template. Preserve its identity without treating it as generated API evidence. |
| Separate inference target | 15 | `RustLibInferenceGenerator.getScopes()` selects `rust-lib-inference`, independently of `rust-lib-core`. Keep its constrained POC and preview sources visible for the final scope audit; do not silently merge them into the runtime migration or claim their acceptance. |

This is a complete discovery result for the explicitly stated entry-point
boundary. It is not the transitive closure of every shared Java helper, a
Java/ST parser, a complete configuration schema or executed branch coverage.
Variable attribute keys, varargs fallback keys and inherited properties need
source review beyond the literal-getter list. For example, `min`/`max` go
through `rustHasBound(field, key)` and runtime/crate names use fallback helpers.
A zero-condition template can still define substantial API behavior. File
presence and hashes never establish semantic parity.

## Core responsibility routing

| Template | Conditions | Existing evidence and remaining review |
| --- | ---: | --- |
| `behavior/index.stg` | 0 | Checker/Behavior SPI and governed Save checkpoints; preserve delegation and generated model coverage. |
| `cargo/Cargo.toml.stg` | 4 | Compiler binding and library/console delivery. SQLite is selected; other providers/search dependencies do not enter the kernel. Verify exact installed candidate selection at final delivery. |
| `checker/index.stg` | 20 | [Generated Checker foundation](m6_generated_checker_checkpoint.md), [model delivery](m6_checker_model_delivery_report.md), configured factories and inherited Checkers. Bounds are implemented and exercised; final model integration and pending state decisions remain separate. |
| `entity/struct.rs.stg` | 37 | Shared metadata/symbols, reserved creation, typed views, model JSON and joined persistence. Reconcile readonly/static identities, root/child descriptors, managed fields and omitted/NULL state. |
| `expression/index.stg` | 0 | Generated E diagnostics, candidates and [current progressive Assist](m6_progressive_assist_checkpoint.md). Reconcile configured aliases/candidates and final consumers; E must not load SQL implicitly. |
| `lib/index.stg` | 3 | Library packaging and both model-symbol modes. Preserve the opt-in shared dictionary separately from per-entity symbols. |
| `request/index.stg` | 29 | Matching, request state/execution, statistics, page convenience, live rollup and generated Top-N. Reconcile remaining field/configuration and publication/provenance variations; avoid repeating already qualified pagination matrices. |
| `request/rollup-support.stg` | 8 | Qualified rollup publication and live resolution. Evaluate version gates against the locked ABI; do not silently treat older/unknown versions as 8.2.0. |
| `runtime/index.stg` | 51 | Runtime assembly, configured Checker presentation, Business IDs and trusted query-metadata observation. Separate SQLite branches, core extension contracts and excluded implementations. Complete runtime-customization guidance and final consumers. |
| `sample_data/index.stg` | 15 | Constants, candidates, identities, topology, temporal/operand/custom samples and source-aware Info. Preserve observed original failures and pending inherited default/state decisions rather than claiming successful bootstrap. |

The 167 core condition occurrences are source locations, not 167 test cases.
Evidence must cover the behavior governed by each branch, including failure
ordering and lifecycle responsibility. Source-dead version or excluded-provider
branches need an explicit disposition rather than fabricated runtime cases.
Do not build an unbounded Cartesian product of unrelated options.

The locked `RustObjectDescriptorNaming.rustHasInteger32` helper means that an
entity has an ordinary modeled Integer field; it does not select an `i32`
Rust carrier. `RustTypeNaming` still maps builtin `integer` to `i64`. The
entity template uses this flag to require the `PropertyDescriptor::int32`
business-width capability at compile time. The builtin scalar/metadata and
integer-range qualifications own this responsibility. Treating this helper
name as an uncovered custom `i32` configuration would invent another branch.

## Declared scalar mappings

| Model spelling | Locked Rust carrier | Reconciliation owner |
| --- | --- | --- |
| `id` | `u64` | Reserved creation, modeled Business IDs, typed identity and JSON. |
| `version` | `i64` | Mutation snapshots, optimistic concurrency and JSON. |
| `integer`, `long` | `i64` | Integer business-range validation remains distinct from the carrier; numeric Checker, scalar/sample and JSON fixtures. |
| `float`, `double` | `f32`, `f64` | Narrowing, finite/exact representation, bound literals, JSON and SQLite. |
| `number` | `rust_decimal::Decimal` | Exact values, configured bounds, JSON and SQL/statistical kernels. |
| `bool` | `bool` | Typed values, predicates and sample operand/source refusals. |
| `string`, `text`, `password`, `uniStr` | `String` | Unicode scalar lengths, aliases, sensitive diagnostics, candidates/samples and JSON. Preserve distinctions between field kinds. |
| `jsonMe` | `serde_json::Value` | Model JSON and sample/operand fixtures; retain exact source failures and approved compatibility decisions. |
| `date` | `chrono::NaiveDate` | Temporal/sample/candidate/JSON fixtures and recorded decode errors. |
| `time` | `String` | Preserve its actual source carrier and validation; do not infer a chrono time type. |
| `dateTime`, `createTime`, `updateTime` | `teaql_core::time::Timestamp` | Business clock/Context Fix, temporal samples, JSON and managed fields. |

Object references are a separate `ObjectType` branch. Optionality wraps the
selected carrier, and `rustType` is a configured override; neither is an extra
builtin scalar. Use qualified alias/configuration fixtures and original compiler
refusals rather than inventing support for arbitrary Rust types. Core Binary
has its own runtime qualification; it is not an additional builtin in this map.

The [builtin scalar continuation](m6_scalar_configuration_checkpoint.md) now
executes the previously undeclared Text/Password/unique-string branches. Both
symbol modes, complete metadata, JSON/projection helpers and generated
E/finalized bounds have current consumer evidence. The custom non-ID unsigned
override retains its actual original compiler refusal. This closes that
explicit builtin execution gap. The
[SQLite continuation](m6_scalar_sqlite_checkpoint.md) now qualifies individual
fields and source-admitted filters in all four current consumers, retaining
actual source conversion failures and correcting current Text/password pattern
availability and guidance. Remaining source/configuration and action Assist
reconciliation remain separate obligations.

## Next implementation and exit checks

The action-source review identified two concrete adapter/guidance gaps, now
qualified by the continuations below. Continue requirement reconciliation
against the retained source inventory after these bounded corrections:

- Locked create/update/delete Assist documents explicit pending-ledger
  composition, child-local reasons and recovery. The
  [recovery/action continuation](m6_recovery_action_checkpoint.md) now closes
  the missing generated marker, typed/value recovery protocols and complete
  action examples. One actual workflow compiles all 45 emitted blocks and
  executes ordinary/joined recovery, ordered refusals and explicit child
  persistence across all four current consumers. Existing M2/M3 semantics
  remain the runtime owners; all 497 production owners are unchanged.
- Locked debug Assist retains both the business `trace_chain` and physical
  `trace_path` in `SafeSqlEvidence`. The
  [Debug trace continuation](m6_debug_trace_checkpoint.md) now closes the two
  missing fields and allocator-aware copies. Complete runtime blocks execute
  across all four current consumers and selected sanitizers, including actual
  source destruction and explicit destination retention. The diagnosed test
  snapshot-lifetime error and exact correction are retained. Runtime/library
  implementations and historical Debug bytes remain unchanged.

1. The [runtime-customization Assist continuation](m6_runtime_custom_assist_checkpoint.md)
   is qualified for its declared ordinary/inherited examples. It preserves the
   complete generated Checker registry, documents trusted executor metadata
   observation and compiles the complete emitted blocks; ordinary delegation
   and focused ownership execution pass. Do not repeat that completed component
   as an outstanding task. Broader configuration/action and final consumer
   obligations remain under the following items.
2. Resolve remaining source/configuration responsibilities against existing
   sealed model/compiler/runtime evidence. Add a focused fixture only when a
   source branch or failure boundary lacks coverage. Retain explicit unsupported
   provider/version/configuration outcomes and the separate default-inheritance
   and committed-state compatibility decisions.
3. Run formal generation and the complete domain workflow through the editable
   console, native imports and an isolated installed candidate. Finish M7
   source/exception/example reconciliation, historical comparison routing,
   portable evidence and baseline handoff. Public deployment, a new release
   and physical-router execution are separate milestones.

Reproduce the structural index and ordinary/optimized CLI/imported controls:

```bash
source scripts/toolchains/activate.sh
python3 scripts/generator_source_inventory_8_2_0.py --check
python3 tests/migration_8_2_0/generator_source_inventory_controls.py
```

Controls reject altered source identity, missing/duplicate rows, changed
condition locations, promoted acceptance flags, scalar omissions and invalid
JSON value types. Generation refuses to overwrite an existing inventory. A
revised inventory needs a separate destination and source review.
