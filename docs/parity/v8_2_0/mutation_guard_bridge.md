# Explicit runtime mutation guards — current scoped correction

This is a source-qualified extension after `a4e98490ce663bd5a47818fc5c35d67002e34e81`.
It is not a new runtime package, a public 0.2.0 qualification, a renewed 8.2.0
baseline, or an amendment to the historical seven-runtime receipts.

## Observed application failure

The documentation task evaluated/generated the original Order isolation v1.1
model with the public producer, kept its 13 emitted SDK files unchanged, and ran
the original 45 request probes plus cross-Context retained-ID switching against
published C++ 0.2.0. The original result and independent SQLite oracles pass.
A stronger native SQL check exposes one failure: an authorized note update's
provider persisted-result verification reads the Order by ID without the trusted
tenant/buyer predicate. Query RequestPolicy covers the initial query, preparatory
reload and final entity load, but does not enter that provider-internal readback.
The full native application gate remains FAIL 45/46. Its diagnostic was retained;
the SQL assertion was not removed or relaxed.

The SQL layer already implements GuardedMutationRequest, applying its expression
to the write and persisted-result readback. The missing piece is an explicit
Context policy bridge from runtime mutations to that existing lower protocol.
Do not introduce a runtime/Context dependency into SQL or provider code, infer
write authority from a read-policy callback, or disable persisted verification.

## Source implementation

RequestPolicy adds `mutation_guard(memory, user_context, mutation_request)`,
returning `Result<optional<Expr>, RuntimeError>`. Default None retains ordinary
execution. A Context-backed RuntimeDataService reviews this opt-in callback for
each leaf before constructing provider mutation work. A returned expression is
copied into GuardedMutationRequest and dispatched through a capable executor.
Policy denial and an executor without guarded support return typed Policy errors
before mutation work; neither falls back to an unguarded write. The existing
observer, diagnostic redactions, intent, error, cancellation and result-Context
checks remain on the common path. Plain metadata stores without a Context remain
separate low-level services.

The expression belongs to the explicit result domain; the guarded request owns
its copy before asynchronous work continues. Callback review has the existing
arena quiescence protection. `TEAQL_RUNTIME_HAS_MUTATION_GUARD` identifies the
new header API. MutationGuardResult is also declared in the runtime module
surface, but this slice does not qualify a module/BMI build.

This is a per-leaf storage guard, not whole-plan MutationPolicy review, approval,
or a transaction boundary. Applications still define writable fields, trusted
identity, graph admission and transactions. A graph may already have performed
preparatory reads or opened a transaction before leaf review. The precise
pre-I/O guarantee here concerns construction of the leaf mutation, not all I/O
in the containing business request. A read-before-write facade is not a substitute
for the SQL predicate when the write requires an atomic ownership condition.

## Executed scope

The same new current regression compiles with public and corrected source
headers. Public 0.2.0 is RED: the callback is not reviewed. Source is GREEN for
exact trusted predicate/intent dispatch, explicit None/plain execution, typed
policy denial, fail-closed unsupported executors, and preservation of executor
failure. The regression deliberately uses a synthetic failing executor to inspect
the bridge; it does not claim actual SQLite business acceptance.

Nineteen relevant native CTests pass: 17 entries execute current native programs
(new guard, metadata contracts, joined async work and foreign-work cleanup), and
two are Python gate controls. The new five-path regression and all nine joined-async contracts pass
ASan/UBSan (10 native sanitizer CTests), with leak scanning disabled according to the repository's sanitizer policy. The
sanitizer configuration uses the exact public SQLite 3.53.2 header/archive because
the optional local toolchain SQLite directory is absent; that library is not
instrumented, and this regression performs no SQLite operations.

Pinned clang-format 18.1.8 checks 2,237 handwritten C++ files. Module/source path
checks pass as structural/provenance evidence, not semantic module qualification.
Exact initial public RED/source GREEN, source hashes, commands, typed outcomes,
checks and retained failure records are in
[`docs/evidence/2026-12-04-mutation-guard/receipt.json`](../../evidence/2026-12-04-mutation-guard/receipt.json).
The complete clean-source installed Order consumer and source-only guard controls
are still pending at this source checkpoint. Do not promote them from a kernel
regression or from package version labels.

No MIPS, other provider, browser, network exporter, or full baseline qualification
is added. All historical driver bytes, expected results, release markers and
seven explicit compatibility exceptions remain unchanged. Consumers of this
source API must use a matching complete source install; it is not ABI permission
to mix the new headers with the published 0.2.0 runtime archives.


## Follow-up: erased transaction capability

The first clean installed application reached the callback but rejected the two
authorized writes: its transaction is borrowed as DataServiceTransaction, while
the concrete SQLite transaction also implements GuardedMutationExecutor. Static
method detection loses this separate SPI. The bridge now recovers the existing
guarded capability by checked RTTI, matching TransactionHandle::get_as; it does
not advertise guarded support on arbitrary transactions. Missing support still
returns typed Policy failure before leaf mutation work. No plain-write fallback
was added. All common Context/result/observer handling remains unchanged.

The extended regression is RED on the preceding source and GREEN after this
correction. Nine paths include erased guard/none/deny and erased unsupported
executors. Rebuilt relevant native checks (19 CTests) and ASan/UBSan checks (10
CTest entries) pass again, under the same qualification limits stated above.
The exact evidence is [a separate follow-up receipt](../../evidence/2026-12-04-mutation-guard-erasure/receipt.json).
The earlier five-path receipt is unchanged. Full clean installed SQLite business
acceptance remains pending at this source commit; neither kernel receipt is that
acceptance.
