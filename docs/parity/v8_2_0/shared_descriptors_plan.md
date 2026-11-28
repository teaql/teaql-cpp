# Context-owned shared descriptors

Continue M4 S4 from `indexed_ledger_source_freeze.json`: 477 production and
1,143 acceptance inputs. The complete M0–M7 objective and the approved Fix,
recovery and other compatibility exceptions remain active.

## Canonical representation

Implement the locked source's `EntityDescriptor` handle and distinct
`EntityDescriptorData`. One immutable payload contains the canonical name,
optional symbols, physical table/service, properties, relations, audit metadata,
joined parent and direct subtype hints. Equal contents and shared storage identity
are separate observations. Keep ordinary descriptors, physical storage descriptors
and field/relation stores as distinct responsibilities.

A same-resource handle clone shares that payload without allocation. Mutation
detaches before publication when another handle observes it. A foreign-resource
copy deep-copies all owned data into the explicit destination. Context payloads
are registered private arena objects; counters decide copy-on-write only and
never own or extend a Context. Scope checks inspect Global-owned state before
touching reclaimed User storage. Standalone PMR resources retain ordinary RAII
cleanup and their explicit owner-lifetime contract.

## C++ compatibility and writable aliases

Preserve common public member syntax through thin member facades that delegate
to the single authoritative payload. New runtime implementation uses explicit
`read()` and controlled mutation to avoid accidental mutable materialization.
Template deduction and concrete-container boundaries may need explicit adapters,
as with the qualified `MutationValues` compatibility facade. Do not hand-edit
generated source to accommodate the change.

C++ allows a writable reference/iterator to outlive a later handle clone. Mark
payloads whose mutable aliases have escaped; subsequent clones copy those
payloads rather than sharing writable state. Builders that return only the
descriptor handle need no such exposure. Publishing an immutable snapshot
detaches an exposed payload once; warmed immutable snapshots then share normally.
This conservative legacy boundary is required because C++ cannot enforce Rust's
borrow exclusivity. Qualify it explicitly rather than claiming every legacy
access or clone allocates nothing. A const view must not expose a mutable joined
parent through `unique_ptr`'s non-propagating const access.

## Runtime integration and acceptance

Preserve metadata registration/name/model-slot behavior and Scope ownership.
Registered model contents and query/aggregation/relationship descriptor copies
must use canonical shared handles, not an additional disconnected metadata API.
Qualify warmed generated-descriptor delivery through trusted Context-owned
capabilities; no function-static or process-global cache may own Context data.
Preserve the old generated consumers while runtime mechanics are qualified.
Generator changes remain M6.

Match complete locked 8.2.0 descriptor/property/relation/inheritance diagnostics,
including symbols and joined storage. Execute the unchanged original
`shared_metadata_allocations.rs` and `inheritance_metadata.rs`, and shared literal
operation sequences against actual core/macros/runtime crates. Cover mutation
isolation, all builder and direct-field paths, retained mutable aliases, failure
atomicity, parent/child isolation, canonical versus quoted names, subtype hints,
empty/foreign metadata, actual User deletion and explicit Global retention.

Use relevant native tests first, imported and mixed module consumers for the
changed interface, and ASan/UBSan for ownership (leaks off). Requalify prior
dictionary/value/ledger and governed graph observations with their existing
exceptions. Preserve historical expected outputs and route changed diagnostic
families through their own qualified historical evidence.

Capture preimages before each existing-source edit. Bind exact source/commands,
binary hashes and observations; require ordinary/optimized imported corruption
controls. Run both pinned formatting commands and path/export checks. Freeze and
replay the complete transition, remove only consumed task-owned temporary output,
and record remaining S4/S5/M6/M7 obligations honestly.
