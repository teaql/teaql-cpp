# Governed inherited graph Save checkpoint

This follows the [I3 plan](inherited_graph_save_plan.md) and readonly-subtype
foundation. Rust remains fixed at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Complete M3 and M0-M7 remain open.

## Runtime behavior

The typed handwritten fixture delegates Q execution, graph decoding, change
tracking, preflight, Checker/Fix, immutable Policy plans, audited Save,
transactions and authoritative readback to their production owners. It creates
an Academy without inserting a School row manually, then reads and saves both
static views. A real Platform-to-School relation supplies the multi-object graph;
this is separate from the physical tables belonging to one inherited entity.
Retained generated C++ sources are unchanged; generated delivery remains M6.

The selected contracts cover inherited/own edits, no-op parent Save, root
versions, stale child and parent views, complete-loading rejection, deletion,
recovery with/without scalar edits, partial/stale/live recovery rejection, and
pending recovery inside an unloaded list. Parent hints cannot select child
Checkers, Policy identities or mutation/audit identities. Even trusted internal
presentation metadata cannot promote a static parent view's authority.

Checker business repairs are reviewed in their finalized Policy values and
remain retryable after denial, following the original Context-undo contract.
An owned late-write trigger verifies an earlier graph participant already wrote,
then rejects the child. Independent queries prove rollback, no committed audit
is delivered, and the retained graph can be corrected and retried. A second
trigger exercises root-version rollback and retry in the corrected leaf-only
three-table path. Business audit delivery checks SQLite autocommit after commit;
schema event timing is outside that assertion.

Two production owners change. Core SmartList counts `is_marked_as_recover` when
retaining an unloaded list, following original `list.rs`. The SQL inheritance
planner skips ID-only non-root Update parts under the explicitly recorded
[reference correctness exception](inherited_id_only_update_exception.md). Root
version checks, final logical readback, transaction ownership, and the separate
Insert/Delete/Recover responsibilities remain intact.

## Original and candidate evidence

The unchanged original generated inheritance lifecycle and recovery-list tests
pass 2/2. The lifecycle test runs fifteen source-defined cases twice on one
SQLite database, including mixed-graph rollback and retry. A separate public
original observer retains the own-field-only deep-update failure. These are
original execution evidence, not a claim of a shared cross-language graph-Save
corpus or C++ generated delivery.

The first original attempt used the ambient GCC `cc` linker and failed to resolve
`fcntl64` from bundled SQLite. The successful runner explicitly selects the
pinned Clang linker, keeping source and locks unchanged. Both attempts retain
commands/logs and remove their owned outputs. Initial C++ fixture diagnostics
also remain retained: schema events were outside the business-audit post-commit
assertion, required loading validation belongs to generated Checker mechanics,
and Context undo preserves business repairs rather than discarding them.

The initial expanded selection reproduced the missing list recovery and
deep-update error; those failures remain retained. The subsequent qualification
below records the final native and sanitizer results for that source snapshot.
A later shared differential tightened the handwritten model's inherited relation
metadata, explicit runtime hook and typed Checker adapter. The compatibility
bridge can already recover an inherited typed carrier hook, so absence of the
erased hook alone does not prove an ordinary graph path. The original nine
checks do not establish identical source dispatch or recovery governance.
Those obligations require the later shared differential and fresh qualification.

## Remaining scope

Runtime-state subtype Debug, versioned historical diagnostics, module/import and
installed-consumer delivery retain their independent M0/M7 qualification.
Shared/indexed descriptors and ledgers remain M4. Complete generated inheritance
applications and producer qualification remain M6/M7. This checkpoint does not
close the complete M3 responsibility audit or any other unfinished stage exit.

## Qualification and scope

Native and selected ASan/UBSan each pass 38/38 CTest entries. The nine new
graph-Save contracts pass in both profiles. The selection retains all 306
shared SQL-write, 349 metadata/read and 53 typed-view observations through
ordinary and optimized differential/control gates. Original source, Cargo
manifests and locks remain unchanged across 855 hashed reference inputs.
Sanitizer leak scanning is disabled. No MIPS, physical-device, module or
installed-consumer execution is claimed by this slice.

The pinned formatter applies and checks 2,006 handwritten C++ files. Module-path
checks cover seven packages and 165 units for structure/provenance only. Source
replay and imported corruption controls accompany the compact checkpoint JSON.
The two original example attempts and deep-update observer remove 1,268,872,053
disposable file bytes; stable preset outputs and shared caches remain available.

A shared original/C++ governed graph-Save corpus, runtime-state Debug and its
historical routing, import/installed consumers, M4 metadata/ledger allocation,
M6 generated delivery and all other unfinished M0-M7 exits remain required.
These selected contracts do not close complete inheritance, M3 or the goal.
