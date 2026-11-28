# Readonly subtype foundation checkpoint

This implements the first four steps of the [typed-view plan](runtime_subtype_plan.md)
under joined inheritance I3. Rust remains locked to
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. The complete migration remains active.

## Responsibility and ownership

Core owns immutable `RuntimeSubtypeIdentity` literals and the default Entity
runtime identity read. C++ literal construction guarantees program lifetime;
stack objects and temporary string views cannot create a tag. Each runtime view
adds one optional pointer, without a row dictionary, copied name, default
allocator or Context cache. Native identity and subtype identity remain distinct.

The shared Core decoder admits missing/actual NULL and exact native/declared
child text. Typed NULL, unknown, ambiguous, case-mismatched and non-text hints
receive the locked source's safe model-named error. The Entity default retains
its separate responsibility: it reads a text dynamic property; generated typed
adapters perform admission first. Retained generated files are unchanged.

Runtime copies the tag with loaded-view data. Explicit destination copies keep
owned rows, ledgers and graphs in their destination Context. Shared-graph
composition and attachment retain the receiver's tag; fresh graph views start
without a tag. Equality compares subtype values in addition to the existing
ledger/dynamic-field rules. Tag installation and reads do not create mutations.

The existing no-op Save decoder restores the root's view-qualified hint before
materializing the returned typed view. The shared generated JSON writer emits
that readonly hint only on expanded paths and removes recovery intent along
with the other mutation markers. Persistence and governance continue to use
static entity identity. Presentation metadata grants no authority.

## Qualification

Original Core and runtime inheritance selections pass 3 + 3 unchanged tests.
The original observer supplies 53 typed observations for Core/runtime carriers,
missing/NULL/native/child hints, invalid values, clones and graph/loaded-view
composition. All 794 archived Rust source files and Cargo.lock remain unchanged;
the disposable original tree and build outputs (468,633,738 bytes) were removed.

Selected native and ASan/UBSan checks each pass 21/21: four new C++ identity,
composition, no-op decoder/presentation and source-deletion contracts; four
ordinary/optimized differential and corruption-control gates; eleven retained
Save-restoration contracts; and the existing runtime-state and automatic audited
Save integrations. All 53 shared observations match exactly. Imported validation
controls reject 20 corruptions in each Python mode. ASan leak scanning is disabled.

The source freeze, complete forward/reverse transition, executable hashes,
profile logs and cleanup receipts are indexed by
`measurements/migration/2026_11_23_rust_8_2_0/runtime_subtype_checkpoint.json`.
Pinned formatting and active module-path checks remain separate structural
checks; they do not qualify module exports or semantic parity.

## Remaining boundaries

The no-op check here exercises the shared decoder, not complete inherited graph
Save. Real SQLite governed parent/child graph Save, Checker/Fix and Policy
selection, committed audit, rollback/retry and stale parent/child views remain
I3 work. Runtime-state Debug output has not yet adopted the new source's
`view_subtype` field; historical diagnostic routing and new debug qualification
remain explicit M0/M7 work. Module export/import and installed-consumer delivery
also require separate qualification. Shared/indexed metadata and ledgers remain
M4, generated adapters remain M6, and all unfinished stage exits remain required.
