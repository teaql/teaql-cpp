# QueryRequest ownership and SQL request provenance

This work follows the qualified [Core request-tree checkpoint](request_tree_and_statistical_governance.md).
It implements the corresponding data-service envelope, SQL binding and safe-log
owners from locked Rust `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. The full
[M0-M7 plan](../../migration_8_2_0_plan.md) remains active.

## Implementation order and contracts

1. Bind each `QueryRequest` to an immutable Core header. A compatible existing
   scope is retained; a supplied different intent creates a new invocation.
   Public query replacement accepts unbound bodies or the same root identity
   and rejects another invocation, even if its comment and purpose are equal.
   Explicit child/operation derivation can bind reusable templates to a parent.
2. Preserve the trusted request intent separately from local child comments,
   body modifications and diagnostic trace frames. Expose business ancestry
   from the immutable header; retain flags and relation traces across body
   replacement. Explicit destination copies preserve identities and copy all
   nested state without retaining a source Context.
3. Capture participating scopes through shared SQL bindings during ordinary,
   nested, statistical and cached compilation. Rebinding replaces stale trees
   with this execution's exact scopes. Retained SQL log templates omit business
   traces, intent redactions and raw request trees before copying metadata into
   their longer-lived owner. The preceding checkpoint covers key normalization
   for root and expression-membership headers; complete query-key review remains
   a separate migration obligation.
4. Carry the business trace and request tree through execution metadata to the
   runtime logging boundary. Scrub every tree name, detail and optional method
   with the same protected operands used for intent and bindings. Preserve node
   IDs, parentage and kinds. Include these fields in safe-reprojection identity;
   changed debug input must not reuse a previous safe projection.
5. Qualify public envelope semantics against original Rust, real SQLite plan
   reuse and nested populations, privacy canaries, explicit destination copies,
   Context closure and independent module consumers. Keep source transitions,
   original observations and profile receipts separate from the preceding
   request-tree checkpoint.

## Original-source evidence

The [public observer receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/query_request_original/report.json)
records 204/204 matching observations: 188 successful request/SQL-tree inputs and
16 explicit admission failures. The fixture uses public QueryRequest and SQL
dialect compilation, including immutable-root replacement, explicit derivation,
recapture, native/framework operations, aliases, flags and current request trees.
It does not attach a module to private production source.

The original selections separately pass eight data-service request-tree tests,
two private SQL binding tests and three runtime request-tree privacy tests. The
privacy selection is additional Rust evidence, not a claim that the public
observer compares every logging operation. The source checkout remains clean.

The first observer attempt passed an EntityDescriptor by reference where the
public Rust expression API requires an owned descriptor. That fixture failure
and its terminal cleanup receipt remain in `query_request_original_fixture_failure/`.
Correcting the argument did not change original production code or expectations.
The two owned attempts reclaimed 1,027,504,849 source/build file bytes in total;
compact commands, hashes, source identities and outcomes remain in measurements.

## Qualified candidate and lifecycle

The [qualification](../../../measurements/migration/2026_11_23_rust_8_2_0/query_request_qualification.json)
records 68/68 native, 50/50 ASan/UBSan and 4/4 module/import checks. Fourteen new
C++ contracts cover binding, replacement, derivation, validation, explicit copies,
SQL bindings, actual nested/statistical SQLite execution, native cancellation,
transaction provenance and safe log delivery. Ordinary and optimized Python
replay the 204 original outcomes and validate imported/CLI corruption controls.

The source freeze covers 434 production files and 199 acceptance inputs. Every
input remained unchanged during each final profile. Formatting checks 1,915
handwritten files, and the module catalog verifies 1,612 exports. Initial C++
compile/fixture failures and the explicit 8.2.0 regression expectation changes
remain in the diagnostic report and source/fixture transitions. The historical
5.0.6 reference and retained observers/corpora were not rewritten.

The artifact lifecycle retains the three stable profile directories and compact
evidence; all task-owned Rust probe outputs are removed. Shared targets and other
sessions were untouched. No MIPS/QEMU or physical-router run was performed for
this slice. Sanitizer leak scanning remains disabled. Complete stage and baseline
acceptance are still unproven.

## Remaining migration boundaries

This owner does not close all runtime helper ancestry. Count, facet, relation and
pagination execution must each distinguish their actual request from a diagnostic
source AST and preserve operation metadata through request/model adapters and
later generation. Non-filter memberships and complete query-key/navigation
review remain open. Full 8.2.0 Debug, RuntimeLogger, telemetry lifecycle and log
presentation qualification retain their separate M1/M5/M7 requirements. Provider
kernels, inheritance, metadata/ledger allocation and generated delivery also
remain on the full plan. No network SDK or new runtime dependency is added.

The next runtime owner is `EntityDataServiceAccess::query_scoped` in
`detail/data_service/entity_service.hpp`. The locked Rust
`query_scoped_service_with_source` deliberately takes both an actual execution
query and a diagnostic classification source: it computes ownership from the
former and sensitive-operand provenance from the latter. Counts, facets and
streams must preserve that separation when a parent AST is removed or rewritten.
The retained `requested_list_count_tests.rs` and generated-support count/facet
paths provide the next source cases. Relation child services and pagination
helpers follow, using the same immutable Core scopes and data-service envelope.
