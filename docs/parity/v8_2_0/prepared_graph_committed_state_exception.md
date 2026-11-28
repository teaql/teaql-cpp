# Prepared graph committed-state exception

Accepted by explicit user instruction on 2026-11-29 for the exact Rust 8.2.0 / Generator 4.3.0 commits in `migration_targets.lock.json`.

C++ keeps committed changes cleared when audit delivery returns AuditAfterCommit. The locked Rust outer ContextUndo remains armed after the inner Save commits and clears the ledger; its destructor recreates the explicitly prepared new PriorityEntry child fields created_by=CREATED and stamp=initial. C++ preserves the correct empty pending ledger.

The exception allows only the after field in en/audit and fr/audit of the complete 28-case prepared corpus. Exactly 26 cases remain identical. Every other field in both affected cases remains identical, including committed database rows, typed errors, all four audit attempts, SQL, Policy and Fix evidence. Exact values and original/candidate hashes are recorded in the decision receipt. Genuine pre-commit rejection/rollback undo and unrelated pending work retain their existing behavior. The raw unprepared 28-case corpus remains separate.

Upstream report: [teaql-rs#349](https://github.com/teaql/teaql-rs/issues/349). The [component report](m6_generated_inherited_graph_report.md) retains the original failed strict comparison.

The [accepted disposition and evidence receipt](accepted_inherited_exceptions.json) verifies the frozen evidence identities. This decision preserves existing C++ implementation; it does not rewrite original observations or publish a release.
