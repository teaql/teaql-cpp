# Request headers and statistical population governance

This checkpoint follows the [statistical executor](statistical_execution.md).
The complete [M0-M7 migration](../../migration_8_2_0_plan.md) remains active.
Rust is fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.

## Core ownership and identity

The four source abstractions remain distinct: `QueryOperationKind`,
`QueryOperation`, `QueryRequestScope` and `QueryRequestTraceNode`. Operations
retain the exact supplied native method, optional alias/relation and the source's
six kinds. Invalid method identifiers fail unconditionally. Operation and scope
Debug shapes omit aliases, relation values and business comments. Trace-node
Debug and raw trace JSON still require privacy projection before public delivery.

A scope is a checked borrow of an immutable header registered in its explicit
Context. The header retains its parent, name, local comment, immutable root
intent and optional operation. Same-Context copies share that header. Explicit
destination copies allocate their own headers and intent, preserving logical
request identities through the existing allocation-identity mechanism. They do
not retain the source arena. Preserving identity also lets independently copied
siblings identify their common parent after the source Context closes.

Header equality and trace assembly use request identity rather than comment
text. Equal sibling comments do not create ancestry. A single distinct request
uses the ordinary trace chain without a redundant tree. Multi-request trees
emit parents first and retain operation method names on their actual nodes.
Raw trace serialization is an internal diagnostic shape: callers must apply
privacy before public logging or telemetry delivery.

SelectQuery stores process-local provenance separately from its public body.
Copies share immutable same-Context provenance; binding/clearing a scope creates
an isolated replacement. Clearing the scope preserves independent navigation
provenance and ordinary comment/purpose fields. Request-scope binding uses the
root intent; runtime preparation separately installs the actual local request
intent, as in the locked source. Private provenance cannot be populated by the
existing wire request adapters.

The SQL cache normalizes request scopes in the source Context before copying
the query shape into a longer-lived cache. Dropping a copied scope afterwards
would leave its registered header allocations in that destination arena. Root
and normalized subquery scopes are cleared before this retention boundary.

## Runtime preparation before protected SQL

EntityDataService binds a prepared request scope before Behavior and Policy.
Statistical parents pass through the same preparation path with a derived
operation and local child header. Trusted metadata validates relation identity,
to-one cardinality, storage keys and data-service route. A Policy cannot change
the validated population target. Paths introduced by hooks receive recursive
preparation and share the 64-population budget. Nested membership also retains
its own request boundary and canonical registered descriptor.

Layered statistics bypass ordinary entity-row enhancement after preparation;
their logical rows come directly from the qualified SQL statistical plan.
Incompatible relation/child/continuous-page enhancements fail explicitly.
Ordinary outer queries and entity streams prepare statistical membership before
opening the provider operation. Compact/direct typed preparation paths use the
same shared runtime owner rather than implementing statistics locally.

The selected SQLite tests observe actual statements with SQLite's trace hook.
They verify filtering at each owner population, exact native/local request
headers, deepest denial, rejected target rewrites, hook-introduced paths,
ordinary membership, entity-stream membership, incompatible enhancement,
metadata routing/storage rejection and bounded recursive preparation.
Denied cases execute no SQL.

## Evidence and remaining responsibilities

The [original request-tree receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/request_tree_original/report.json)
records 618/618 matching public Core observations: 602 successful header/tree
cases and 16 explicit input failures. It also records four unmodified Core
request-tree tests and 30 provider roll-up tests. Those provider tests exercise
additional Rust runtime behavior; they are not C++ acceptance of every such path.

Separate native, sanitizer and module receipts bind the formatted candidate and
affected regressions. The format transition preserves the original observer
checkpoint instead of relabeling an earlier source freeze.

The [qualification](../../../measurements/migration/2026_11_23_rust_8_2_0/request_tree_qualification.json)
records 66/66 native, 58/58 ASan/UBSan and 4/4 independent module/import checks.
The [contract ledger](request_tree_contracts.json) separates Core observations
from the nine real-SQLite runtime contracts. Ordinary and optimized Python
exercise differential replay and imported/CLI corruption controls. The source
freeze contains 433 production files and 24 acceptance inputs; all remained
unchanged during the final profiles. Formatting checks 1,911 handwritten files,
and the module catalog checks 1,610 exports.

The initial native and sanitizer selections each rejected one old completion
fixture before its fake native backend: the fixture supplied Recover version
`+3`, although the already-qualified 8.2.0 lifecycle requires a negative tombstone.
The retained patch changes that fixture to `-3`, preserving all assertions.
The combined module lookup also needed aliases already covered by the isolated
lookups. Initial failures, corrected input hashes and final receipts remain
separate. No production source changed between those initial and final profiles.

The owned original probe reclaimed 399,508,863 source/build file bytes after
retaining its compact evidence. Stable profile outputs remain available for the
ongoing migration. Shared caches and other sessions were untouched. MIPS/QEMU
and physical-router execution were not part of this slice; leak scanning remains
disabled.

The following obligations remain on the full migration:

- Complete request-scope ownership for counts, facets, relation helpers and
  pagination, including the distinction between the actual execution request
  and a diagnostic source AST.
- Carry new operation metadata through the separate request/domain-selection
  adapters and subsequent generated delivery.
- Qualify statistical membership preparation outside ordinary filter operands
  wherever the locked compiler admits it; filter-path acceptance alone does
  not close all query-expression locations.
- Capture request scopes through SQL bindings, preserve request-tree privacy
  and deliver the projected tree through logging/telemetry owners.
- Requalify complete query Debug/cache-key contracts and navigation provenance
  enforcement against 8.2.0 while preserving historical 5.0.6 receipts.
- Complete exact Decimal/provider kernels, joined inheritance, metadata/ledger
  allocation, remaining foundations, generation and the M7 handoff gates.

These are unfinished owners, not new exclusions. No complete baseline or stage
acceptance is claimed by this checkpoint.

The subsequent [QueryRequest/SQL provenance checkpoint](query_request_and_sql_provenance.md)
now qualifies the public request envelope, binding capture, selected cache and
native/transaction execution paths, and Context tree/trace privacy delivery.
Its receipts are independent of this earlier Core checkpoint. Complete runtime
helper ownership, non-filter admission, logging/telemetry, complete key/Debug
qualification and the wider migration obligations remain open.
