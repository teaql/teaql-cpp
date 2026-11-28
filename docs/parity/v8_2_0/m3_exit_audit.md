# M3 runtime exit: statistics and joined inheritance

This closes the runtime requirements of M3 in the complete
[migration plan](../../migration_8_2_0_plan.md). The reference remains Rust
8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. M0, M1, M5, M6 and
M7 retain their independent requirements. Installed and generated application
delivery are M7 and M6 exits; neither is claimed here.

The audit follows every row of [m3_exit_plan.md](m3_exit_plan.md), reconciling
earlier component reports with their subsequent implementations and current
consumer executions. Earlier failures and statements of unfinished work remain
historical evidence. They have not been rewritten into successful runs.

## Complete requirement matrix

| Requirement | Locked source responsibility and C++ owner | Evidence and conclusion |
| --- | --- | --- |
| Public row evaluation | Rust `inmemory_engine.rs`; Runtime `inmemory_engine.*`, `inmemory_sum.cpp` and typed query errors | The 1,114-observation public-engine corpus and 23 original tests establish fallible numeric/group/filter/order/page behavior. The current native `inmemory_*` family passes. Floating AVG, five SUM error kinds and NULL for the source's seven unsupported statistics/bitwise operations remain distinct from provider support. The private Rust test executor is historical M0/M7 evidence. |
| Logical statistical plan | Rust `aggregation_plan.rs` and measure-expression owner; Core `aggregation_plan.*` | The complete 1,000-observation corpus and 27 original tests cover independent populations, graph/depth limits, owner grain, aliases, nested output paths, expressions and type admission. Current native and actual imported plan consumers pass. Copies name their destination; plan construction performs no I/O. |
| SQL compilation and execution | Rust `statistical.rs`, executor dispatch/decoding; SQL `statistical.cpp` and existing executor/transport owners | Retain the compiler corpus's 116 outcomes separately: 106 compiled, 98 primitive SQLite executions, eight extended compilation-only cases and ten refusals. The later 464-execution corpus adds 412 real successful executions and 52 errors across list/native stream/transaction paths. Both complete corpora pass current native replay, and imported compiler/executor consumers pass. |
| SQLite numerical kernels and modeled Decimal | Rust provider statistical/Decimal functions and schema/bindings; corresponding SQLite and SQL owners | The 199 bounded-kernel, 233 exact-Decimal callback and 584 modeled-integration observations pass current replay. Original tests remain separately recorded. Storage admission, exact comparison/SUM, finite numeric domains, precision/scale, decoder types and transactional refusal retain their own responsibilities. Dedicated earlier sanitizer/lifetime evidence remains valid at its recorded source. |
| Population governance | Rust data-service statistics and request owners; Context/data-service `statistics.hpp`, request envelopes, helpers and navigation | Current governance/membership tests, complete request-tree and request-envelope comparisons, helper integration and navigation SQLite checks preserve owning Context, intent, actual/diagnostic source, Policy/hook changes and route validation before protected SQL. The approved nonfilter membership exception remains exact. Later envelope/navigation checkpoints supersede early descriptions of missing governance. |
| Joined metadata, schema, identity and reads | Rust Core metadata, SQL inheritance and SQLite inheritance; corresponding Core/SQL/provider plus Context ID owners | All 349 joined observations pass current native and imported replay. Leaf-only schema, ancestor ownership, canonical family IDs, inherited privacy, legacy storage refusal and real joined rows/streams are covered. The later Context-ID checkpoint also corrects `newEntity` to pass `ENTITY_NAME` for Context-owned family resolution. |
| Atomic inherited writes and cleanup | Rust inherited mutation execution/provider transaction owners; SQL inherited mutation plus existing executor/provider/graph owners | All 306 original write observations pass current native and imported replay. The 371-scenario pending/cancellation integration retains explicit transaction, rollback/retry, native lease waiting and Context deletion tests. All nine async import contracts pass. The early temporary write refusal is superseded, not accepted as parity. |
| Typed views and governed graph Save | Rust runtime-subtype, graph/ledger, Checker/Fix, Policy and audit owners; corresponding existing Core/Runtime owners | The 53-observation subtype corpus and 108 Save observations over 24 real SQLite workflows pass current native and imported comparisons. Ninety-three Save observations remain exact. Fifteen use the approved business-change Fix exception, six also the stricter pre-Policy recovery exception. Typed presentation/hints do not authorize persistence. The earlier ID-only update decision remains separately documented. |
| Ownership, diagnostics and actual imports | The owners above, shared descriptors/indexed/finalized values qualified by M4 | Current runtime-state comparison retains all 2,208 observations. Native regressions exercise explicit destination copies and Context/resource closure. Actual import consumers execute the unchanged canonical fixture bodies. Five existing declarations are added to their correct facades; all production function bodies and header declarations remain unchanged by that delivery correction. |

The individual corpora have different input/output projections. Their counts
are not added into a feature percentage. The exact component receipts, current
executions, hashes and source boundary are indexed by
`measurements/migration/2026_11_23_rust_8_2_0/m3_exit_audit.json`.

## Current executions and corrections

- Current native M3 selection: **152/152**, twenty-six binaries, complete
  selected CTest fixture closure. Both Python modes execute the complete shared
  comparisons and their controls.
- Current helper selection: **15/15**, two binaries. Its current-only DDL uses
  `DECIMAL_TEXT` for the two modeled Decimal columns. Historical SQL, dataset
  and generated library remain unchanged.
- Current actual module selection: **35/35**, fourteen binaries. Six canonical
  inheritance/Decimal/graph fixtures execute through imports, with the existing
  request/statistical/helper/navigation consumers.

Three observer sites now pass their explicit readonly metadata views across
generic encoding boundaries. This corrects fixture overload selection without
changing metadata semantics. The current helper's Decimal expectation follows
the already-qualified exact Decimal runtime contract. Five additive facade
using-declarations expose the existing subtype, inheritance SQL and internal
Checker bridge protocols. The final export transition verifies all 479
production inputs: 476 unchanged, three interfaces with only those additions.
No generated fixture or production function body was rewritten for these runs.

The earlier native and helper receipts precede the additive exports and retain
their original source maps. The final import receipt binds the exact corrected
interfaces. Earlier memory-safety qualifications remain separate; this pure
delivery/fixture correction did not require another full sanitizer or MIPS run.

## Explicit delivery boundaries

The current import execution uses serial compiler scheduling. Three parallel
provider-BMI builds failed inside pinned Clang 23.1.3; the cause remains
unproven. Serial compilation and actual consumer execution pass. M7 must retain
an honest supported build recipe and resolve or document the parallel-build
limitation before release. This audit makes no parallel-build reliability claim.

Historical query replay now has separately admitted native 384-check/245-target
and module 296-check/203-target evidence at C++ 0.1.0 / Rust 5.0.6. Installing
their active baseline-aware CMake routing and shared-guard disposition is still
M0/M1/M7 work. Those observations do not qualify current behavior.

The source-inventory-wide reconciliation, M5 shared operation observation,
Generator 4.3.0 adapters/Assist/workspace packaging, installed consumers and full
release qualification remain open under their declared stages. SQLite is the
only database backend. GBK execution remains explicitly unsupported. No GPU,
external integration, physical router or publication acceptance is claimed.

The subsequent [M5 exit](m5_exit_audit.md) also compiles the integrated import/ABI
lookup. It removes three higher-layer aliases accidentally placed in the
Core-only lookup, retaining their owning SQL/Runtime isolated checks. The
previous catalog audit was structural; the new integrated execution and
stronger lower-layer checker are separately recorded. Production exports and
functions remain unchanged.
