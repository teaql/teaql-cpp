# Runtime E results and typed traversal checkpoint

This qualifies step 3 of `m6_json_expression_plan.md`, following
`m6_expression_runtime_plan.md`. The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_expression_runtime_checkpoint.json`.
It does not qualify current generated adapters, model JSON/naming configuration
or the complete M6/M7 migration. No generator implementation changes occur here.

## Runtime responsibilities

`RuntimeExpression::tryEval()` produces a checked `ExpressionEvaluation<T>`
view of Core `Result<std::optional<T>, NotLoadedDiagnostic>` stored in the
expression Context. Successful NULL remains distinct from NotLoaded. Ordinary
wrappers own no allocator payload and do not keep their Context alive. Result
access checks Context state before storage and validates entity/list source
identities. Scalar results and diagnostics support explicit destination copies;
borrowed entity/list results cannot silently cross domains.

Current factories bind Core ExpressionPath and a validated naming profile.
Typed property, index, first-element and operation traversal retain canonical
identity separately from generated accessor spelling. Missing traversal extends
the attempted path and preserves the first missing node without invoking the
callback. Generic map retains existing metadata. Legacy display strings are not
parsed into structured paths. Foreign path binding and composition are rejected;
destination copies retain their own path, result and profile data.

Throwing current terminals use checked `ExpressionLogicError`, with the locked
human logic-error envelope and the actual terminal call. Its cached rendering
belongs to the Context; after close, diagnostic access fails and noexcept
`what()` returns an expiry message. Explicit UserContext-proxied Global retention
copies the complete diagnostic. NULL unwrap retains distinct scalar, entity and
list messages. Historical factories retain their existing
`ExpressionNotLoadedError` behavior and exact legacy factory signatures.

## Original generated evidence

The unchanged locked Rust 8.2.0 / Generator 4.3.0 pair compiles an actual native
model and observes only public generated constructors, E accessors and terminals.
Twenty-four complete records include 28 structured evaluations and 99 throwing
terminal calls across scalar/entity/list Value, NULL, NotLoaded, loaded/missing
fields, loaded/empty/null/missing lists, first, indexed and out-of-range traversal.
Records retain values, wire diagnostics, human messages and fallback counts.

Native and selected ASan/UBSan compare every field. Five exact method spellings
are adapted only within native call/diagnostic text: `get_rank`, `try_eval`,
`or_if_null`, `or_else_if_null` and `or_default_if_null`. Canonical locations,
break points, preload guidance, returned values and JSON scalar types remain
unchanged. Raw original records remain sealed. No new semantic compatibility
exception or general string normalization is introduced.

The C++ observer uses real, retained generated models and handwritten thin
runtime adapters for this component. It does not hand-edit generated source or
claim that the current generator emits these adapters. A separate native and
sanitizer workflow verifies fallback laziness, callback suppression, terminal
metadata, destination copies, Global retention through the UserContext proxy,
list backing-store changes, entity destruction and actual UserContext deletion.

## Synchronous callback teardown repair

An additional instrumented consumer proves a real pre-existing use-after-free:
`map`, `andThen` and lazy NULL fallback can destroy their own Context while a
Context-owned argument or return value still needs cleanup. All three before
cases report AddressSanitizer failures. The complete two-owner predecessor and
raw diagnostics remain retained.

`ExpressionCallbackScope` now registers an intrusive arena quiescence guard for
the synchronous call. As with the existing Checker rule, a synchronous callback
cannot join its own stack: attempted owner teardown calls `std::terminate`
before destroying active arguments or returning arena blocks. This is an invalid
Cpp Context lifetime operation, not an ordinary business error. Native and fully
instrumented sanitizer child processes verify all three controlled termination
boundaries without sanitizer output. Normal callback exceptions still propagate;
normal results retain their original semantics. No allocation region, shared
ownership, TLS or implicit lifetime extension is introduced.

## Gates and retained limitations

Two rebuilt legacy expression CTests pass. An actual `import teaql_runtime`
consumer instantiates the new result and exception interfaces and verifies
Context deletion checks. Export verification reports 1,752 names across seven
modules. The combined lookup continues to contain only Memory/Async/Core names;
new Runtime names belong solely to its isolated lookup.

The successor gate checks 489 production inputs, exact registration changes and
the measured callback repair predecessor. The prior Core and legacy checkpoints
remain unchanged. Ordinary and optimized Python each exercise direct/imported
helpers: 66 source/registration refusals, 21 shared plus 20 E-specific oracle
refusals per module, and the existing 24 binding refusals. All 716 protected
acceptance inputs remain checked. Pinned clang-format applies/checks 2,101
handwritten C++ files; module path verification establishes provenance/structure.

Initial failed receipts remain separate: the first Rust observer needed an
explicit `Arc<String>` type; Runtime names were initially added to the combined
Core lookup; and an in-flight sanitizer run was invalidated by correcting that
lookup before its final source check. These are not successful qualifications.
Final runs use stable sources, terminal successful compilers and fresh receipts.

All successful disposable compiler outputs are removed after recording compact
commands, source/artifact hashes and results. Failed jobs retain compact
diagnostics and source reproducers. Stable profile builds and generated source
fixtures remain. Leak scanning is disabled. No physical-router, MIPS, external
provider, installed-package or release qualification is claimed here.
