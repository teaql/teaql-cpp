# SQL log Context follow-up from configured samples

The first three current configured-sample comparisons compile and execute, but
fail complete comparison in 15,622 SqlLogContext diagnostic fields. All other
observed schema state, rows, reports/errors, SQL bindings/intent and both outer
trace vectors match. Preserve these failed receipts and their exact source
predecessor; they are not accepted sample parity.

The locked 8.2.0 SQL privacy projection clears the duplicate request trace inside
log provenance after projecting intent. C++ retains that duplicate. Its Context
debug writer also retains the older conditional field layout, omitting absent
telemetry, empty request traces and absent request trees. The standalone entry
debug writer has the same old layout and conditionally omits its empty outer
trace chain. Correct actual runtime behavior before continuing sample emission.

## Changes and ownership

1. Preserve complete hashes and exact preimages for all 497 current production
   owners. Change only SQL privacy projection, SqlLogContext debug rendering and
   the existing entry debug renderer. Keep public types, layer boundaries,
   Context ownership, allocator propagation and safe-reprojection responsibilities.
2. Clear only the duplicate provenance request trace during SQL entry projection.
   Keep the projected outer trace, sanitized request tree, telemetry lineage,
   binding policies and original execution metadata intact.
3. Render all current Context fields in source order, retaining None, Some and
   empty-list distinctions. Reuse this renderer inside the existing SQL entry
   renderer instead of duplicating its field layout.
4. Admit the exact three-owner source transition through a separate immutable
   candidate and source guard. A hash inventory is not semantic acceptance.
   Keep all historical references, gates and original 5.0.6 replay evidence.

## Acceptance

Re-run all six configured models and all 360 inputs, including complete SQL
Context fields; do not normalize away the mismatch. Keep the source model and
expected observations unchanged. Requalify existing SQL diagnostic/privacy,
safe-reprojection, destination-copy and Context lifecycle checks, selecting
native and relevant sanitizer targets. Leak scanning remains disabled. Verify
the changed Context/entry debug behavior and source transition controls under
ordinary and optimized Python, including imported helpers.

Reopen the affected completed runtime qualification while this candidate lacks
evidence. Close that follow-up only after its actual checks pass. Full M6/M7,
remaining sample/configuration/topology and delivery obligations remain open.
