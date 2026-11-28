# HTTP core capability checkpoint

This function-level M5 checkpoint follows the first four steps of the
[optional-capabilities plan](optional_capabilities_plan.md) at the locked Rust
8.2.0 / Generator 4.3.0 references. Object storage, complete M5 and the full
M0-M7 migration remain open.

## Implemented responsibilities

`HttpCall`, `HttpResponse`, the method/intent/retry kinds and the ten value-free
failure codes preserve the source's validation, getters, clone/equality and
masked Debug responsibilities. Call data includes allocator-aware headers,
byte bodies and an immutable initiating-request lineage snapshot. Diagnostic
business projections remove control characters and omit identities, profile
names, paths, headers and bodies. UTF-8 and JSON reads fail explicitly; generic
JSON keeps its ordinary duplicate-key behavior.

Core validation checks profile syntax, nonblank path/intent, method/body rules,
safe headers and content-type controls. The transport owns destination/profile
policy, path authorization, connection pools, limits and retries. The core
retains the source's nonblank path check rather than claiming URL authorization.
No HTTP client, URL library, scheduler or network SDK is added.

Trusted UserContext installation and lookup return checked service borrows.
Unconfigured lookup returns `ProfileNotConfigured`. The provider receives the
complete initiating UserContext. Its cancellation override remains virtual.
The default adapter is lazy, forwards polling context, preserves typed errors,
rejects foreign operation domains and closes provider work before completion.

`HttpCancellation` copies share one registered cancellation identity without
owning its Context. An intrusive waiter list wakes multiple pending calls and
wait futures. Cancellation wins when already ready at the beginning of a poll;
a provider that first cancels during its own ready poll retains that result.
Dropping one call does not cancel the shared token. Global tokens can lend to
their Users, while unrelated/shorter-lived bindings are rejected.

An explicit `native_signal()` is a non-owning native borrow, following the
existing WakeSignal contract. Native users must finish before Context close.
Quiescence detaches waiters and joins provider work before resources and blocks
are destroyed. Managed call/response objects live in their Context; ordinary
arena-backed value temporaries must be destroyed before Context close. Use
`user_context.make<T>()` when the Context must control object destruction.
Explicit destination copies retain independent data. Checked cancellation and
resource borrows never extend Context lifetime.

## Evidence

The shared 180-case public corpus covers call factories, all methods and intent/
retry kinds, profile/header/body/control boundaries, parent lineage, response
status/attempts, opaque bytes, UTF-8/JSON and nesting limits. Public Context and
default-cancellation cases include unconfigured services, unpolled/Pending
drop, pre-cancel, simultaneous readiness, multiple calls and all failure codes.
Initial and final C++ implementations match all 180 original observations.

Four unchanged original `http::tests` pass separately. Both original runs use
owned copies of the exact source and preserve all 794 original Rust production/
test files and Cargo.lock. The public probe adds only its example and manifest
entry; unit tests do not patch production or test source.

Native and ASan/UBSan each pass 90/90 focused CTest entries using 29 executables,
including twenty pure Python control entries and four C++ HTTP families. Native
checks additionally cover actual worker wake/join, host-memory lifetime,
Context deletion, expired token borrows, cross-domain rejection, explicit
destination copies, checked service replacement and virtual override dispatch.
Existing generated/physical observation, actual-file routing and SQLite
transaction/cursor regressions remain in the selection.

Python controls reject sixteen corrupt corpora, forty receipts and fourteen
protocol results directly and after import, including incomplete case lists,
nonfinite values and Boolean/integer confusion. Six CLI preflight failures
cannot execute a candidate. Original-unit log validation has separate imported
corruption checks. Ordinary and optimized Python both pass.

## Retained preparation failures

The first public collection incorrectly treated the valid Unicode line separator
as a record separator. Protocol parsing now uses actual LF boundaries and has a
Unicode regression. The first original-unit collector rejected a supported-SDK
startup notice interleaved into the successful test line. It now recognizes
that exact excluded notice while retaining raw logs and requiring all four test
names and the successful summary.

The initial native and sanitizer selections each passed 89/90. A new C++ test
passed an unbound bootstrap Global reference into a User-only installation path.
The test now creates the reference through the UserContext global-allocation
proxy. The runtime retains its existing checked-reference rules. Initial C++
fixture compile diagnostics, both failed profile receipts and original
collection failures remain available. Production HTTP code was unchanged after
the initial successful shared comparison.

## Source and delivery boundaries

Evidence uses the `http_capability_` prefix under
`measurements/migration/2026_11_23_rust_8_2_0/`. Source/corpus/protocol/binary
hashes, an exact source freeze and a replayable transition accompany the
checkpoint. The pinned formatter checks all 1,964 handwritten C++ files.
Module-path verification establishes structure/provenance only. Module exports
and installed consumers remain a separate required delivery step.

Four owned original-source/build directories were removed after retaining their
compact evidence, reclaiming 1,630,987,924 bytes. Replay and parent receipts are
removed after verification. Stable preset builds, source, reference checkouts
and other sessions' caches remain available.

Final leak scanning is disabled. No live HTTP transport, MIPS/QEMU,
physical-device, new release or full migration acceptance is claimed. Continue
with the separate Core and runtime object-storage responsibilities, then the
remaining M5 and M0-M7 obligations.
