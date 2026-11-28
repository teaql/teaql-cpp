# Runtime logger constructor and allocation-failure audit

All six `GlobalContext::make_user_context` overloads and all six direct
`UserContext` constructors delegate to the same private constructor in
`detail/context/declarations.hpp`. That constructor registers and binds its
Context, initializes the logger and default diagnostic labels, and publishes
the Context only after successful initialization. Its failure path closes the
User arena and restores the application's live-Context count.

`initialize_runtime_logger` has three explicit owners: an injected registered
logger, a User-owned logger constructed from supplied options, or the
application's Global-owned default cache. `install_runtime_logger` installs a
checked resource borrow. Foreign/unregistered/destroyed loggers, failed default
cache state, owner threads and shutdown callbacks retain their existing native
and lifetime qualifications.

The new twelve-mode fixture exercises both public entry styles and every
logging/limit combination. Each mode first measures a successful constructor's
managed-upstream allocations. It then starts a fresh application for **every
reached allocation position**, injects an actual `std::bad_alloc`, requires
failure before publication, verifies zero live User bytes, constructs and
destroys a recovery Context with an explicit logger, and finally verifies zero
tracked Global/User blocks. Default-cache poisoning is not silently reset;
explicit injection uses its already-qualified bypass contract.

Native and selected ASan/UBSan each pass **12/12** modes and **88 upstream
allocation-failure positions**. Each also rejects five malformed CLI selections
before work. Default PMR allocation is disabled in the fixture. Leak scanning
is disabled; explicit upstream counters check every block owned by these test
applications. Allocations inside foreign RAII/file wrappers retain their
separate cleanup contract and are not claimed to be controlled by this PMR
injection.

Object quotas count managed objects, not the Context wrapper itself. With zero
User object slots, borrowing a Global logger still permits Context construction;
its first managed-object allocation fails with `MemoryLimitError::Objects`.
Creating a scoped User logger consumes a slot and fails during construction.
Both cases reclaim the complete User arena. The first fixture incorrectly
required all explicit-limit constructors to fail before publication, yielding
8/12; its exact predecessor, failing XML and minimal correction are preserved.
No production function changed to correct that fixture.

The complete audit is
`measurements/migration/2026_11_23_rust_8_2_0/runtime_logger_constructors_checkpoint.json`.
CTest's successful-output limit truncated some XML output; the audit also
retains both complete `LastTest.log` snapshots and every per-mode fault count.
The compact source patch distinguishes the fixture correction from runtime
changes. Stable preset directories remain available; no MIPS, physical device,
network or publication verification is claimed.
