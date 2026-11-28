# Joined mutation suspension, cancellation and cleanup

This follows the [306-observation write checkpoint](joined_mutation_checkpoint.md)
under the [inheritance plan](joined_inheritance_plan.md). Rust remains fixed at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. This is selected C++ lifecycle
qualification; inheritance, M3 and the complete M0-M7 migration remain open.

## Exercised boundaries

The test transport delegates to an actual SQLite transaction and can suspend
before or after its first, middle or last physical write, or its authoritative
readback. This does not replace SQL planning, mutation execution, the SQLite
provider, transaction ownership or schema setup. All setup uses the public
Context schema entry point, and all physical writes use the existing SQL
data-service transaction. Inserts, mixed updates, hard deletion and recovery
exercise three physical tables with mapped columns and leaf-only registration.
Guarded variants cover every supported command kind. Hard deletion reverses the
physical order; gate positions describe execution order rather than model depth.

Seven actions each exercise 52 suspension cases: resume/commit, explicit
operation cancellation, transaction cancellation, Context close, typed transport
failure, transport exception and a throwing diagnostic sink. Four additional
unpolled cases verify lazy construction, foreign-Context rejection, pending
terminal refusal and cancellation before child SQL. Three actual native-lease
cases hold a partially consumed SQLite cursor while a joined mutation and an
independent Context wait for that same connection. Cursor release resumes the
mutation; transaction cancellation or Context close reaps the cursor and waiting
mutation, rolls back and wakes the independent Context.

The nine contracts therefore exercise **371 scenarios**. They verify:

- exactly one terminal cleanup for every child, propagated wake notification
  while pending and detachment before late notification after Context close;
- commit/rollback refusal while the mutation is pending, with the transaction
  still usable after that refusal;
- complete root/child rollback and retryable native connection ownership,
  including an independent Context's previously queued operation;
- every physical table compared independently, so a missing joined row cannot
  hide a partially persisted ancestor or orphan;
- one ordered failure/cancellation journal, successful metadata returned through
  the result, typed SQL/provider errors and preserved exception behavior;
- explicit Global copies of diagnostics, intent, trace and complete logical
  privacy canaries surviving UserContext close;
- zero live Context blocks/objects, no busy native SQLite statement, restored
  autocommit, and cleanup before registered objects are destroyed.

The late-notification thread only signals the Global-owned native wake source
after teardown and is joined before its owner is destroyed. The test does not
claim GPU cleanup or a background SQLite scheduler. Native SQLite lease waiting
and busy statements are exercised separately from the controllable transport.

## Negative control and source ownership

The first eight native contracts passed. Verification was then strengthened
from joined results to independent complete physical-table snapshots. A test-only
negative transport deliberately committed when asked to roll back. The native
build succeeded and the cancellation test failed on an orphan parent row, with
CTest exit code 8. The correct source was restored after compiler and test
completion. Its exact source, the broken fixture digest, logs and failure are
retained under `joined_mutation_async_rollback_negative*` and
`joined_mutation_async_control_sources.json`.

No production source change was required by these controls. The existing
`MutationTreeOperation`, `ObservedSqlCall`, `StatementDiagnostic`, `FailureJournal`
and transaction/provider quiescence owners satisfy the selected cases. The locked
Rust `diagnostic_execution.rs` remains the source for cancellation/exception
outcomes and fallback journal order. These C++ arena-close scenarios are not
additional shared Rust/C++ observation cases; the prior 306 and 349 corpora keep
their original meanings and source bindings.

## Qualification and retention

Exact commands, final profile outcomes, source/binary hashes, the negative
control, source transition and cleanup sizes are retained in the
[checkpoint record](../../../measurements/migration/2026_11_23_rust_8_2_0/joined_mutation_async_checkpoint.json).
The selected final inheritance test registration includes nine new lifecycle
contracts and the retained nineteen metadata/read/write and Python gates. The
sanitizer preset disables final leak scanning. The earlier five native
regressions remain evidence at their separate write checkpoint; they are not
relabeled as newly executed here.

Each lifecycle executable creates an owned temporary directory before writing
fixture logs, joins all notification threads and destroys all fixture Contexts,
then verifies directory removal and reports its removed byte count. Failure
unwinding retains RAII cleanup. The owned source replay is removed after its
forward/reverse hashes are checked. Stable native/sanitizer preset outputs are
retained; no shared cache is cleaned and no disposable Rust target is created.

## Qualification boundaries

The deliberately broken test transport substitutes COMMIT for ROLLBACK. The
negative control compiles and fails the cancellation contract at the independent
physical-table comparison, detecting an orphan root row that a joined query
could hide. The correct fixture source is restored before qualification; this
is a test-transport control, not a production rollback defect.

The initial native selection passed 28/28, but ASan reported seven use-after-free
failures. The test kept an owning stack `MutationRequest` until after explicit
Context close. `GuardedMutationRequest` copies a borrowed request even when its
caller supplies `std::move`; the original container still needs destruction
before its allocator closes. Request construction now has its own bounded stack
scope. The corrected focused sanitizer selection passes 9/9. Retain the failed
source, full diagnostics and corrected evidence; an ordinary pass alone did not
establish lifetime correctness. Production source remains unchanged.

The source responsibilities compared here are mutation execution and the
`StatementDiagnostic`/`FailureJournal` success, failure and future-drop contracts
in the locked Rust SQL sources. C++ Context close and explicit cancellation are
ownership adaptations. These 371 cases are C++ lifecycle acceptance, not a new
shared Rust/C++ cancellation oracle. The retained 306 write observations and
349 metadata/read observations keep their independent source-bound comparisons.

The corrected complete inheritance selection passes **28/28 native** and
**28/28 ASan/UBSan**. Both include the nine lifecycle contracts and the retained
ordinary/optimized comparisons and corruption controls. Final leak scanning
remains disabled. Formatting applies and checks all 2,001 handwritten C++ files;
the module-path check verifies structure/provenance rather than new import or
installed-consumer acceptance. Read the compact
[checkpoint record](../../../measurements/migration/2026_11_23_rust_8_2_0/joined_mutation_async_checkpoint.json)
for exact source transitions, commands, binaries and artifacts.

Each final profile removes 1,506,260 bytes of task-owned fixture logs across its
nine owned temporary directories. The seven initial sanitizer aborts bypassed
RAII cleanup. Their exact directories contained only the two known fixture log
files; both logs were retained in compressed form before removing 483,140 bytes
of aborted outputs. Preserve the cleanup ledger and failed source alongside the
passing result. No shared cache or other session's output is removed.

## Next responsibilities

Continue I3 with Core `RuntimeSubtypeIdentity`, the runtime's per-view readonly
subtype identity and graph-local `_type_` provenance. Qualify typed inherited
views and governed graph Save, including canonical versions, Policy/audit
ordering and rollback/retry. Shared metadata/indexed ledgers remain M4 and
generated delivery remains M6. Historical observer routing, independent module
and installed-consumer delivery and every other unfinished stage exit retain
their original scope. No new MIPS, physical-device or publication claim follows
from this selected checkpoint.
