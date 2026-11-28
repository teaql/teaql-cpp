# Generated graph Save inside an outer transaction

Continue the governed graph plan with the unchanged `generated_graph_save.xml`
model and locked Generator 4.3.0/Rust 8.2.0. Preserve the existing twelve-case
graph corpus and its observers. Add separate original/C++ observers and a
shared outer-transaction corpus; reusing graph observation helpers must not
change the retained baseline sources.

Use the executor registered by generated runtime assembly, not an unrelated
provider handle. Invoke the public Context ordinary/Send transaction entry and
`TransactionScope::save_audited` for the graph. Reads/writes inside the body must
use that scope; querying the ambient SQLite handle while its transaction owns
the connection could block and would not establish scoped execution.

Observe mixed commit, automatic Fix, explicit outer rollback with same-object
retry, validation/Policy/stale/provider failure, no-op commit, post-commit audit
failure and both ordinary/Send entry points. Retain complete graph changes and
original versions before, inside and after the transaction, saved results,
Context identity, audit count before completion, callback/Policy/Fix evidence,
final rows and retry results. Audit delivery must occur after commit and be
discarded on rollback; the original pending ledger remains retryable until the
enclosing commit. Preserve committed-operation errors separately from rollback.

Keep original and C++ artifacts/inputs distinct. Use a fresh unchanged original
compiler execution for the new observer and exact complete comparisons. Fix a
demonstrated runtime gap before extending generator adapters. Qualify new
admission helpers through ordinary/optimized direct/imported corruption tests.
Native is the default; selected sanitizers are appropriate for transaction
cleanup or retained-ledger changes. No new database dependency or external
service is introduced, and this component does not complete M6/M7.
