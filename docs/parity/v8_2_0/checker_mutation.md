# Mutation-aware Checker and final values

This M2 slice follows the exact Rust 8.2.0 migration lock. Selected native,
sanitizer and named-module contracts are qualified. The preceding clock/Resolver
checkpoint remains separate;
neither checkpoint establishes complete Save, generator or baseline acceptance.

## Trusted effective intent

The native Save bridge receives an original snapshot, optional dirty-field set
and per-entity dynamic-change state. These are runtime-owned inputs, not an
eligibility flag accepted from model JSON. Effective business changes exclude
framework fields, identity/version and declared managed/custom Context fields.
Known original values distinguish a repeated setter from a real edit. An absent
snapshot cannot establish that unknown business input is unchanged. Dynamic
changes remain eligible independently of native field equality.

Split typed Checkers run Fix for creates or eligible mutations and always run
readonly validation. Existing Checkers retain their combined callback by
default. The adapter reconstructs a local typed view with its own native ledger;
loaded/dirty hints do not attach the caller's mutable ledger to that view.

## Actual final values

Typed materialization can introduce member defaults for omitted fields. The
adapter merges only changed typed values into the retained sparse input. It
also captures this entity's native setter intent before and after callbacks,
including overlays across change-set layers. Only new setter intent is applied:
an unchanged caller ledger value cannot undo a direct typed repair. Exact raw
NULL and incompatible operands remain visible even when native members retain
their previous values.

Required checks and the new final-value model hook inspect that merged payload.
The hook receives canonical model fields, not materialization defaults. Newly
reported model findings with an existing rule/location are deduplicated while
preserving the customer's earlier message. Declaring Checker identity fills
missing/blank rule ownership without replacing a specific nested identity.
Complete model-aware localization remains M5 work.

Managed/custom Context assignments retain their prior presence and values when
checking fails. A successful business repair that cancels all final business
changes also restores automatic assignments, provided an original snapshot
exists and no dynamic mutation remains. Business repairs themselves stay
visible in rejected values; persistence must not continue after rejection.

## Canonical and storage boundaries

Public Checker values use model names. Native typed carriers, graph nodes and
SQL commands use storage properties. Explicit bridges perform the conversion
at those boundaries. Forward aliases, original-value maps and loaded/dirty
lists are validated before any rename. Equal-value alias collisions and
ambiguous metadata fail explicitly without erasing submitted intent. Dynamic
dirty markers remain distinct from native properties.

Successful graph preflight merges finalized changes into canonical ledger
fields. Existing native entries from the retained 5.0.6 generator keep their
spelling when Fix replaces their value, rather than introducing a second alias.
This is a named legacy-carrier boundary; new canonical entries still use model
names, and duplicate submitted aliases fail admission. Provider preparation,
captured ledger commands and ordinary graph commands use the explicit storage
bridge rather than depending on public Checker map vocabulary.
The runtime, data-service, SQL and SQLite-provider layers remain separate.

Each additional typed callback revalidates its checked provider. Metadata is
revalidated after customer code before reading the final descriptor. A provider
destroyed by an earlier callback produces the existing ReferenceError instead
of dispatching through an expired object. Automatic relation values retain the
public or native entry point's vocabulary when a callback throws.

## Evidence and open work

The original unmodified runtime passed 17 integration tests covering final
values, rule ownership and split create/update behavior, plus two effective-
intent unit tests. The source/lock hashes, exact commands and successful removal
of the disposable target are retained in
[checker_mutation_original.json](../../../measurements/migration/2026_11_23_rust_8_2_0/checker_mutation_original.json).
Those Rust results are reference evidence, not C++ differential acceptance.

Fourteen new C++ cases cover native preflight, sparse input, raw setter intent,
ledger isolation, alias collisions, automatic-field restoration, callback expiry,
final-value validation and actual SQLite Save boundaries. The final native
selection passed 73/73; focused ASan/UBSan checks passed 48/48 with leak scanning
disabled. Retained generated create/readback cases pass both the ordinary
Context default and explicit legacy zero intent.

One independent named-module consumer passed split dispatch and final-value
hooks with a Global-owned Checker and the default PMR resource set to null.
Its explicit test selection overrides the module preset's default filter,
which omits migration-only cases.

[Native](../../../measurements/migration/2026_11_23_rust_8_2_0/checker_mutation_native.json),
[sanitizer](../../../measurements/migration/2026_11_23_rust_8_2_0/checker_mutation_sanitize.json)
and [module](../../../measurements/migration/2026_11_23_rust_8_2_0/checker_mutation_modules_native.json)
receipts bind the source, effective compiler commands, binary/log hashes and
case selection. Full formatting apply/check passed for 1,855 files without
changing verified source. Final incremental checks found no pending build work.

The initial broad native selection exposed a retained generated Note insert
missing its required foreign key: Fix had entered a canonical relation name,
but ledger execution had not converted it into a native storage property. Two
additional cases reproduced automatic-relation exception and callback-expiry
failures. The pre-correction hashes and failures are retained in
[checker_mutation_before_corrections.json](../../../measurements/migration/2026_11_23_rust_8_2_0/checker_mutation_before_corrections.json).
These failed runs are diagnostics, not acceptance. The handwritten generated
integration also checks explicitly assigning zero before contextual creation;
the retained generated headers remain unchanged.

The [SQLite observations](../../../measurements/migration/2026_11_23_rust_8_2_0/checker_mutation_save_observations.json)
keep the pre-restoration boundary visible. Repeated and repaired business values retain
their original automatic fields but still finish with version 2 and one Policy
lookup in this candidate. A real edit persists its automatic values; rejected
raw NULL leaves version 1 and reaches neither Policy nor SQLite. These are
local Checker results at that historical checkpoint, not acceptance of the
reference's unchanged-graph path. The subsequent
[restoration slice](save_restoration.md) implements that path separately;
its receipts must not replace these earlier measurements. A live SQL differential
remains open.

Remaining M2 obligations include exact no-op/cancelled-child execution and
version behavior, distinct recovery intent, complete finalized plans before
Policy, graph-wide restoration after rejection or rollback, external transaction
ownership and retry state. M4 must qualify indexed/shared metadata and borrowed
ledger mechanics; M6 must emit the split hooks and generated model constraints.
No generated artifact is edited by this runtime slice.

The subsequent Save work reviews the locked `entity_save/restoration.rs` and
`entity_save/context_undo.rs`: they admit and cancel restored native intent,
recognize an unchanged graph using type-qualified snapshots, and undo staged
automatic Context intent across later failure. Local automatic-field restoration
does not implement those graph-wide responsibilities. SQLite version observations
must remain separate from successful Fix/validation checks.
