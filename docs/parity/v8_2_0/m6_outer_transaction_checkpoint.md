# Generated graph Save inside outer transactions

The eleven native C++ observations match the complete locked Rust 8.2.0
observations produced by Generator 4.3.0. This qualifies the focused outer
transaction integration; M6, M7 and the overall migration remain open.

The unchanged graph model uses the generated runtime's registered executor.
Both ordinary and Send transaction entries execute graph Save through
`TransactionScope::save_audited`. The observer retains complete pending changes,
original versions, scoped results, Context identity, Checker/Fix evidence,
Policy plans, stored rows, audit payloads and retry outcomes.

Covered outcomes include mixed commit, custom Fix, explicit rollback followed
by retry of the retained object, validation failure, Policy denial, stale child,
provider failure, no-op commit and committed audit-delivery failure. Both
transaction entries also cover rollback and retry. No audit is delivered inside
the transaction body. Commit clears pending changes; rollback retains them for
retry. AuditAfterCommit preserves the committed-operation meaning.

All receipts are under
`measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_outer_transaction_original.json` and its worker receipt retain the fresh,
  unchanged original compiler execution and its eleven complete observations.
- `m6_outer_transaction_native_header.json` records successful compilation and
  execution, exact complete comparison, and removal of the owned executable.
- The ordinary and optimized `m6_outer_transaction_oracle_controls` receipts
  each reject 58 corruptions through direct and imported validation helpers.
- `m6_outer_transaction_native.json` preserves the first compiler failure. The
  observer needed the public `<teaql/runtime/transaction.hpp>` template header;
  adding that include resolved the failure without changing runtime behavior.
- The generator Assist source now documents the transaction header, scoped
  execution, retry state, deferred audits and committed-operation errors.
  `m6_outer_transaction_assist_java_tests.log` records 13 passing generator tests.
  Fresh emission initially exposed the Assist casing pass rewriting runtime
  names. The corrected output preserves the transaction and module protocol
  spellings, with 14 passing Java tests including the naming regression.
  `m6_outer_transaction_guidance_transition.json` verifies that only
  `ASSIST.md` changed; every generated implementation file remains identical
  to the native-tested output. No runtime execution is repeated for this
  documentation change.

No runtime production source, dependency or compatibility exception was added
for this integration. This checkpoint has native comparison evidence only;
it does not claim a new sanitizer, module, installed-consumer or device run.
Continue the remaining inherited/configured graphs, Business IDs and delivery
requirements in [the governed graph plan](m6_governed_graph_completion_plan.md).
