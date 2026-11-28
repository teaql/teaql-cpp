# Remaining current generated-runtime adapters

The compiler/metadata and delivery checkpoints are foundations. They do not
close M6b. This continuation keeps runtime mechanics separate from thin
generator adapters and extends the already qualified M1–M5 owners explicitly.
All references below are the exact 4.3.0/8.2.0 sources, not active branches.

## Source deltas to reconcile

The locked request template adds `having`, `add_aggregate`, selected-result
ordering (including GBK variants), `matching_ids_of`, distinct relation counts
and relation ordering. It removes the Rust `execute_for_page` entry in favor
of ordinary list execution. Existing method bodies also change, including
layered aggregation, inheritance matching, paging and live roll-up publication.
A method-name difference is an inventory aid, not semantic acceptance.

The expression template adds `try_eval` and location-aware natural-language
failure reporting. Runtime emission adds model-bound JSON metadata/naming and
query-metadata observation. The entity template adopts joined descriptors,
shared fixed-field tables, dictionaries and indexed changes; the current
metadata checkpoint qualifies those emitted identities for two models only.

## Implementation sequence

1. **Ordinary query facade.** Add missing public runtime methods before emitting
   calls: HAVING accumulation, complete aggregate inputs, selected-result
   ordering, matching IDs and distinct relation counts. Delegate validation and
   SQL planning to existing Core/request/runtime owners. Keep model, query,
   storage and result-alias identities distinct. Expose deferred GBK capability
   explicitly according to the M0 disposition; do not add a collation dependency
   or silently substitute another ordering.
   A one-call adapter may use the existing trusted `mutate_selection` hook when
   the delegated Core mechanic already has runtime qualification. The
   [statistical query adapter checkpoint](m6_query_adapter_checkpoint.md)
   qualifies that bounded path; complete request options and live publication
   remain separate requirements. The [matching checkpoint](m6_matching_checkpoint.md)
   qualifies runtime-first leaf criteria, ID membership and typed family adapters.
   Complete current options and named-module delivery remain separate.
2. **List paging and statistical execution.** Match `page_offset`, ordinary
   list/count behavior, selected statistical-cell ordering and source capability
   refusals. Preserve the established C++ `executeForPage` facade as a documented
   C++ convenience when needed; it must share the qualified execution mechanism.
   Its continued presence is not a claim that Generator 4.3.0 still emits that
   Rust entry. Observe complete Core, QueryOptions and QuerySelection state,
   including current `into_query` conversion, before carrying forward historical
   C++ facade assumptions. Preserve prior evidence and qualify an explicit source
   transition for any changed runtime function. The
   [request state checkpoint](m6_request_state_checkpoint.md) qualifies twenty
   complete state cases, fixes consuming conversion and child-filter capture,
   and executes ordinary SQLite paging and converted options. Complete
   configuration and count/hint/top-N execution still require their own evidence.
3. **Live roll-up requests.** Put shared publication/link state in checked
   Context-owned runtime objects. Implement source resolution, repeated-target
   freezing, ownership-based navigation clearing and cycle errors through the
   Core/request helpers. Ordinary Q wrappers remain values and do not extend
   Context lifetime. Preserve source clone/publication semantics and explicit
   destination copies. Before attaching publication state, qualify allocation
   domains through ordinary copies, return-marker adaptation and typed family
   wrappers, including Global-source requests. Check User/Global composition
   refusals, explicit destination copies/rebinding and actual Context deletion;
   ordinary value construction must not erase the selected domain. The
   [allocation-domain checkpoint](m6_query_domains_checkpoint.md) qualifies those
   copy paths. The [publication owner checkpoint](m6_publication_owner_checkpoint.md)
   qualifies Context-owned state, links, target freezing and resolution before
   facade integration. The [runtime facade checkpoint](m6_publication_facade_checkpoint.md)
   qualifies successful modifier commits, raw/resolved getters, copy freezing,
   move transfer and execution-local snapshots for its bounded original corpus.
   Failed modification/binding retains the last published state. Before closing
   the execution contract, follow the separate
   [parent execution checkpoint](m6_parent_execution_publication_checkpoint.md):
   comment validation, purpose lineage and parent publication precede roll-up
   resolution at first poll. Its actual SQLite comparison also qualifies live
   target reads, rich compact-row dispatch and framework population limits.
   The [generated roll-up checkpoint](m6_generated_rollup_checkpoint.md) now
   qualifies typed parent returns, generated multi-step publication scopes,
   native provenance, actual generated SQLite and relevant lifetime checks.
   Relation methods supply field/type/provenance metadata to the existing
   resolver. Current module/installed delivery and complete M6/M7 acceptance
   remain separate requirements.
4. **Inherited typed views and matching.** Connect generated readonly runtime
   identities, complete child-family metadata, typed matching alternatives and
   type grouping to the qualified inheritance planner/view owner. Exercise
   inherited required/optional fields, joined writes and real graph changes.
   The [generated view checkpoint](m6_generated_views_checkpoint.md) qualifies
   readonly identity, complete inherited identity projections, outer-only Core
   list bounds and the exact successful/refused SQLite cases. It preserves
   parent-owned field writes and explicit retention; complete inherited graph
   and installed/module acceptance remain open.
5. **Model JSON and expression diagnostics.** Emit the complete model-bound
   codec/naming hooks and query metadata observer; delegate parsing and authority
   checks to Context. Add runtime `tryEval` and structured NotLoaded diagnostics
   before exposing generated E adapters. Qualify actual NULL versus NotLoaded,
   naming profiles, location paths and natural messages, including relation/list
   expressions and expired borrows. Preserve previously approved C++ correctness
   decisions and record their exact new-reference evidence.
6. **Checker and mutation integration.** Audit generated Fix, field identities,
   pending values and borrowed state against current indexed/named mechanics.
   Reuse runtime Checker/Fix/Policy and transaction abstractions. A no-op Save is
   not evidence for mixed graph additions, modifications and removals.
7. **Progressive guidance and full generated acceptance.** Update current Assist
   to the actual emitted API and error behavior. Remove current-only stale claims
   about failed ID reservation or unsupported kernels while retaining historical
   guidance for its own version. Regenerate through the producer; do not edit
   generated artifacts. Maintain the source/capability ledger and execute actual
   current models, failure cases, modules/installed consumers and relevant
   lifetime checks before M6 exit.

## Transition discipline

The preceding component receipts bind 479 runtime production inputs. Matching
adds two separately sealed owner headers. The request-state successor scans all
481 C++ production inputs and admits exactly two reviewed replacements in the
runtime query header, retaining the other 480 inputs. It also reconciles the
already-qualified root CMake package declarations against their old hash. The
old fixed inventory remains historical; it does not qualify changed functions.
Any new runtime facade or ownership work needs a bounded source transition and
new focused evidence; it must not relabel the preceding receipts as if they
executed changed functions. Existing M0–M5 exits remain historical qualified
owners, with the new M6 integration obligations recorded separately.
The publication owner adds two runtime files, bringing the inventory to 483.
The facade successor preserves that predecessor and admits four exact existing
owner replacements; its semantic evidence remains the bounded cases recorded
in its own checkpoint.
The parent-execution successor adds one internal owner and qualifies two existing
header replacements against 484 inputs, retaining the intermediate failed timing
and physical-statement observations rather than normalizing their differences.

Use lowerCamelCase for public Q/E/model facades and snake_case for their
underlying infrastructure. Generated code only adapts model-specific metadata.
Native is the routine profile; use selected sanitizers for changed ownership
and actual importing consumers for changed module exposure. No physical router
run, new external integration or publication is implied by this work.
