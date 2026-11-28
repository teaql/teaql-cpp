# M1 foundation audit on the current runtime

This audit follows [the exit plan](m1_exit_plan.md) and keeps M1 in progress.
Rust is fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` and Generator at
`2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`. Earlier checkpoint descriptions
retain their original source and outcome boundaries. Their former remaining-work
paragraphs are historical observations, not the current requirement inventory.

## Requirement owners and evidence

| Requirement | Original and current owners | Evidence and current boundary |
| --- | --- | --- |
| Fallible IDs, zero rejection and exhaustion | Rust `id.rs` and `UserContext::{generate_id,next_id}`; C++ `id.hpp` and `detail/context/declarations.hpp` | Four early original component tests use a minimal error carrier. The new complete Context observer supplements them with 24 original sequences / 456 steps, actual RuntimeError text, optional absence, terminal counters, metadata replacement and fallback state. Current native admission includes concurrent terminal allocation. |
| Reserve before constructing an entity | Generator `request/index.stg::new_entity`; runtime `EntityQuery::newEntity` | The original calls `next_id(ENTITY_NAME)` before construction and uses a safe model-named failure. The current facade now does the same. Seven focused creation cases and the ordinary entity-query regression cover canonical/family identities, failed construction/allocation/ledger state, binding, intent and diagnostic lifetime. New producer emission remains M6. |
| Context-root admission | Rust `entity_save/context_roots.rs`; C++ `src/entity_save/context_roots.cpp`, `entity_save_preparation.cpp` and existing ledger vocabulary bridges | Original 16-test selection, initial SQLite no-I/O cases and current root regressions remain distinct. Later M2 recovery/admission and M4 canonical-to-native pending-owner mapping qualify work that the initial root checkpoint left open. Business ownership does not replace authorization or memory-domain identity. |
| Exact scalar and finalized payload admission | Rust Value, property metadata, Checker and final-plan validation; C++ `core.cpp`, `meta.hpp`, Checker and mutation-plan preparation | Integral/representable Decimal conversions, signed 32-bit modeled width, Boolean typing, omission/NULL distinction, final CREATE payloads and post-Fix validation retain their original selections and native regressions. M2 final-plan/Policy order and M4 finalized-consumer admission are separate later qualifications. No unchecked cast or repeated Fix substitutes for these owners. |
| Binary and model-owned JSON | Rust Binary/entity_json modules; C++ Core byte values, strict traversal, entity_json codec and SQLite binding/decoding | Original Binary/traversal selections and 18 entity_json tests remain intact. All 732 original public JSON cases can now be replayed against the current candidate without rebuilding Rust. The gate keeps exact receipt, fixture, source, corpus, comparison and output identities; native tests separately cover bounds, typed carriers, metadata, privacy and Context ownership. Generated definitions remain M6. |
| Request-owned intent and failure ordering | Rust query/request scopes, QueryRequest and runtime query preparation; C++ Core request headers, data-service envelope, SQL bindings and runtime helper preparation | Original public Core 618-case and envelope/SQL 204-case observations retain their own receipts. Later helper count/facet/relation/page, statistical governance and logging checkpoints qualify previously open consumers. Current native replay and direct cases preserve immutable invocation identity, independent child intent, explicit copies, denial and safe provenance. The approved nonfilter statistical-governance exception remains explicit. |
| Complete query diagnostics and key normalization | Rust query/request Debug and `data_service/query_keys.rs`; C++ `query_debug.cpp`, `request_debug.hpp` and `data_service/query_keys.cpp` | The separate 135-case complete Debug/key observer and lifetime/cache-consumer checks remain the source of acceptance. Scoped headers are cleared in the source domain before longer-lived retention. Native-width evidence does not establish another target width or complete historical fixture routing. |
| Navigation creation, clearing and exports | Rust public roll-up navigation functions; C++ `request.cpp` and separate `teaql_core` module exports | The sealed functional checkpoint retains 493 exact observations, SQLite denial/identity cases and ownership checks. A later unchanged-function transition exports both functions and executes the same consumer through an actual module import. Generator adapters remain M6. |

The [current Context/creation checkpoint](m1_context_id_checkpoint.md) records
the concrete caller correction and fresh combined native evidence. With that
exception, the 478 other frozen production inputs from the preceding navigation
module checkpoint remain unchanged. This does not turn their earlier sanitizer
or module executions into runs against this new source revision.

## Reconciliation with earlier records

The initial correctness document says that legacy `ID_SPACE_ENTITY_NAME` remains
active and family-root resolution is open. Later joined-inheritance work already
implemented Context metadata routing and bootstrap floors. This audit found its
remaining caller defect: the facade supplied the legacy alias, bypassing that
lookup. The new runtime correction closes that specific gap without rewriting
the early document or editing retained generated code.

The initial root and JSON documents also list recovery, finalized-plan and
vocabulary work as open. [M2](m2_exit_audit.md),
[inherited recovery admission](inherited_graph_admission_checkpoint.md),
[pending dynamic-owner mapping](pending_dynamic_checker_checkpoint.md) and
[M4](m4_exit_audit.md) separately qualify their selected runtime responsibilities.
The user-approved numeric-representation exception still runs Fix only for a
real business change; this audit introduces no new semantic exception.

The complete JSON replay consumes the original collector's retained observations.
Its receipt preserves that collector's historical hash. The subsequently hardened
collector has a different, separately qualified hash; this replay neither runs
it nor relabels the historical execution. Both versions remain identifiable.

## Remaining exit work

M1 remains open while the 88-file historical query-shape inventory is resolved
into complete observer families, original fixture closures and baseline-aware
registrations. Literal occurrences and a passing current selection cannot prove
that those historical tests still execute their original C++ 0.1.0 behavior.
Preserve original corpora and guards; qualify affected observers at their exact
historical source instead of removing new fields from current output.

The subsequent [family inventory and preflight](historical_query_inventory_checkpoint.md)
now maps all 88 files to their original consumers, preserves nine predecessor
input sequences with distinct expected results, and passes sixteen original
source-only checks before the independent old observer build. The
[current registration preparation](historical_query_routing_preparation.md)
records complete configured inventories and protects current units and outside
shared-fixture consumers. Ordinary/optimized imported controls cover both
classifications and archived evidence. Original full-family execution, module
execution, actual routing and shared-guard acceptance are still required;
preparation does not close M1.

M0 source responsibility closure, remaining M3/M5 obligations, M6 generation and
M7 complete runtime/generator handoff retain their independent exits. The new
Context observer and current native selection do not qualify a release, GPU
adapter, network implementation, another architecture or physical-router run.

The [original-location continuation](historical_query_native_location_checkpoint.md)
retains the initial native invocation and a separate successful 21-check original
guard/consumer supplement. It also identifies four implicit native profile CLI
dependencies, which require their own complete original execution. The original
module replay has started separately. Neither a supplemented historical receipt
nor an in-flight original run closes current routing or M1.
