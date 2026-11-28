# Remaining M3 work after the public row-engine checkpoint

The complete migration remains the M0-M7 plan in
[`../../migration_8_2_0_plan.md`](../../migration_8_2_0_plan.md). This breakdown
orders remaining responsibilities; it does not remove requirements or close M3.
Rust remains fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.

The later [M3 exit audit plan](m3_exit_plan.md) reconciles this chronological
record with subsequent runtime, inherited graph, diagnostic and M4 evidence.
It identifies current owners and required consumer qualification without
relabeling the earlier receipts or closing M3 from its completed components.

Selected historical public-engine routing is qualified separately in
[historical_inmemory_replay.md](historical_inmemory_replay.md). Its older source
contracts and results remain unchanged. Wider M0/M7 domains remain open.

The selected [Core plan checkpoint](statistical_plan.md) now implements the
logical types, query entry owners, graph traversal, dimensions and measure
binding. It passes 33 native, 17 sanitizer and two module checks, plus 27 original
Core tests and 1,000 shared observations. The table retains the complete
obligations; actual provider/runtime execution remains open.

The [shared SQL compiler and decoder checkpoint](statistical_sql.md) now passes
51 native, 18 sanitizer and three module checks, with 116/116 exact-source
observations (106 successful compilations, 98 actual primitive SQLite executions,
eight extended compilation-only cases and ten rejections). Its SQL executor
dispatch, complete statement metadata and stream decoding were open at that
checkpoint. The subsequent [executor checkpoint](statistical_execution.md)
implements those owners and matches 464 exact-source public-executor
observations, including 412 successful real SQLite executions and 52 errors.
Context population governance and provider kernels remain implementation work.
Neither checkpoint closes the full SQL/runtime or M3 acceptance rows below.

The subsequent [request-tree and scoped-governance checkpoint](request_tree_and_statistical_governance.md)
qualifies immutable Core request headers and selected runtime preparation of
statistical populations/filter memberships. It passes 66 native, 58 sanitizer
and four import checks, with 618 matching Core observations. Request-envelope
replacement ownership, actual execution versus diagnostic-source ancestry,
non-filter membership locations and SQL/log/telemetry propagation remain open.
Provider kernels, inheritance and the complete acceptance rows below remain on
the plan.

The [bounded SQLite kernel checkpoint](sqlite_statistical_kernels_checkpoint.md)
now qualifies connection-local moments/bitwise callbacks and lazy, retryable
provider installation. It matches 199 exact-source observations and seven
unchanged original tests; native passes 26 selected checks and selected
ASan/UBSan passes ten. Follow the [numerical implementation order](sqlite_numeric_kernels_plan.md)
for exact Decimal callbacks and modeled SQL/schema integration next. Neither
this checkpoint nor earlier primitive execution closes the full provider row.

The subsequent [exact Decimal callback checkpoint](sqlite_decimal_kernels_checkpoint.md)
qualifies native comparison/validation/SUM and growing coefficient cleanup, with
233 exact observations and four original tests. Native passes 37 selected checks
and selected ASan/UBSan eighteen, retaining both earlier observation corpora.
Step 3 still requires modeled SQLite SQL/schema admission, existing-column
validation and exact binding/decoding/runtime execution. Inheritance and all
remaining M3/M0-M7 responsibilities retain their full scope.

The [SQLite Decimal integration checkpoint](sqlite_decimal_integration_checkpoint.md)
adds exact comparison and aggregate lowering, DECIMAL_TEXT schema validation,
typed binding/decoding and ordinary executor hydration. It matches 584 original
observations and seven original tests. Native passes 66/67 selected entries;
one unchanged historical executor fixture remains an unmigrated gate. Selected
ASan/UBSan passes 36/36. The earlier 199/233 kernel and 464 executor corpora
remain exact. Inheritance, wider governance, historical routing and every other
M3/M0-M7 exit remain required.

The [joined inheritance checkpoint](joined_inheritance_checkpoint.md) now covers
logical/physical metadata, canonical family IDs, inherited privacy, schema and
joined reads: 349 shared observations, twelve new checks and selected 57/57
ASan/UBSan. The expanded native run passes 98/102 with four unmigrated historical
gate failures. The [inheritance plan](joined_inheritance_plan.md) keeps atomic
mutations, typed views, graph Save and M4/M6 delivery required; the temporary
joined-write rejection is not completed mutation parity.

The subsequent [atomic-write checkpoint](joined_mutation_checkpoint.md) matches
306 shared original observations for SQL mutations, physical rows, authoritative
snapshots, public errors and ordered diagnostic provenance. Native and selected
ASan/UBSan each pass 19 checks, retaining 349 metadata/read observations; five
additional rebuilt native regressions pass. Dedicated pending cancellation and
cleanup, typed subtype views and governed inherited graph Save remain open.
M4/M6 delivery and the complete acceptance rows below retain their scope.

The [joined-write lifecycle checkpoint](joined_mutation_async_checkpoint.md)
adds 371 C++ scenarios for suspension, failure, cancellation, native cursor lease
waiting and Context reclamation. Selected native and ASan/UBSan each pass 28/28,
retaining 306 shared writes and 349 metadata/read observations. The corrected
fixture and deliberately broken rollback control have separate source/evidence.
Continue with typed readonly subtype identities and governed inherited graph
Save. The wider M0/M7, M4/M6 and complete acceptance rows retain their scope.

| Work | Required responsibilities and owners | Exit evidence |
| --- | --- | --- |
| Historical observer routing (M0/M7) | Keep the 5.0.6 observer sources, corpora and hash-bound gates unchanged. Route their infallible public-engine expectations to C++ 0.1.0 at `77652acb641c07a42546b4d90240b38bafd92e61`. Keep independently versioned 8.2.0 probes on the active runtime. | A baseline-aware build/test manifest, actual checkpoint replay, active fallible consumers and explicit historical labels. Never change old numeric expectations to manufacture new acceptance. |
| Core statistical planning | Preserve `StatisticalPlan`, `StatisticalLayer`, `RollupEdge`, `DimensionBinding`, `MeasureBinding` and `StatisticalPlanError`. Retain each population request, logical keys, owner identity grain, output paths, expression operands and result types. Keep query-graph and depth limits, grouping-transform validation and alias checks. | Exact-source Core observations, malformed plans, independent populations, model/column distinctions and explicit Context allocation/copy/expiry checks. No database access is needed to construct a plan. |
| SQL lowering and typed decoding | Lower the Core plan through the SQL layer. Deduplicate each measure at its owner identity and final dimensions. Preserve source observations for AVG, stable internal result labels, parameter numbering, binding privacy, final HAVING/order/page membership and nested output paths. Reject unsupported shapes explicitly. | Original SQL/results and actual SQLite execution over child fan-out, missing/orphan populations, empty groups, scalar parameters, ambiguous/unselected ordering and nested membership. |
| SQLite numeric/statistical kernels | Add connection-local exact Decimal comparisons/collation and aggregation, bounded moments and bitwise aggregates. Preserve finite-domain and modeled-type rejection, empty/single-value behavior, scale and overflow rules. Retain separate provider/executor responsibilities and actual resource cleanup. | Direct SQLite kernel cases and runtime integration, adjacent 64-bit/exact values, cancellation, invalid storage values, privacy canaries and applicable lifetime checks. The public row engine's unsupported statistics remain a separate source boundary. |
| Runtime governance of populations | Prepare, scope and authorize every statistical population and membership through its owning Context/data service before SQL. Preserve each request's intent and observation path. Validate target/route identity after Policy and reject incompatible routes before protected I/O. | Policy and SQL observation order, denials without SQL, nested membership, independent request branches, cancellation and cleanup. A correct aggregate value alone does not prove governance. |
| Joined inheritance | Preserve metadata identity across parent/child storage, canonical root ID space, schema/read/write mapping and root optimistic-version guards. Execute inherited mutations atomically through the existing graph, SQL and provider layers. Read-only subtype hints do not become authority. | Actual joined SQLite schema and rows, parent/child loading, generated-value distinctions, stale root/child rejection, rollback/retry, audit/Policy order and the later M6 generated acceptance. |

The locked source owners are:

- `teaql-core/src/aggregation_plan.rs` and
  `teaql-core/src/aggregation_plan/measure_expression.rs`;
- `teaql-sql/src/statistical.rs`, the relevant dialect/binding sections and
  `teaql-sql/src/inheritance.rs`;
- `teaql-provider-sqlite/src/statistical_functions.rs`, `decimal_functions.rs`,
  `statistical_tests.rs` and `inheritance_tests.rs`;
- `teaql-runtime/src/data_service/statistics.rs` and its request/execution entry
  points, plus the applicable metadata and inheritance owners from the source
  inventory.

GBK implementation stays deferred under the agreed compatibility boundary.
Retain expression/dialect responsibilities and explicitly reject unsupported
execution. No encoder, database driver, cloud SDK or other runtime dependency
is authorized by this breakdown. Runtime mechanics qualify before the generator
emits thin adapters; M4 shared/indexed metadata and M5 diagnostics retain their
independent stage obligations.

The [readonly subtype foundation](runtime_subtype_checkpoint.md) now qualifies
strict hint admission, shared static tags, explicit destination copies,
view-aware graph composition, no-op Save decoding and presentation. Native and
ASan/UBSan selections each pass 21/21, with six original tests and 53 exact shared
observations. The remaining inheritance exit still requires real SQLite
governed graph Save, Checker/Fix and Policy selection, committed audit,
rollback/retry and generated delivery. Runtime-state subtype Debug and historical
observer routing remain explicit M0/M7 work.


The [governed inherited graph Save checkpoint](inherited_graph_save_checkpoint.md)
now exercises static views through real SQLite queries and audited Save,
Checker/Fix, whole-plan Policy, committed audit, partial/stale rejection,
recovery and late-failure rollback/retry. Its selected native integration passes
38/38; final sanitizer/source qualification is retained by the checkpoint.
The unchanged original lifecycle and recovery-list tests pass 2/2. Keep the
separate original deep own-field failure and the documented C++ correctness
exception. Selected ASan/UBSan also passes 38/38. This does not qualify M6 generated delivery or a shared graph-Save
differential; runtime-state Debug, imports/installed consumers, wider governance
and the complete M3/M0-M7 exits remain open.

The [shared governed graph differential](inherited_graph_differential_checkpoint.md)
now qualifies 24 workflows and 108 Save observations against the unchanged locked
source: 93 exact observations and fifteen explicitly approved recovery Fix
exceptions. Physical state, Policy plans, rejection boundaries and safe audits
match under the stated model projection. Audit field mapping and recovery Policy
order have focused regressions. This selected corpus retains the wider I3/M3 exits.

The [current admission continuation](inherited_graph_admission_checkpoint.md) restores the previously
documented stricter M2 pre-Policy recovery guard. The earlier removal was an
implementation mistake, retained as intermediate evidence. The shared corpus
checks six exact admission-order exceptions within the fifteen Fix-affected
observations; 93 observations remain exact. Complete I3/M3 and M0–M7 stay open.

The [runtime diagnostic and snapshot foundation](runtime_state_debug_checkpoint.md) now matches 2,208
complete named-key runtime-state observations, without normalization. It adds
Context-owned shared original rows and real lazy materialization, with explicit
destination copies and four allocation/lifetime contracts. Full indexed metadata,
historical observer routing, module/installed consumers and every unfinished
M0–M7 exit remain required. The existing recovery exceptions remain in force.

The [historical entity-runtime routing checkpoint](historical_entity_runtime_checkpoint.md) now executes the
complete unchanged C++ 0.1.0 / Rust 5.0.6 closures, 10/10 per frontend, retaining
4,226 observations per frontend. Current routing passes 41/41 selected native
and 24/24 selected modules_native checks, with both shared Context unit binaries
remaining current. It preserves all unrelated available registration commands
and every preceding property/name; unbuilt unrelated module-profile header rows
remain explicitly without command/execution evidence. No production function or
historical expected output changes. Shared-guard migration, other historical
families, complete current module/installed delivery, M4 indexed metadata, M6
and all unfinished M0–M7 exits remain open.
