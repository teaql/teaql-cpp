# Rust 8.2.0 defect reports and migration decisions

Current disposition (2026-11-29): the user explicitly chose correct C++ behavior. D1 and D2 are accepted as the two bounded exceptions in [the decision receipt](accepted_inherited_exceptions.json). The [final handoff](final_baseline_handoff.md) completes D7. Earlier pending statements below retain their pre-decision checkpoint meaning; original observations remain unchanged.

Both defects were submitted to `teaql/teaql-rs` at the user's explicit request.
The reports use English and retain the exact runtime and generator commits in
`migration_targets.lock.json`: Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`, Generator 4.3.0 at
`2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`. Neither report claims execution
against Rust 8.3.0.

| Decision | Published report | Executed difference | Current disposition |
| --- | --- | --- | --- |
| D1 | [teaql-rs#348](https://github.com/teaql/teaql-rs/issues/348) | Generated inherited constructors bypass metadata family resolution and allocate Academy IDs in a separate counter. Tiny/seed-0 fails on `school_data.id` after 20 base rows. C++ uses the common School namespace; a separately configured original adapter matches all 132 inputs and 206 calls. | Awaiting the explicit semantic choice required by the migration plan. No exception is accepted by issue publication. |
| D2 | [teaql-rs#349](https://github.com/teaql/teaql-rs/issues/349) | In two explicitly prepared graph cases, the database commits and returns `AuditAfterCommit`, but the armed `ContextUndo` guard recreates the new child's `created_by` and `stamp` pending changes. C++ keeps those committed changes cleared; all other observations agree. | Awaiting the explicit semantic choice required by the migration plan. The exact prepared path and unchanged original observations remain retained. |

The local [D1 report](../../issues/rust_8_2_0_inherited_sample_ids.md) and
[D2 report](../../issues/rust_8_2_0_committed_audit_context_undo.md) embed their
models, unchanged executed Rust observers, selected inputs, actual results,
source analysis and regression criteria. The
[submission receipt](../../issues/rust_8_2_0_submission.json) records the URLs,
labels and body hashes. Readback confirms both published bodies match the
local files. Both issues were open without maintainer comments at the tracking
check; future upstream changes do not alter the locked reference automatically.

## Safe continuation and remaining handoff

The [readiness receipt](continuation_readiness_receipt.json) compares the actual
current worktree to the successful final importing execution: all 497 production
owners, 716 protected acceptance inputs and 11,509 project inputs match. It
also verifies the final catalog and evidence-handoff receipt bindings. No
compiler, test suite or sanitizer was rerun for these documentation changes.

The current status now includes the completed D5 integration and D6 portable
evidence results. Earlier execution receipts, failures, source checkpoints and
snapshots keep their original bytes. The frozen dated evidence directory is
unchanged; new tracking and handoff documents remain outside it.

After the semantic choices arrive, record their exact scope and evidence before
applying the prepared D7 lock/status transition. Until then, both active locks
remain `implementation_in_progress`, M6/M7 remain open, and the C++ 0.2.0
source/package candidate remains unpublished. Reporting upstream defects does
not authorize a release, a different source baseline or a change to C++ behavior.
