# Joined inheritance implementation and acceptance

This continues M3 of the [8.2.0 migration](../../migration_8_2_0_plan.md), after
the [Decimal integration checkpoint](sqlite_decimal_integration_checkpoint.md).
Rust remains fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. The complete
goal stays active until all stage exits are qualified.

## Source owners and implementation order

1. **Logical metadata, identity and privacy.** Preserve `joined_parent`,
   `InheritanceChild`, the complete logical field layout, the family root and
   the physical storage descriptor from Core `meta.rs`. Custom ID allocation
   and bootstrap floors use the family root. A child cannot weaken an inherited
   field's logging policy. Missing policy information remains fail closed.
   Descriptor copies name their destination Context; shared immutable metadata
   and isolated customization retain their separate M4 requirements.
2. **SQL population, schema and reads.** Port the single hierarchy validator
   from SQL `inheritance.rs`. Use its bounded root-first chain for physical
   descriptors and joined query sources. Include ancestors when only a leaf is
   registered, generate schema-only join foreign keys, and reject conflicting
   mappings and routes. Inspect existing child tables before creating the ID
   table or changing schema: flattened inherited columns require an explicit
   migration. Return the reference's readonly next-subtype hint; membership
   must still have exactly one selected operand. Qualify real SQLite schema,
   rows, filters, groups, streams and exact Decimal/statistical composition.
3. **Atomic mutations.** Follow SQL `mutation_execution.rs` and SQLite
   `inheritance_tests.rs`. Require transaction ownership before writes, split
   complete logical changes across declaring tables, and use one root version.
   Preserve insert/update/delete/recovery distinctions, guard and authoritative
   readback semantics, final-root-conflict rollback, retry state and the privacy
   provenance of the complete logical operation. Until this owner is qualified,
   new joined descriptors must fail before mutation I/O rather than using the
   ordinary single-table path.
4. **Typed views and runtime composition.** Preserve readonly runtime subtype
   identities, static view identity, graph-local tags, safe rejection of unknown
   or ambiguous hints and exclusion of runtime markers from persistence/JSON
   where required. A hint never authorizes a subtype or selects arbitrary
   application behavior. Verify Checker/Fix, Policy, audit and graph Save across
   inherited views. Shared/indexed descriptor and ledger work remains M4.
5. **Generated delivery and complete qualification.** M6 emits the locked
   generator's attested parent and subtype metadata through thin C++ adapters;
   retained generated files are not hand edited. M7 qualifies all selected
   inheritance responsibilities, refreshed imports/installed consumers and the
   generated SQLite workflow. Native scope and applicable lifetime/architecture
   evidence remain distinct. None of steps 1-4 alone closes inherited Save,
   generated acceptance, M3 or the complete migration.

## Ownership and layer boundaries

Core metadata owns model identity and storage shape. SQL owns hierarchy
validation, source lowering and physical descriptors. SQLite owns inspection,
native DDL, transactions and row resources. Runtime owns trusted Context entry,
ID routing, governance and lifecycle. A synthetic inheritance foreign key is
schema metadata, not an application relation or an extra graph participant.

All allocated metadata, nested strings, query state, rows and callbacks belong
to GlobalContext or UserContext. An explicit destination copy must survive
source close without retaining a borrowed parent. Ordinary wrappers never
extend Context lifetime. Native streams and asynchronous work finish before
arena blocks are reclaimed. No SDK, driver or new runtime dependency is added.

## Required evidence

- Public API observations against unchanged locked Rust source, with schema,
  SQL, parameter policies, metadata, typed rows and stable error boundaries.
- The original metadata, inheritance log-policy, family ID, SQL hierarchy and
  SQLite inheritance tests, distinguishing source-only results from current
  C++ qualification.
- Invalid depth, repeated identity/table, incompatible inherited properties,
  duplicate columns, conflicting physical descriptors, cross-route parents,
  malformed subtype hints and unchanged non-inherited queries.
- Only-leaf schema registration, real joined rows and schema-only foreign keys;
  existing flattened storage rejected without DDL or data changes.
- Cross-Context copies and close, metadata snapshot isolation, allocator
  propagation, lazy cursor cancellation and native resource reclamation.
- Subsequent real inherited writes, root/child stale failures, explicit and
  application-owned transactions, rollback/retry, immutable Policy plans and
  post-commit audit delivery. A query-only fixture does not qualify mutations.
- Exact source transitions, ordinary/optimized corruption controls, relevant
  native/sanitizer checks and registered cleanup of disposable oracle outputs.

The prior Decimal checkpoint's 66/67 expanded native result remains historical
evidence. Its unchanged executor fixture fails before and after that change at
the 8.2.0 statistical-order guard. Preserve its source and failure; versioned
historical routing is an independent M0/M7 obligation.

## Atomic write implementation contract

The next implementation step follows the locked SQL owner's
`execute_inherited` and `guarded` entry points. It must replace the temporary
write-admission refusal rather than treating that refusal as completed parity.

- Reject a non-transactional joined mutation before planning physical writes.
  Validate the hierarchy next, then require the logical optimistic version for
  Update/Delete/Recover. Insert uses the source's initial-version contract.
- Build physical requests from the complete logical request. Retain values only
  in their declaring storage descriptor. Root Update/Recover owns the single
  version transition; child requests do not invent independent versions. Skip
  empty child updates. Reject recovery assignments to identity/version before
  writing, with the source's validation order.
- Insert and ordinary update traverse root to leaf. Soft deletion affects the
  root only. Hard deletion traverses leaf to root, including the final root
  optimistic-version check. Recovery applies the root recovery and any declared
  child-field updates while preserving the logical Recover operation.
- A guarded mutation embeds authorization and the expected root version in the
  first physical write through a logical-population membership predicate. It is
  not a separate read-before-write check. A denied first write returns zero and
  performs no later writes. Later statements retain the original readback guard
  but do not repeat the first-write guard.
- Require exactly one affected row per admitted physical statement. Missing
  storage or a stale version produces the source's persisted-record error. The
  existing transaction owner must retain rollback/cancellation responsibility;
  neither successful earlier statements nor a final root conflict may escape
  an aborted operation.
- Only the final physical request performs authoritative readback, using the
  complete logical joined descriptor. If the mutation changes a field required
  by its readback guard, reject that readback and retain rollback responsibility.
  Return one logical affected row, a complete logical snapshot when applicable,
  and the ordered physical diagnostics without conflating generated values.
- Physical storage must preserve the complete logical subtype's field privacy,
  target-ID protection and request/batch intent provenance. Keep asynchronous
  children, observation callbacks, transport resources and cancellation within
  their existing Context and transaction owners.

Expand the shared original/C++ observation corpus for transactional insert,
updates to each declaring level, soft/hard deletion, recovery, missing versions,
denied guards, changing-guard readback, missing rows, final-root stale conflicts,
rollback/retry and diagnostic privacy. Native transport tests must additionally
cover pending work and Context close. Generated typed views and graph Save
remain later requirements; direct SQL-executor mutation acceptance cannot stand
in for them.

## Typed-view implementation order

Follow the [readonly subtype plan](runtime_subtype_plan.md) for the first I3
foundation. Its [checkpoint](runtime_subtype_checkpoint.md) distinguishes tag
admission, graph composition, presentation and no-op decoding from the still
required real SQLite governed inheritance graph Save acceptance. Runtime-state
Debug changes and historical observer routing require their own source-bound
qualification; selected identity checks do not close that diagnostic contract.


The subsequent [governed graph Save checkpoint](inherited_graph_save_checkpoint.md)
exercises real parent/child writes, static-model Checker/Fix and Policy identity,
post-commit business audits, stale/partial rejection and rollback/retry. It
repairs unloaded-list recovery and records the separate
[ID-only intermediate update exception](inherited_id_only_update_exception.md).
The unchanged original lifecycle/recovery-list tests pass 2/2; the selected
native integration passes 38/38. Final sanitizer/source qualification is recorded
by that checkpoint. These are handwritten runtime adapters, not M6 generated
delivery or a shared cross-language graph-Save corpus. Debug routing, module and
installed consumers, M4/M6 and complete stage exits remain required.

The [governed graph Save checkpoint](inherited_graph_save_checkpoint.md) now
qualifies nine SQLite contracts and 38/38 selected native plus 38/38 selected
ASan/UBSan entries. Preserve the separate original tests, deep-update exception
and retained shared SQL/view corpora. Runtime-state Debug, a shared graph-Save
differential, import/installed consumers and M4/M6 delivery remain required.

The [shared graph differential](inherited_graph_differential_checkpoint.md)
continues I3 with 108 real Save observations: 93 exact matches and fifteen
explicitly approved recovery Fix exceptions. Keep this selected corpus distinct
from the earlier 38-test acceptance and from full I3/M3 exit. Audit mapping and
ledger Policy-order regressions remain separately verified.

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
