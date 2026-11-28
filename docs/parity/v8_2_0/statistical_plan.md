# Core statistical planning

This implements the Core planning responsibilities locked to Rust 8.2.0
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It is a selected M3 checkpoint.
SQL lowering, SQLite kernels, Context population governance and joined
inheritance retain their separate requirements in
[m3_remaining_work.md](m3_remaining_work.md).

## Query entry and retained abstractions

`NamedExpr::is_aggregate` recognizes aggregate functions through Identity
wrappers. Classification does not validate operand arity or types; oversized
wrappers route to the fallible planner. `aggregate_expression` keeps the first
aggregate with a matching alias, including field aggregates. Dimension aliases
remain visible so a conflicting measure is rejected instead of suppressed.
`group_by_expr`, `has_aggregate_projection`, `has_layered_statistics` and
`requires_statistical_plan` retain their original routing responsibilities.
An ordinary to-one detail selection keeps its entity-ID enhancement path.

The separate `StatisticalPlan`, `StatisticalLayer`, `RollupEdge`,
`DimensionBinding`, `MeasureBinding` and `StatisticalPlanError` types are public
Core APIs. The `aggregation_plan` namespace and qualified Core facade expose
the same declarations. `GroupingExpressionSource` is the allocator-aware C++
carrier for Rust's owned `(String, DataType)` grouping result.

Plans retain an unchanged request and metadata snapshot per layer, source-first
incoming edges, logical relation keys, nested output paths and entity identity
grain. Measures retain their owner, complete scalar operand, source field and
input type. Grouped parents replace intermediate FK dimensions; ordinary
parents retain identity and selected scalar fields. Aggregate-only parents
remain global statistical dimensions. SQL must consume these responsibilities
without multiplying parent measures by child fan-out or summing averages.

## Admission boundaries

Planning validates metadata, identity grain, matching to-one roll-up targets,
target identity keys, common data-service routes and unique relation outputs.
Result paths reject duplicate, container-prefix and dotted-alias collisions.
Physical column names never replace logical fields. Group transforms validate
Identity, SOUNDEX and GBK source/result domains. GBK's binary result contract is
retained here; its execution remains explicitly unsupported under the agreed
migration scope.

Aggregate expressions retain the source's numeric, ordered and integer domains.
They reject nested aggregates/subqueries, invalid arity, unknown fields,
out-of-provider unsigned constants, non-finite parameters and unsupported
literal shapes. Scalar NULL and typed NULL stay distinct from COUNT(*).
Error messages never interpolate operand values. Ordinary field aggregates
retain the original planner's validation boundary; provider-specific type
admission remains an independent downstream responsibility.

`statistical_query_graph` traverses each embedded population independently,
including filter, HAVING, expression projections, ordering and roll-ups.
Relation enhancements remain outside that single statement graph. The complete
graph and plan have separate 64-query/layer limits; expression traversal and
binding enforce their respective 64-level rules. The C++ mutable expression
representation also explicitly rejects a malformed SubQuery node, a shape that
Rust's enum constructor cannot represent.

## Allocation and lifetime

`StatisticalPlan::build(destination, query, lookup)` borrows a synchronous
metadata lookup and owns all resulting requests, descriptors, paths, edges,
operands and errors in the explicit destination resource. No database, hidden
builder, default allocator or new dependency is needed. The allocator-aware
copy constructors and `clone(destination)` perform explicit deep copies.
Managed plans allocated through UserContext are invalid after close; an
ordinary wrapper does not extend that lifetime. Retention in GlobalContext
requires an explicit destination copy through the Context allocation API.

The request-graph result owns its vector in the destination resource and borrows
the original requests. It does not retain the query or its Context. Its pointers
must be consumed while that original query is alive.

## Qualification

The first native run passed 12/13. Its graph-budget fixture used `all_of`, whose
ordinary simplification deduplicated repeated predicates. The corrected fixture
constructs the raw And request tree, matching the original Rust budget test.
The original failing JUnit is retained separately; no production behavior or
expected original outcome was changed to fix that fixture.

The subsequent native selection passes 13/13. It covers query classification,
graph/layer limits, computed dimensions, multihop requests, owner grains,
metadata/relation errors, aliases, every aggregate expression family, scalar
parameters and explicit retention/expiry with the PMR default resource disabled.

The isolated original Core selection passes 27/27 unmodified source tests.
All 1,000 shared public inputs match the C++ output, including valid plans,
errors, routing classification, request graph order, field/column metadata,
expression operands, input/result types, aliases and nested paths. The corpus
contains malformed and oversized wrappers, metadata type combinations, scalar
boundaries, independent populations, multihop roll-ups and invalid targets.
The original production files are hash-checked before and after the run. Its
temporary source/build tree was removed after retaining compact evidence.

The [original receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_plan_original/report.json)
records commands, source hashes, outcomes and cleanup. The retained original
observations are independently checked against their corpus/fixture hashes and
successful receipt before candidate replay. Ordinary and optimized Python
controls exercise the imported admission helper with malformed records.

These results establish selected Core plan construction. They do not prove SQL
execution, every downstream population's authorization, complete runtime
statistics, generated APIs or complete M3/M0-M7 acceptance.

The final [checkpoint](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_plan_qualification.json)
records 33/33 native integration checks, 17/17 selected ASan/UBSan checks and
2/2 independent module/import checks. Both native and sanitizer selections
replay all 1,000 original observations through ordinary and optimized Python;
the latter also exercises real Context reclamation under instrumentation.
The module selection covers a Core-only import plus the existing mixed-header
and isolated-export suite, with all 1,592 catalog exports checked separately.
An initial module runner used a stale CTest name after successful compilation;
the corrected selection and its diagnostic are retained separately. No source
or expectation change was needed for that runner correction.

The [source freeze](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_plan_source_freeze.json)
identifies 423 current production files and 18 acceptance inputs. Formatting
apply/check passed for 1,888 handwritten files. Stable committed build
directories were reused; temporary Rust output was reclaimed. Shared caches,
references and other sessions were preserved. These checks do not include
MIPS/QEMU, physical-router execution or full-suite release qualification.
