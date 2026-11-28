# Runtime helper request ownership

This is the next implementation step after the qualified
[QueryRequest/SQL provenance checkpoint](query_request_and_sql_provenance.md).
Rust stays fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`; the locked
Generator 4.3.0 source documents how public runtime mechanisms are consumed.
The generator workspace and retained generated libraries are unchanged here.

## Implementation sequence

1. Carry operation descriptors through request selections, aggregates, facets,
   object groups and relation plans, including explicit allocator-aware copies.
   Keep the named page-count marker in QueryOptions independently of scalar
   aggregate projections. Runtime adapters retain descriptors rather than
   reconstructing native API names from aliases or SQL.
2. Bind a valid PurposedSelectQuery to one immutable root. Exact count derivation
   preserves a diagnostic source while clearing every execution-only projection,
   grouping, relation, facet and enhancement required by the locked contract.
   Split only a matching explicit ungrouped list-count marker. Other scalar
   aliases, grouped requests and ordinary lists retain their own semantics.
3. Give service preparation both the actual execution query and the diagnostic
   classification source. Derive trusted ownership and intent from the former;
   classify removed sensitive operands from the latter before protected I/O.
4. Propagate scopes into relation selections, relation aggregates, object-group
   enhancements, facets and pagination ID collection. Child templates lose stale
   execution headers before binding to their new trusted parent. Preserve native
   operations, local comments, exact parentage, target validation and cleanup.
5. Use the shared facet runtime from the handwritten application facade. A named
   count resolves list totals and the caller's aggregation alias; remaining
   scalar aggregates return aggregation metadata. Honor ID-set count reuse and
   keep grouped projections on the explicit row-result path. Preserve the bound
   UserContext, asynchronous snapshots and lowerCamelCase application methods.
6. Verify actual SQLite execution, Policy/Behavior observations, root/child trace
   identity, native methods, protected values removed from execution ASTs,
   cancellation and Context reclamation. Compare public derivation/adapter
   outcomes and the applicable original runtime tests at their exact revisions.
   Ordinary and optimized Python must reject malformed acceptance inputs.

## Scope and remaining migration

This work preserves separate Core, request-adapter, data-service, SQL and runtime
owners. It adds no dependency, provider or network adapter. It does not close
non-filter statistical membership admission, complete key/Debug/navigation
qualification, telemetry/RuntimeLogger, numerical kernels, joined inheritance,
metadata allocation, generation or the full M0-M7 handoff. Those responsibilities
remain on the [active plan](../../migration_8_2_0_plan.md).

## Implemented behavior under qualification

PurposedSelectQuery binds valid intent to an immutable request root. Service
preparation accepts the actual query separately from its diagnostic source, so
count/facet projections can classify removed sensitive operands without
replacing the invocation's trusted ownership. Entity creation shares the intent
validation but does not construct an unused execution header before a failing
ID reservation.

QueryOptions retains an explicit named-count operation. The handwritten facade
uses `count`/`countAs` descriptors; plain `aggregateCount` does not create this
marker. List execution separates only a matching ungrouped COUNT(*), retains
other scalar aggregation aliases, and returns the total under the caller's
alias. Exact count removes execution projections, sorting, slicing, grouping,
relations and enhancements while retaining membership and diagnostic provenance.
The page convenience operation reuses the derived count and preserves its alias.

Relation selection, relation statistics and facets retain native descriptors
through allocator-aware request adapters and plans. Child execution discards a
captured template's stale header before binding to its trusted parent. Shared
facet execution retains the original purpose and local child comment, and its
relation statistic is a helper of the facet operation. The facade delegates to
that shared owner instead of maintaining a separate facet implementation.

Pagination ID collection derives a helper from the already admitted request.
It does not run RequestPolicy again on a prepared query. Successful ID-set
pagination supplies the named total without an extra count statement. Each
physical statement retains its business trace chain; the locked contract emits
an additional request tree only for distinct scopes combined in one SQL.

The focused tests use SQLite and a null default PMR resource. They cover explicit
Global copies after source Context closure, independently governed children,
count denial, filtered facet statistics, cancellation and complete Context byte
reclamation. The unchanged Rust `requested_list_count_tests` selection passes
7/7 in a disposable exact-source checkout. Five tests exercise derivation; two
exercise Rust telemetry ownership and are not C++ telemetry acceptance. Native,
sanitizer and module qualification for this implementation is recorded below.

## Acceptance checkpoint

The [qualification receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_helper_qualification.json)
records 82/82 selected native tests, 70/70 selected ASan/UBSan tests and 5/5
module/import checks on one final source freeze: 435 production files and 512
acceptance inputs. The selected scope contains eleven focused helper contracts,
shared facet/async regressions and the earlier request-tree, envelope, privacy,
statistical and service regressions. All builds and tests exited successfully;
final leak scanning is disabled. No physical-router execution is claimed.

The corrected facade preserves a shared facet RuntimeError directly. A missing
relation retains its typed category; a provider failure receives the shared
adapter's Graph boundary once. Negative branches verify both cases. The page
convenience path derives named count once and returns the requested alias.

The [first-pass evidence](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_helper_pre_error_correction/README.md)
remains separate from the corrected source. It records native/sanitizer success
and a failing module fixture. Raw allocator-aware Core values must leave scope
before their Context resource closes; the corrected fixture retains an explicit
Global copy and destroys all source-owned locals before closure. Application
query wrappers keep their checked managed descriptions.

The unchanged original Rust selection is unit-test evidence. Its two telemetry
tests do not qualify the corresponding C++ observation owner. The 204 public
request-envelope observations rerun here are earlier regressions, not a new
shared helper corpus. A dedicated count/facet/relation/pagination differential,
full generated observation semantics and the remaining M0-M7 exits remain open.

The [artifact lifecycle](../../../measurements/migration/2026_11_23_rust_8_2_0/runtime_helper_artifact_lifecycle.json)
records removal of 404,611,072 allocated bytes from the disposable original tree.
Stable preset outputs and compact source/results are retained; shared Cargo
caches and unrelated sessions were not cleaned.
