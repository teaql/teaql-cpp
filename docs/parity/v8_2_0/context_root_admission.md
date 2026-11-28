# Model-owned Context-root admission

This is an implementation slice of the active Rust 8.2.0 migration. It follows
the locked `entity_save/context_roots.rs`, relevant graph identity visitors in
`entity_runtime.rs`, the property metadata contract and ledger-key conversion.
It does not establish complete M1, recovery, generator or release acceptance.

## Responsibilities

`PropertyDescriptor::context_root_entity` identifies the business root that owns
a modeled field. The `context_root` builder rejects empty targets and existing
identity/version roles; explicit destination copies retain owned target text.
This business-root identity is separate from Global/User memory lifetimes,
allocation reference IDs and application authorization policy.

The runtime validates original and requested ownership before customizable
Fix/Checker logic. A requested owner cannot replace a missing original field or
launder a document loaded under another root. Root identifiers accept unsigned
integers and nonnegative signed integers, without coercing strings, Decimal,
floating values, Boolean or typed SQL null. A CREATE may leave ownership absent,
untyped null or zero for a later contextual Fix; validation does not fill it.

Missing/incompatible active roots and mismatched ownership produce structured
findings with declaring model and canonical field locations. Missing original
ownership requires authoritative loading. Findings omit input/system values.
Deletes still require ownership admission; untouched references do not require
full loading. The entire intended graph is admitted before any parent Fix runs.

Pending scalar/dynamic mutations, deletions and new objects are also inspected
when absent from the materialized graph. New-then-deleted objects are omitted.
Loaded snapshots take precedence over graph-node snapshots. Validation leaves
the request graph and mutation ledger unchanged.

## Selected graph paths and allocation

Typed relation values retain a lazy identity visitor. Ordinary entity-table
payloads keep their separate representation. No path collection is built during
ordinary relation installation or reading. The runtime indexes selected edges
when needed, orders relation names deterministically and traverses breadth first
to retain stable shortest paths. Visited coordinates include entity, ID and JSON
view, so equal IDs in distinct views remain distinct. Generic untyped relation
payloads do not acquire typed identity semantics.

Error locations follow the actual selected graph when mutation hydration has a
shorter modeled shortcut. Materialized selected-error paths retain the caller's
base location. Original snapshot checks remain authoritative even when a node
offers a different snapshot. Explicit Global copies retain independent graph
payloads and their visitors after the source UserContext is destroyed.

Visitors borrow typed entity/runtime state synchronously. A quiescence guard
prevents a callback from closing its own allocation domain while traversal is
using it. The focused process-isolated probe expects the established terminate
contract and reaps only its own child. Context ownership is not extended.

The ledger conversion helpers preserve canonical relation names and physical
storage properties as distinct identities. They reject ambiguous/unknown fields,
non-writable relationships and duplicate aliases even when values are equal.
They currently support this admission boundary; migration of the broader ledger
and generated adapters remains separate work.

## Executed evidence and remaining work

The [measurement directory](../../../measurements/migration/2026_11_23_rust_8_2_0/)
retains original-source commands and candidate checks. Original Context-root
tests passed 16/16 at the exact reference. An additional entity-runtime selector
matched zero tests and is explicitly excluded from acceptance evidence.
The current candidate passed 39 focused native tests, including preceding
foundation and affected existing regressions, and 14 targeted ASan/UBSan tests
with leak scanning disabled. Formatting passed for 1,829 handwritten C++ files.
Module-path verification passed for seven packages and 128 source units; its
retained provenance inventory is not new semantic acceptance.

The actual SQLite fixture uses the public audited entity-save path, the shared
runtime and the real provider. Three invalid ownership/loading cases reach zero
Fix calls, customer Policy lookups and physical SQL statements. Their rows,
versions and owners remain unchanged. A matching case performs a real update
with an optimistic version increment. Runtime and existing save/query regressions
are qualified in the candidate receipts rather than inferred from that fixture.

Recovery intent/state and its final graph/persistence integration remain M2
work. Complete vocabulary bridging, post-Fix/version validation, new JSON/Binary
contracts, generated contextual metadata/Fix delivery and later migration stages
remain open. Historical 5.0.6 evidence is preserved at its own checkpoint.

The subsequent [Binary slice](binary_value_sqlite.md) implements and separately
qualifies core Binary values, declared JSON admission, SQLite storage and
diagnostic protection. The counts above describe this Context-root checkpoint;
they are not relabeled as results for those later changes.
