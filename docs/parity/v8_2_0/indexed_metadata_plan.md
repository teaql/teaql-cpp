# Shared symbols and indexed metadata implementation plan

Continue M4 under the exact Rust 8.2.0 and Generator 4.3.0 migration locks.
The immediate completed parent is the
[historical entity-runtime routing checkpoint](historical_entity_runtime_checkpoint.md),
whose source freeze contains 473 production and 1,016 acceptance inputs. Keep
the complete M0–M7 goal active. This plan introduces no generator changes or
additional runtime dependency.

## Source responsibilities

| Responsibility | Locked Rust source |
| --- | --- |
| Generated dictionary identity, field/relation slots and validation | `teaql-core/src/symbol.rs` |
| Named/indexed mutation values, transport field identities and legacy materialization | `teaql-core/src/mutation.rs` |
| Optional entity/descriptor symbols | `teaql-core/src/entity.rs`, `teaql-core/src/meta.rs`, `teaql-macros/src/derive_impl.rs` |
| Key identities, ledger layout admission, indexed operations and graph compatibility | `teaql-runtime/src/entity_runtime.rs`, `teaql-runtime/src/graph.rs` |
| Registered metadata and Context delegation | `teaql-runtime/src/registry.rs`, `teaql-runtime/src/context.rs` |
| Finalized changes, borrowed preflight and Checker consumers | `teaql-runtime/src/entity_save.rs`, `teaql-runtime/src/mutation_policy.rs`, the relevant `data_service` owners |

The generator's `generator/src/main/resources/generator/rust-lib-core/lib/index.stg`
and `generator/src/test/java/com/skynet/codegenerator/RustGeneratedSymbolsTest.java`
describe later delivery. The locked generator enables direct slots through
`teaql_rs_generated_symbols`; its compatibility test retains string-keyed output
for the older runtime configuration. Do not infer that every generated workspace
already uses symbols, or change C++ generation before runtime qualification.

## Runtime-first sequence

1. **Immutable dictionary foundation.** Preserve `EntityTypeId`, `FieldSlot`,
   `RelationSlot`, `ModelSymbols` and `EntitySymbols`. IDs are generation-local
   offsets, separate from business/database identities. Preserve source lookup,
   ordering, exact validation messages and pointer-based layout identity. Model
   entity names need not be sorted; fixed field names are nonempty, sorted,
   unique and cannot start with `#` or `_`. Relation validation only checks the
   source's sorted/unique requirement. Do not silently impose extra restrictions.
   Two independent generation identities with identical text remain different
   layouts. Provide structural Debug without manufacturing indexed state.
2. **Sparse indexed values and explicit compatibility.** Retain distinct
   `MutationValues`, `MutationField`, persisted snapshots and generated values.
   Store fixed assignments as ordered slot/value pairs with the owning layout;
   keep genuinely named extras separately. Preserve replacement/removal order,
   named equality/ordering, lazy read-only legacy materialization, its invalidation
   and the source's mutable legacy transition. Existing named APIs must remain
   usable without maintaining an eagerly duplicated authoritative map. Qualify
   the compatibility boundary before migrating its callers.
3. **Ledger and graph binding.** Add optional generated identities to typed keys,
   snapshots, graph/runtime state and registered models. Key equality keeps the
   source's canonical entity/ID semantics; layout admission remains an independent
   check. Preserve named fallbacks and exact conflicting-layout errors. Rebind
   known named fields once; unknown/dynamic names retain their separate path.
   Carry direct slots through scalar changes and relation identity operations.
   Requalify composition, copying, recovery and current raw Debug outputs.
4. **Shared immutable descriptors.** Preserve descriptor/field/relation stores,
   inheritance and per-operation modifications as distinct abstractions. Share
   immutable data only within an allowed ownership domain. Modifying a retained
   descriptor must isolate its changes; cross-domain retention copies to its
   explicit destination. Never use shared ownership to extend a UserContext.
   Verify canonical model names separately from physical/quoted column names.
5. **Finalized and borrowed consumers.** Extend the already-qualified finalized
   change-set boundary through Policy, privacy, execution, preflight and Checker.
   Do not reread mutable assignments after Policy or borrow a temporary owner.
   Preserve asynchronous completion/cancellation and resource cleanup. Actual
   SQLite graph operations, dynamic extras, denied plans, late failures and
   retry behavior must retain their prior audit and transaction semantics.

Each sequence has its own source-bound checkpoint. The dictionary foundation
alone does not qualify indexed storage, its use by existing generated models,
allocation improvements, full M4, M6 or the complete migration.

## C++ ownership and compatibility

Immutable generated names may be program-lifetime data. Construct dictionary
identities only from literal-backed static definitions with an explicit generation
identity. Prevent ordinary runtime strings, stack arrays or copied dictionary
objects from masquerading as immortal references. Do not create a singleton
cache containing application/Context data. Mutable rows, assignments, extras,
materialized maps and finalized operation state remain in their explicit Global
or UserContext arena; nested strings/containers use that destination allocator.

Preserve the public C++ API where possible. A compatibility facade must delegate
to one authoritative representation and expose its materialization cost; it must
not hide two independent sources of truth. Static layout pointers do not extend
the lifetime of any Context-owned value using those layouts. No generation-local
ID or slot becomes a stable wire identifier.

Historical 5.0.6 scripts, corpora, expected outputs and completed receipts remain
unchanged. Current routing qualification must preserve every preceding unrelated
row while permitting independently registered new current checks. Any extension
must continue to reject additional consumers/owners of historical evidence, and
must receive its own ordinary/optimized positive and corruption qualification.
Do not relax the historical receipt, shared guards or actual Context unit checks.

## Acceptance

Use the locked original module bodies for common dictionary observations and
then the complete relevant mutation/ledger source contracts. Keep original and
candidate sources/executables separate, with exact tool/source/argument/output
identities. A standalone original symbol probe can use the unchanged source's
standard-library-only implementation without building an unrelated workspace.

Cover empty and malformed layouts, every source validation precedence, Unicode
data, field/relation boundary slots, unknown names, distinct identical layouts,
cross-layout operations and direct versus named equality. Add meaningful compile
positives/negatives for static lifetime construction and distinct slot types.
Check zero-allocation literal lookup without weakening allocator/lifetime gates.
Verify the public header and actual imported-module consumer independently.

Use native and affected tests by default. Run relevant ASan/UBSan for value
ownership, legacy caches, cross-domain copies and asynchronous borrowed consumers;
keep final leak scanning disabled. Use MIPS only for an affected target-toolchain
or architecture contract. Run both pinned formatting commands after C++ edits,
the affected export/path checks and ordinary/optimized Python admission controls.
Those inventory checks remain separate from semantic acceptance.

Capture frozen preimages before edits. Register owned probe cleanup at creation,
wait for every compiler/linker, preserve compact failed diagnostics and remove
consumed disposable outputs. Reuse the committed profile directories, preserve
shared caches and record retained/reclaimed sizes at each checkpoint. Keep the
approved recovery Fix and pre-Policy admission exceptions throughout this work.
