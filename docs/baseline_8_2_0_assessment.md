# Rust 8.2.0 compatibility assessment

Reviewed on 2026-11-23. This is an initial source assessment for the next C++
alignment effort. The active C++ reference remains Rust 5.0.6 during this review.
The published C++ 0.1.0 release retains its existing source and qualification.

The differences below describe that pre-migration checkpoint. Implementation
progress is tracked separately in the [active migration plan](migration_8_2_0_plan.md)
and [foundation evidence](parity/v8_2_0/correctness_foundations.md).

## Exact versions and evidence

| Role | Version and source |
| --- | --- |
| Current Rust reference | 5.0.6, `fe82a18982415f1746df9a2cf7c42f5e9abdc6d3` |
| Proposed Rust reference | 8.2.0, `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` |
| Paired generator release | 4.3.0, `2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7` |
| Current independent C++ producer | `cpp_support`, `df0c496d04a9fe738f49fc387be729804a46c0de` |
| Current C++ release | 0.1.0, `77652acb641c07a42546b4d90240b38bafd92e61` |

Rust 8.2.0 was published on 2026-11-23. The crates.io `teaql-runtime` 8.2.0
checksum matches the corresponding GitHub release asset digest, and that crate
is not yanked. Generator 4.3.0 was also published that day and declares Rust
8.2.0 as its default dependency. See the [Rust release](https://github.com/teaql/teaql-rs/releases/tag/v8.2.0)
and [generator release](https://github.com/teaql/teaql-code-gen/releases/tag/v4.3.0).

The complete tree comparison changes **821 paths**. The five core/runtime/SQLite
`src/` trees plus `teaql-macros/src/` contain **135 changed paths**, with 35,526
added and 1,225 removed lines. This envelope includes embedded tests and JSON
catalogs; it is a review inventory, not an acceptance count. All paths, Git blob
identities, per-area totals and release intervals are retained in the
[structured review](../measurements/upstream/2026_11_23_rust_8_2_0_review/delta.json).

Remote tag commits are authoritative for the release intervals. The local
`v8.1.0` name points to a different commit from the remote tag; the review uses
remote `ffe1d21d9ba3664bac2b00d167c298f66de8dccd` explicitly. The local working
branch and historical tags were preserved. Those two 8.1.0 commits have identical
Git trees; the difference is release provenance rather than source behavior.

## Changes since 5.0.6

| Version boundary | Material changes | C++ migration implications |
| --- | --- | --- |
| 5.0.7 | Optional standard telemetry, physical SQL and request-tree lineage, bounded export/shutdown behavior; generated pagination moves to ordinary list execution with optional count. | Requalify telemetry SPI, cancellation and pagination routing. Keep external exporters separate from the edge kernel. |
| 6.0.0 | Stricter creation/ID reservation, Context-root admission, post-Fix validation and mutation/version rules; model-owned JSON codecs; natural Checker/E diagnostics; exact numeric and in-memory aggregate behavior. | Review creation failures, scalar domains, mutation plans and JSON boundaries before updating generated callers. |
| 7.0.0 | Lazy construction and single pinning of observed business futures; preserved SQL observation/cancellation; rusqlite 0.41.1/libsqlite3-sys 0.39 and security dependency updates. | Preserve async lifecycle semantics using C++ Context ownership. Review actual SQLite engine/options and errors; Rust driver types do not translate into a new C++ runtime dependency. |
| 8.0.0 | A layered statistics plan, owner-grain populations, HAVING/order/page membership, exact SQLite numeric comparisons, statistical/bitwise kernels, GBK ordering, native joined inheritance and contextual Fix refinements. | Add the new planning and inheritance responsibilities across core, SQL, runtime and provider layers. Ordinary aggregate methods alone do not implement this scope. |
| 8.1.0 | Application-owned RuntimeLogger with JSON/human presentations, file rotation/retention, whole UTF-8 events and common privacy projection. | Keep this logger's contract distinct from the older LogManager. Requalify privacy under plaintext-debug opt-in. |
| 8.2.0 | Shared entity descriptors, generated symbol identities and field/relation slots, indexed mutations, fewer ledger copies, finalized-plan reuse and borrowed Checker/Fix paths. | A direct fit for edge allocation work, with explicit GlobalContext/UserContext ownership in place of Rust's concrete sharing mechanism. |

The [changelog](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/CHANGELOG.md)
covers only some release boundaries. The table also uses exact commit intervals
and selected implementation sections; it is broader than the 8.2.0 release note.

The Rust 7 boundary changes public SQLite driver types to rusqlite 0.41.1 and
documents Rust 1.89 or newer for generated SQLite consumers. Those requirements
affect the Rust comparison/generation toolchain. C++ continues to use the SQLite
C API and C++20; its actual SQLite engine and enabled functions need independent
comparison.

## Important 8.2.0 mechanics

### Generated symbols and shared metadata

[`symbol.rs`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-core/src/symbol.rs)
introduces `ModelSymbols`, `EntitySymbols`, `EntityTypeId`, `FieldSlot` and
`RelationSlot`. IDs and slots index a particular generated layout. The owner
dictionary participates in validation; matching slot numbers from different
models cannot be treated as interchangeable.

These are model metadata identities. Database row IDs and C++ checked-reference
allocation identities remain separate. Numeric slots are not persistent wire
identifiers. Model keys and physical SQL columns keep their existing meanings.

`EntityDescriptor` becomes a shared immutable-data handle with copy-on-write
mutation. Derived entities reuse one descriptor per concrete type. The generator
also shares fixed field descriptors containing model, query, member and SQL
identities. This reduces repeated field-name and descriptor construction.

C++ can retain immutable metadata in explicit GlobalContext storage and borrow
it through UserContext. Context-specific modifications need separate owned
state. Compile-time symbol literals are immutable program data; dynamically
allocated metadata and caches must obey the existing allocation/lifetime rules.
Context closure still invalidates its query, expression and result borrows.

### Indexed mutations and finalized Save plans

[`mutation.rs`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-core/src/mutation.rs)
retains a named compatibility path and adds indexed storage with sparse slot/value
entries, named extras and a lazily materialized legacy map. `MutationField`
transports either a layout-bound slot or a name through the persistence boundary.
Dynamic fields and compatibility callers retain their named responsibilities.

The [Save implementation](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/entity_save.rs)
captures the finalized change set for policy, privacy and execution. Relation
preflight uses a borrowed ledger view instead of repeatedly rebuilding the whole
change set. Checker adapters gain borrowed dirty-field inputs and isolated Fix
changes. Validation can inspect the mutation state after Context-owned fixes.

Retain the distinctions between mutation inputs, snapshots and generated values.
The optimization changes representation and borrowing, not the authority of a
client value or the order of governed persistence.

## Correctness changes to prioritize

| Area | Source responsibility and migration risk |
| --- | --- |
| IDs and creation | `UserContext::next_id` rejects zero; counter exhaustion returns an error; joined descendants share the inheritance-root ID space. Fallible generated creation must propagate failures. |
| Fix and Save | Context fixes depend on effective business changes. Equal/no-op changes, cancelled new children and normalization must not create phantom writes. Validate finalized scalar/version transitions before customer policy and SQL; preserve outer transaction ownership and rollback restoration. |
| Numeric domains | Modeled Integer width, fractional integral input, Boolean input and non-finite values receive explicit validation. In-memory SUM preserves signed/unsigned/Decimal/floating domains and reports overflow, precision loss or incompatible domains. |
| Query statistics | Every layer retains its own population and measure owner. Deduplication, grouped identity, empty results, HAVING, ordering and paging must remain correct through roll-up and membership. |
| SQLite | Exact Decimal collation/functions, bounded variance/stddev and bitwise aggregates, and actual GBK keys extend provider behavior. The statistical kernels keep bounded state rather than buffering every value. |
| Inheritance | Joined parent/child storage shares schema, read and mutation metadata; root optimistic-version guards and atomic transactions govern writes. Read-only subtype hints do not select arbitrary application behavior. |
| JSON and diagnostics | Model-owned strict codecs preserve loaded/omitted/NULL states and enforce traversal/collision limits. Human messages retain declaring model identity and selected graph locations while protecting sensitive constraints. |
| Logging | RuntimeLogger defaults to JSON and accepts JSON/human presentation selection. File format, rotation and privacy are validated together; ordinary audit output remains masked under the separate debug opt-in. |

Relevant source owners include
[`aggregation_plan.rs`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-core/src/aggregation_plan.rs),
[`statistical.rs`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-sql/src/statistical.rs),
[`inheritance.rs`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-sql/src/inheritance.rs),
[`inmemory_engine/sum.rs`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/inmemory_engine/sum.rs)
and [`runtime_logging.rs`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/runtime_logging.rs).

## Confirmed C++ differences from selected sections

- `AtomicCounterIdGenerator::generate_id` currently uses `fetch_add`, with a Debug
  overflow exception and wrapping Release arithmetic. This preserves the old
  reference behavior; the new reference requires a fallible exhaustion result.
- Generated Assist currently documents that a creation ID-allocation error leaves
  ID zero/unloaded, and that a successful zero is loaded. The new reference's
  explicit rejection and fallible creation require a deliberate API transition.
- Current `MutationValues` owns a named `Record`. It has no generated-symbol
  indexed representation matching the new path.
- The current formatter selects the legacy DebugReader for `json` or `debug`
  and otherwise HumanReader. That is not proof of the new application-owned
  RuntimeLogger's presentation, validation or file-lifecycle contracts.

These are concrete differences, not a complete C++ gap matrix. Existing C++
implementations may already satisfy parts of the wider behavior and require
source comparisons before being classified.

## Generator pairing and example contracts

Generator 4.3.0 explicitly adopts Rust 8.2.0 and supports the opt-in
`teaql_rs_generated_symbols="true"`. That option is a Rust generation contract;
C++ needs an intentional mapping and compatible adapters.

The School grouping contract distinguishes a scalar relation identity result
such as `school_type_id`, an explicitly chosen result alias, related object
details such as `school_type`, and the physical SQL column name. Keep those
identities separate in C++ descriptors, Q result decoding and E access paths.
Generated writes also separate Context-owned Fix from read-only validation where
the selected runtime supports it.

Retained Rust examples contain mixed historical dependency/provenance versions.
The narrow fixture still identifies an older producer/runtime, while the newer
field-descriptor migration has its own receipt. Use the exact new producer and
fixture evidence; changing version labels on old corpora does not requalify them.

Coordinate the eventual C++ generator update with the
[Agent Kit layout review](agent_kit_layout_review.md), preserving generated
implementation boundaries, readable Assist, editable application source and
explicit workspace/release dependency selection.

## Scope and suggested order

SQLite remains the only C++ database provider. Additional Rust HTTP/S3 crates,
remote exporters, cloud, web, MySQL and PostgreSQL integrations stay outside the
agreed implementation scope. Newly added core HTTP/object-storage interfaces
need explicit responsibility review even when their external implementations
are excluded. The same applies to telemetry SPI and cancellation contracts.

Rust now uses additional numeric and encoding dependencies. Review their exact
semantics before choosing compact C++ implementations; the Rust dependency list
does not authorize adding equivalent third-party libraries automatically.

1. Prepare exact runtime/generator locks and a new source/capability delta ledger,
   with explicit scope decisions and a fresh compatibility-exception review.
2. Implement correctness foundations: fallible creation/IDs, finalized Fix and
   mutation rules, scalar/JSON boundaries and request ownership.
3. Implement layered statistics, SQLite functions and joined inheritance in their
   owning runtime/provider layers.
4. Implement shared metadata, indexed mutation storage and borrowed/finalized
   ledger execution with explicit C++ lifetimes.
5. Align RuntimeLogger and the relevant telemetry/cleanup contracts.
6. Update the independent generator against 4.3.0, then generated libraries,
   Assist and canonical application workspaces. Preserve the handwritten examples
   and all historical receipts.
7. Qualify actual source comparisons and generated SQLite consumers for 8.2.0.
   Use affected native tests routinely; apply sanitizer, module and MIPS checks
   where the changed lifetime, export or architecture contract requires them.

Each step needs new evidence. The earlier 5.0.6 P0-P7 acceptance and 0.1.0 release
checks remain valid at their recorded checkpoints and do not establish 8.2.0
acceptance.

## Assessment limits

This review used immutable Git objects, release/registry metadata, commit
intervals and selected source sections. It ran no generation, compiler, runtime,
sanitizer, module or MIPS tests and makes no performance claim. Full per-source
semantic qualification remains work for the version-synchronization effort.
