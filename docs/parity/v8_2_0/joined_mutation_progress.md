# Joined inheritance atomic writes: implementation progress

This is the next step after the selected
[metadata/read checkpoint](joined_inheritance_checkpoint.md), following the
[atomic write contract](joined_inheritance_plan.md#atomic-write-implementation-contract).
Rust remains fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
The complete migration and M3 remain open.

The SQL owner now plans physical mutations from the validated logical hierarchy
and executes them through the existing mutation, transport and transaction
owners. Inserts and scalar edits go to declaring tables. Root versions remain
canonical; hard deletes run leaf-first and retain the final root version check.
Soft deletion touches the root tombstone, and recovery includes declared child
edits while retaining a logical Recover result. The final physical statement
reads back the complete logical joined view.

Transaction ownership is distinct from readback capability. An unowned joined
write, including a guarded write, fails explicitly before that write's SQL.
An ordinary unowned batch retains the reference's statement order: an earlier
ordinary statement can execute before a later joined statement is refused.
Applications require an owning transaction for batch atomicity. The temporary
whole-batch preflight refusal from the preceding checkpoint has been replaced;
its frozen source and earlier evidence remain historical.

Guarded writes put logical authorization and the expected root version into
the first physical statement. A denied first statement returns zero. The last
statement retains the original readback guard; changing its required field
fails readback so the transaction owner can roll back. Physical diagnostics
inherit the complete logical operation's field privacy and intent provenance.
All parts, nested metadata, asynchronous children and results retain explicit
Context ownership.

The initial native build passes. Eleven selected native checks pass: the three
new transactional/guard/recovery checks and eight updated metadata/read checks.
They exercise actual SQLite insertion, root/child changes, complete rollback and
retry, guard denial, changing-guard readback failure, refusal without transaction
ownership, leaf-first stale-root rollback, soft deletion and recovery. These
focused checks do not yet establish exact Rust mutation parity or complete
diagnostic, cancellation and failure behavior.

After formatting, native and selected ASan/UBSan each pass 15/15. The selections
include the three new mutation checks, eight metadata/read contracts and
ordinary/optimized comparison and corruption controls. The retained metadata/read
corpus still matches 349/349. Final sanitizer leak scanning remains disabled.
These results do not requalify the earlier expanded native suite or constitute a
shared original/C++ mutation differential.

The first guarded-kind negative control reproduced premature metadata lookup.
Classification now follows command and hierarchy admission: unsupported guarded
kinds perform no lookup, and a supported kind with a missing entity performs
exactly one. Both profile selections again pass 15/15 after this correction.
Preserve the failed control, exact source inputs and corrected results under
`joined_mutation_guard_precedence_*`.

At that implementation checkpoint, next acceptance work was a shared
locked-original/C++ mutation corpus, explicit
asynchronous cancellation and cleanup controls, relevant regressions and
broader diagnostic/transaction lifetime cases. Record those results separately from the preceding
metadata/read checkpoint's 349 observations and 57 sanitizer checks. Typed
subtype views, inherited graph Save, M4 metadata sharing, M6 generated delivery,
M0/M7 historical routing and the other stage exits remain required.

Initial commands and JUnit evidence are retained as `joined_mutation_native_*`
under `measurements/migration/2026_11_23_rust_8_2_0`. Exact parent preimages are
retained in `joined_mutation_parent_inputs.json`; no new baseline acceptance or
publication is claimed.

The following [shared mutation checkpoint](joined_mutation_checkpoint.md) now
matches 306 original observations. It fixes the first comparison's 33 duplicate
readback-predicate differences, qualifies ordinary/optimized corruption controls
and passes 19/19 selected native, 19/19 ASan/UBSan and five additional rebuilt
native regressions. Original and candidate both honor leaf-only bootstrap.
This supersedes the missing shared-differential evidence above without
relabelling the original implementation checkpoint. Pending asynchronous
cancellation/cleanup, typed subtype views, inherited graph Save and all other
M0-M7 exits remain required.
