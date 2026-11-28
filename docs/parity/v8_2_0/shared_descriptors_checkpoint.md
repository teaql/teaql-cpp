# Shared descriptor implementation and qualification

This continues M4 S4 from the generated identity/ledger checkpoint. Follow the
[implementation contract](shared_descriptors_plan.md). Full M4 and the complete
M0–M7 migration remain open; qualification totals are recorded separately from
the implemented source.

## Authoritative representation

`EntityDescriptor` is a Context-bound handle to distinct `EntityDescriptorData`.
Readonly same-resource clones share the entire payload. Builders detach on
write; an explicit foreign-resource copy owns independent nested strings,
containers and parent handles in its destination. Handle counters control
copy-on-write, never Context lifetime. Context cells have registered private
arena cleanup without additional object IDs. Standalone explicit PMR resources
retain RAII cleanup; immutable handle counts support independent reader threads.

The public member compatibility facades delegate to that one representation.
`read()` exposes a const data borrow. A writable string, property, iterator or
whole-data reference marks an exposed payload: later copies isolate it, so a
retained old reference cannot modify another descriptor. `freeze()` publishes a
fresh immutable snapshot when needed. Concrete template/optional boundaries use
explicit readonly adapters. Generated source is unchanged.

Const metadata propagates const to its joined parent. Mutable parent access
isolates both the child payload and the parent handle. Physical storage
projections preserve identity/local fields, clear joined storage and subtype
hints, and leave the logical descriptor unchanged. Raw Debug now renders the
complete 8.2.0 shared-data structure, symbols, property/context metadata, parent
and direct child hints.

## Trusted Context delivery

`UserContext::entity_descriptor<T>()` caches an immutable prototype per type in
that explicit User lifetime. It supports Context-aware metadata factories and
the retained resource-only SPI, retries failed construction, and guards recursive
construction. A factory can use trusted Context capabilities; request data cannot
replace it. There is no process-static cache of Context data.

Existing `EntityQuery` construction and typed relation filters use this capability.
Readonly query setup keeps the shared payload; operation-specific changes detach.
Registered metadata publishes immutable snapshots. Existing builder/direct-member
syntax and the retained generated consumers remain subject to actual compilation
and execution checks, rather than a disconnected shared-metadata demonstration.

The warmed allocation case retains the original Rust probe's entity/table and
two-field inputs. One thousand Context factory reads, handle clones and property
lookups allocate no C++ heap storage or managed IDs. This bounded result does
not claim allocation-free legacy writable aliases, cold factories, foreign copies
or metadata modifications. C++ caches are scoped per User rather than extending
User lifetime through Rust-style process-static payload ownership.

## Evidence and remaining acceptance

The unchanged locked Rust `shared_metadata_allocations.rs` and
`inheritance_metadata.rs` execute four original tests. Independent complete
core/macros/runtime crate runs also produce 67 shared operation sequences with
281 steps, including exact compact/pretty diagnostics, errors, storage-identity
matrices, inheritance roots and writable-field sets. Native and imported-module
observations match those receipts without normalization.

Dedicated C++ tests cover pre-clone mutable aliases, direct member changes,
parent isolation, failed-detach retry, standalone cleanup, concurrent readonly
clones, actual User deletion and explicit Global retention. Context factory tests
also cover parent-prototype reuse, customized copies, failure retry and separate
User caches. The retained metadata API unit remains current and passes.

Ordinary and optimized imported controls reject malformed input corpora, changed
diagnostics, roots/lookups/names, false sharing identities, Boolean/integer matrix
substitution, altered errors and changed original receipts. Public compile checks
exercise real legacy boundaries and reject implicit ownership copies, mutable
access through const payloads/parents and escaped compatibility facades.

Selected complete current profile closures, mixed consumers, memory-safety checks,
retained ledger/graph evidence and exact source-transition qualification must all
be recorded before closing this checkpoint. Preserve every original historical
expected output and receipt owner. Broader historical diagnostic routing, S5
finalized borrowed consumers, M6 generated delivery, complete installed/module
delivery and all unfinished M0–M7 exits remain separate obligations. No MIPS,
physical-device execution, release or complete-baseline acceptance is claimed.

Selected closures passed 129/129 native, 22/22 imported-module/mixed checks and
58/58 ASan/UBSan checks with leak scanning disabled. Public compiler admission
passed two positive and seven negative cases per Python mode. Imported controls
reject seven malformed corpus/JSON inputs, twelve observation corruptions and
four modified original receipts. Complete module lookup compilation was refreshed
for the two added public data/inheritance types while retaining the preceding
execution receipts in compact archives. Source reconstruction and closing hashes
are recorded in the sibling measurement checkpoint and seal; they do not qualify
any still-open migration exit.
