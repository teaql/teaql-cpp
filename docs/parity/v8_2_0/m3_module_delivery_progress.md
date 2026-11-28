# M3 module delivery corrections

This continues the [current consumer plan](m3_current_consumer_plan.md), with
the complete M3 and M0–M7 exits still open. The original 5.0.6 module replay
uses its independent immutable source and is not current-runtime acceptance.

## Observed compiler and declaration failures

Three current parallel builds stopped inside pinned Clang 23.1.3 while writing
the SQLite provider BMI. Their stacks name different serialized declarations.
The same source succeeds in the isolated serial provider build and in a
compiler-only probe using separate owned output paths. Changing existing import
consumers from GNU mode to the interfaces' ISO C++20 mode removes unnecessary
variant BMIs, but does not resolve the observed compiler crash. Its cause is
not established by these observations.

The complete serialized build passes the provider compilation and reaches the
actual inherited graph consumer. It then fails because `RuntimeSubtypeIdentity`
is absent from the Core export surface. The header consumer and native corpus
already use that public type and its decoder. This is a real declaration
delivery gap, rather than a reason to change inheritance semantics or bypass
the imported consumer.

The correction adds four existing declarations to their owning facades:

- Core: `RuntimeSubtypeIdentity` and `decode_runtime_subtype`.
- SQL: `physical_entity_descriptors` and `validate_inherited_storage_columns`.

Only public using-declarations change in the two production interfaces. All
function bodies, header declarations, canonical archives and the other 477
production inputs retain the Context checkpoint's hashes. The import graph
and every preceding export remain unchanged.

The catalog audit also reconstructs a separate earlier omission: M1 already
exports `request::clear_rollup_navigation` and
`request::rollup_navigation_membership`, but their catalog and lookup entries
were missing. Repairing those two entries adds no production declaration.
The old four-export transition and its ordinary/optimized controls remain
separate evidence from the repaired catalog's active transition.

## Required qualification

`m3_module_export_transition.py` reconstructs exact predecessor files from the
hash-bound Context checkpoint. It permits only the four new using-declarations,
the two existing navigation catalog entries and their actual import lookups.
Function, import-edge and unrelated production edits are rejected. Both normal
and optimized Python must exercise direct and imported validation controls.

Rebuild the same fourteen current binaries and execute all thirty-five declared
checks after formatting and catalog verification. Keep serial compiler
scheduling explicit in the evidence; these attempts do not establish reliable
parallel current-module compilation. Preserve the failed records, command logs
and compressed compiler reproducers. Generated artifacts, original observations
and the legacy replay's source remain unchanged.

The native 152-check M3, 15-check helper and 152-check M5 receipts predate this
pure export correction. They retain their exact source snapshots. Declaration
delivery must be qualified separately; installed and generated delivery remain
M7 and M6 responsibilities respectively.

## Checker bridge continuation

The four-export build reaches the original graph fixture and finds one further
missing internal protocol declaration: `detail::canonical_field_from_storage`.
The fixture's Checker uses the same existing runtime vocabulary bridge as the
header frontend. Export that existing helper in Runtime's internal namespace;
retain its declaration, implementation, allocation scope and the fixture body.
This adds no application-facing method or local reimplementation.

The independent Checker-bridge transition permits exactly five new facade
using-declarations across three production interfaces, preserving every other
476 production input and all function bodies. It retains the preceding
four-export qualification and its failed build separately. Both Python modes
reject thirty-six direct/imported transition corruptions; invalid CLI inputs
reject before qualification. Formatting and the complete 1,730-entry catalog
and isolated-lookup audit pass. Actual fourteen-binary/thirty-five-check
execution remains pending in its new record.

## Qualified actual execution

The final Checker-bridge build and all **35/35** declared checks pass against
**fourteen actual importing binaries**. The source map preserves all production
function bodies. The separate [M3 runtime exit audit](m3_exit_audit.md) now
reconciles the complete runtime requirements; installed and generated delivery
remain M7 and M6 work. Serial compilation is the qualified current recipe.
