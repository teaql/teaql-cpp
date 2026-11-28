# Runtime query publication integration

This component connects the qualified Context-owned publication kernel to the
runtime EntityQuery facade. It is part of M6; it does not complete M6 or M7.
The locked Rust 8.2.0 and Generator 4.3.0 sources remain the reference.

## Contract and implementation

Successful runtime modifiers publish the complete base selection. Nested
modifiers inside an explicit publication scope commit together, including final
provenance metadata. Generated multi-step adapters still need that scope. A
throwing adapter or allocation failure preserves the last
published selection. The local C++ builder retains its existing basic exception
guarantee; a failed mutation is not an automatic rollback of its local payload.
Publication scopes contain checked reference IDs and do not own Context memory.
Nesting belongs to the executing Context identity. If an adapter closes its
original Context while unwinding, it preserves the original exception without
accessing reclaimed data. An explicit Global rebind starts a new nesting scope
and can publish later successful changes.

Ordinary copies detach publication identity and freeze their resolved targets.
Explicit User/Global copies deep-copy that frozen state into the selected
destination. Moves and rvalue return-marker/purpose adaptation transfer the
existing identity. Raw Core/options getters retain their source boundary;
selection and consuming conversion resolve live links.

Runtime roll-up binding stages the graph change and complete replacement query
payload before committing either. It returns the moved parent request while
retaining the source's live link. Generated adapters must supply declared
relation, storage, target type and native method metadata; they must delegate
resolution to the runtime. Cross-Context and mixed-domain composition require
the established explicit copy/rebinding operations.

Every execution entry freezes the resolved query and complete options before
returning asynchronous work. Resolution errors remain Graph results and precede
provider lookup and generated observation. List, one, count, exists, page, rows
and stream entries share that boundary. Later parent mutations are visible to
the next execution, not to work already returned.

## Executed qualification

The maintained peer exercises the same ten complete original public selection
observations through the runtime facade. It supplies authentic reference method
metadata directly; this is not generated C++ method acceptance. The lifecycle
workflow checks copy/move behavior, failed publication, all execution error
boundaries, explicit Global rebinding and actual SQLite snapshot execution.
All ten records match byte for byte. The lifecycle/SQLite workflow passes native
and selected ASan/UBSan with leak scanning disabled. It also forces real upstream
allocation failures after arena block reuse and checks atomic binding refusal.
Eight affected native CTests pass. The preceding twenty complete request-state
observations, their declared native method correspondences, the previous SQLite
workflow and the kernel workflow also pass against the new source state.
Exact production hashes and receipts are retained in
`measurements/migration/2026_11_23_rust_8_2_0/m6_publication_facade_checkpoint.json`.
Earlier failed attempts remain failed evidence.

Only four existing production files change. The sealed predecessor preserves
all 483 preceding inputs and full compressed preimages of those four files.
The successor source guard admits the exact reviewed replacements and retains
all unrelated source and CMake obligations. This source admission does not by
itself establish semantic acceptance.

## Remaining work

Qualify execution-triggered parent publication separately. The original
`into_inner_with_trace` validates the comment, adds purpose lineage and publishes
the parent before its own roll-up resolution. The ten selection observations
do not exercise that execution path; retaining a moved purpose wrapper alone
does not prove the complete publication/provenance contract.

Then migrate generated roll-up methods to return typed parent requests and
wrap multi-step generated modifiers in a publication scope. Regenerate through
the independent producer and verify its native operation spelling explicitly.
Actual generated SQLite workflows, current Assist, named-module and installed
consumers, and the complete M6/M7 handoff remain required by the
[runtime adapter plan](m6_runtime_adapter_plan.md).
