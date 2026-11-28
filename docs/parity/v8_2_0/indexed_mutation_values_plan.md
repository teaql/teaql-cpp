# Sparse mutation values and named compatibility

Continue M4 S2 from the immutable symbol checkpoint, following
[the indexed metadata plan](indexed_metadata_plan.md). The completed parent
freeze contains 475 production and 1,043 acceptance inputs. Preserve the complete
M0–M7 objective, Context ownership and every current recovery exception.

## Source contract

The locked `teaql-core/src/mutation.rs` defines `MutationValues`, separate named
and indexed storage, `MutationField`, ordered `NamedEntries`/`FieldEntries`,
consuming field iteration, map/compact-row conversion and mutable compatibility.
Retain all of those responsibilities before binding generated models or ledgers.

Fixed fields use an owning `EntitySymbols` identity and sorted `(FieldSlot,
Value)` pairs; genuinely named extras use their existing ordered map. A named
lookup resolves through the dictionary before extras. Slot reads on a different
indexed layout return absence; writes or rebinding to another layout reject.
Named storage accepts a valid supplied slot by resolving its name. Preserve the
source's invalid-slot error precedence, unknown-name fallback, replacement and
remove outcomes, cloning capacity limits, iterator order, merge behavior and
non-reflexive NaN comparison.

Read-only legacy access materializes one named map lazily without changing the
indexed representation. Every mutation invalidates that cache; cloning resets it.
Mutable legacy access converts to named storage before returning writable map
references/iterators. Do not maintain two independently writable representations.
Raw Debug must expose the actual storage kind, sparse assignments, extras and
cache state, including the source's complete compact/pretty structure.

## C++ adaptation

Keep `MutationValues`, `EntitySnapshot` and `GeneratedValues` distinct. Preserve
existing constructor, allocator, equality, range and map-transfer semantics.
Expose new direct runtime operations through snake_case APIs. A thin callable
`.fields` facade retains existing map-style C++ use and supplies the source's
field-identity view through `.fields()`. Mutable legacy operations and mutable
map conversions deliberately demote indexed storage. Const access preserves it.
Adapt unavoidable language-overload boundaries explicitly, without editing
generated libraries or duplicating runtime behavior.

All mutable storage and nested values use the explicit destination resource.
Context arenas register internal payload destruction before block reclamation;
ordinary value wrappers borrow those payloads and never extend Context lifetime.
Check persistent Context metadata before dereferencing an arena that a deleted
UserContext owned. Wrapper destruction after Context close must not touch freed
payloads or allocators. Internal payloads do not publish extra object identities.
Generic standalone resources retain their ordinary owner-lifetime contract.

Same-domain map consumption retains existing node/payload transfer behavior.
Foreign retention deep-copies before consuming the source. Prepare allocations
before changing an indexed source or writable named transition so failure leaves
its business values available for retry. Fixed identities retain their immutable
program-lifetime dictionary; named identities copy to their explicit destination.
Views are Context borrows and obey ordinary mutation/iterator invalidation.

## Implementation and acceptance

1. Inventory current `.fields` operations and preserve the shared map-shaped
   boundaries. Capture parent preimages before edits. Add the direct storage,
   identity and iteration APIs without changing data-service/provider layering.
2. Observe complete named/indexed operation sequences against unchanged locked
   Rust, including actual Value/CompactRow behavior and exact Debug/cache state.
   Keep reference inputs and candidate sources separate. Include layout mismatch,
   invalid slots, replacement/removal, merge order and consuming field identities.
3. Qualify nested allocation propagation, explicit User-to-Global retention,
   independent copies, cache invalidation, allocation failure and actual User
   deletion. Exercise stale wrappers and relevant ASan/UBSan with leaks off.
   Measure storage/name allocation separately from semantic correctness.
4. Build affected current Core, SQL, runtime and SQLite acceptance. Preserve
   2,208 named-key Debug, 53 typed-view and 108 governed graph observations under
   their explicit exceptions. Execute appropriate current imports/mixed consumers.
5. Preserve historical 5.0.6 observers/corpora/receipts. New raw mutation Debug
   requires historical routing on the unchanged C++ 0.1.0 checkpoint; do not edit
   old expected outputs or relax shared guards. Keep current behavior independent.
6. Verify ordinary/optimized Python positive and corruption controls, both pinned
   formatting commands, source/export/path checks and complete forward/reverse
   source replay. Reuse profile directories and retain compact diagnostics; remove
   owned disposable probes after their compiler/linker/child processes finish.

Ledger/graph symbol admission, descriptor sharing, finalized borrowed consumers,
M6 generation, complete installed/module delivery and every other open migration
exit remain required. A sparse container checkpoint alone does not complete M4
or establish new generated-library acceptance.
