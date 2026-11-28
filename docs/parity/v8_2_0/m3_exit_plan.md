# M3 statistics and inheritance exit audit

This prepares the complete M3 audit while the independently owned historical
query build continues. It does not replace M1 routing work, narrow M3 to its
completed components or mark any unfinished stage complete. The controlling
scope remains the full [M0–M7 plan](../../migration_8_2_0_plan.md), locked to
Rust `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` and Generator
`2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`.

## Requirements and actual owners

| Requirement | Current production owners | Audit and required evidence |
| --- | --- | --- |
| Public row evaluation and typed failures | Runtime `inmemory_engine.hpp`, `inmemory_engine.cpp`, `inmemory_sum.cpp`, `inmemory_query_error.*` | Reconcile the public-engine checkpoint with current exact numeric, grouping, HAVING, ordering, pagination and error behavior. Keep AVG's floating behavior and the source-defined NULL results for unsupported variance/stddev/bitwise aggregates distinct from SQLite support. The private Rust test executor remains M0/M7 evidence, not an extra production backend. |
| Complete logical statistical planning | Core `aggregation_plan.hpp` and `aggregation_plan.cpp` | Audit population ownership, `StatisticalPlan`/layer/edge/dimension/measure/error responsibilities, identity grain, expression operands, result types, aliases, transforms and graph/depth limits. Compare complete original observations and preserve explicit destination ownership. |
| SQL lowering and typed execution | SQL `statistical.cpp`, its compiler/decoder interfaces and executor dispatch | Retain independent populations and owner-grain deduplication, parameter numbering/privacy, nested output paths, HAVING/order/page membership, empty/orphan/fan-out rows and explicit shape errors. Reconcile compiler-only extended cases with real executor/SQLite cases instead of combining their claims. |
| SQLite moments, bitwise and exact Decimal | Provider `statistical_functions.cpp`, `decimal_functions.cpp`, dialect/schema/binding/decoding owners | Verify bounded aggregate state, adjacent/full-width integers, finite/storage-type admission, Decimal scale/precision and exact comparisons/SUM, schema token validation and transactional rejection. Retain actual callback/statement/connection cleanup and the distinct provider/executor responsibilities. |
| Runtime population governance | Existing Context/data-service statistical preparation and request/helper owners | Account for root/child/membership intent, actual versus diagnostic source, trusted target/route metadata, hook/Policy changes, denial before protected SQL and cancellation. Include the later request-envelope/helper/navigation evidence and the approved nonfilter membership boundary. |
| Joined metadata, schema and read identity | Core metadata, SQL `inheritance.cpp`, SQLite schema/read and Context ID owners | Audit logical versus declaring-table fields, complete ancestor chains, canonical family IDs/floors, inherited privacy, leaf-only registration, readonly subtype hints, invalid/cross-route/legacy storage rejection and actual joined rows/streams. Include the later canonical `newEntity` caller correction. |
| Atomic inherited writes and lifecycle | SQL `inherited_mutation.cpp`, existing transactional executor/provider owners and runtime graph/save owners | Verify root optimistic versions, per-table write order, guarded first writes, authoritative readback, generated-value distinctions, stale/missing/partial failures, outer transactions, rollback/retry and asynchronous cleanup. Temporary joined-write rejection in an early checkpoint is not the final behavior or an approved permanent exception. |
| Typed views and governed graph Save | Core/runtime subtype identity, entity graph, Checker/Fix, Policy and commit-audit owners | Account for static versus runtime identities, malformed/unknown/ambiguous hints, graph-local tags, presentation exclusions, real SQLite graph changes and no-op/recovery behavior. Compare the shared Save corpus with its exact named exceptions; do not infer complete inheritance from direct SQL writes. |
| Current ownership, imports and delivery boundaries | The qualified owners above, shared/indexed descriptors and finalized ledgers from M4 | Confirm the current representation still executes required consumers, explicit copies, actual User deletion and resource cleanup. Keep header, import/mixed, installed and generated evidence at their actual source and stage boundaries. Declarations alone establish none of these execution claims. |

## Reconcile historical descriptions before implementing

The earlier `m3_remaining_work.md` and `joined_inheritance_plan.md` retain valid
checkpoint history. Their former remaining-work paragraphs must be reconciled
with subsequent evidence rather than repeated as a current implementation list:

- Readonly subtype, atomic/pending joined writes and governed inherited graph
  Save have later checkpoints and separately qualified original observations.
- The shared inherited Save differential retains 93 exact observations and
  fifteen Fix-affected observations; six of those also have the documented
  stricter recovery-admission boundary. All undeclared differences remain errors.
- Runtime-state diagnostics, canonical/native pending-owner mapping, immutable
  descriptor/layout/indexed ledger delivery and finalized consumers have later
  M4/diagnostic qualifications. They do not relabel earlier source receipts.
- Context now resolves canonical family metadata, and the later M1 correction
  passes `ENTITY_NAME` from `newEntity` to that owner. An old legacy alias cannot
  be treated as the current inheritance allocation contract.

The user-approved numeric-representation/Fix, pre-Policy recovery admission,
ID-only inherited update and nonfilter statistical-governance exceptions retain
their exact scopes. Do not restore a reference defect or widen a comparator's
exception projection while gathering current evidence. GBK implementation stays
deferred with explicit unsupported execution; no fallback encoding is accepted.

Direct source inspection confirms that the public row engine returns NULL for
the seven unsupported statistical/bitwise aggregates. Its fallible SUM retains
the five distinct numeric error kinds. The separate SQLite provider implements
those bounded aggregates. Neither a generic unsupported-operation error nor a
provider implementation can replace the row engine's own locked contract.

## Execution order

1. Construct a requirement matrix of exact locked source owner, current C++
   implementation, original receipt, candidate receipt and unresolved consumer.
   Inspect source and actual evidence; inventory or stale prose is insufficient.
2. Identify concrete gaps or changed consumers. Capture frozen preimages before
   fixes and keep function changes separate from directory/module export changes.
   Do not rerun successful original builds when unchanged retained observations
   can be admitted with their exact source and artifact identities.
3. Rebuild the current native selection required by the complete runtime matrix.
   Bind actual executables, full fixture closure, executed commands, JUnit and
   source identities. Historical comparisons use their separately qualified
   original source; current runtime consumers must not depend on an incompatible
   old expected shape or an original-only receipt.
4. Requalify relevant actual imports/mixed consumers and lifetime paths when their
   source/representation coverage warrants it. Default to native; use sanitizers
   for memory/cleanup concerns, keep leak scanning disabled, and do not add a
   routine MIPS/QEMU run. No physical-router execution is requested.
5. Resolve all remaining M3 runtime rows and explicitly identify M6 generated
   and M7 installed/full-pair responsibilities. Close a stage only from evidence
   matching its complete declared requirements. M0/M1/M5/M6/M7 and the full goal
   retain their independent exits.

This audit adds no database provider, SDK, encoder, runtime dependency, production
test executor or GPU implementation. SQLite remains the only database backend;
compact C++ ownership must preserve every retained core abstraction.
