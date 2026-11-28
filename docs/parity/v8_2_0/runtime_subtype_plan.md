# Readonly runtime subtype implementation

This is the first typed-view slice of step 4 in
[joined inheritance](joined_inheritance_plan.md). It follows the qualified
joined-write asynchronous checkpoint and does not close I3, M3 or M0-M7.

## Source responsibilities

The locked 8.2.0 Core `entity.rs` owns `RuntimeSubtypeIdentity` and the default
`Entity::runtime_type`. The macro `derive_impl.rs` admits `_type_` before row
validation and provides runtime-carrier overrides and presentation output.
Runtime `entity_runtime.rs` owns the optional view tag, copy/equality and graph
composition. `entity_save.rs::decode_unchanged_ledger_entity` restores that tag
before decoding a no-op Save result. These remain separate responsibilities.

## Implementation order

1. Add immutable program-lifetime identity literals and one pointer per runtime
   view. The literal factory prevents a stack identity or temporary string from
   becoming a dangling runtime tag. It owns no Context data or mutable cache.
2. Provide a shared decoder admission helper for thin model adapters. Missing
   or actual NULL has no tag. Exact native/declared-child text is admitted;
   typed NULL, unknown/ambiguous names and every non-text value receive the
   source's safe model-named error without echoing input. The Entity default
   separately reads a text dynamic property without revalidating it.
3. Preserve tags on explicit destination copies, loaded-view replacement and
   attachment. Shared-graph composition keeps the receiver's tag; fresh graph
   views have no tag. Equality includes identity values. No tag operation
   allocates a ledger or creates a business change. Context methods still check
   the live allocation domain.
4. Restore the root's view-qualified tag only in the existing no-op Save
   decoder, before typed materialization. Persistence keys and governance keep
   using the static entity identity. Presentation includes the admitted hint;
   mutation values exclude it. Retained generated artifacts are not edited.
5. Qualify unchanged original Core/runtime inheritance tests and shared typed
   observations, including literal sharing, exact failure order, NULL variants,
   copies, graph attachment and no-op decoding. Add native and sanitizer lifetime
   controls and corruption controls under ordinary and optimized Python.

## Remaining acceptance

Generated-library delivery is M6. Complete inherited graph Save still needs the
original `examples/inheritance-save` behavior: real joined SQLite writes,
parent/child views, partial-load rejection, Checker/Fix, whole-plan Policy,
post-commit audit, stale versions, deletion/recovery and rollback/retry. The
direct SQL-executor corpus is not evidence for those governed graph operations.
Internal derived-Debug output and its historical observer routing must be
versioned separately; the first identity slice does not relabel 5.0.6 receipts.
