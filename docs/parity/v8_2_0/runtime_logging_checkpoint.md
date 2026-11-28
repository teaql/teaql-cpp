# RuntimeLogger component checkpoint

This is a partial M5 checkpoint at Rust 8.2.0
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It implements the public
RuntimeLoggingOptions, RuntimeLoggingError, parse_log_size and RuntimeLogger
component. The complete M0-M7 migration remains active. Follow the
[dependency sequence](runtime_logging_plan.md) for the remaining integration.

## Shared implementation

The new public header is `teaql/runtime/runtime_logging.hpp`. Configuration,
presentation and native I/O are separate implementation units in `teaql_runtime`.
They use C++20 and the standard system library, with no new third-party runtime
dependency. The existing LogManager remains a separate capability.

- Preserve explicit name, domain, single-model and fallback precedence; portable
  device names, invalid Unicode/control/path names, exact format selection,
  checked binary size units and bounded numeric retention.
- Preserve stdout/stderr/`-`, local paths and supported local file URLs. Resolve
  canonical destinations before locking, including existing symlink aliases.
  The `off` endpoint is a literal filename in this new component; it is not the
  legacy LogManager switch. Rust Path ignores terminal separators/current-path
  components; C++ explicitly adapts that difference.
- Emit the startup event and public writes as JSON or human blocks. Replace all
  six reserved event fields supplied by a caller, escape human control text,
  retain sorted fields and indented SQL continuations, and count actual UTF-8
  bytes without splitting records.
- Check the active presentation before pruning or rotation. Rotate on byte
  overflow or a different UTC modification day, preserve numeric archive order,
  support zero retention and whole oversized records, and reopen for each write.
- Use an exclusive sibling lock file across instances, threads and processes.
  Wait up to the locked source's 30 seconds, polling every 5 milliseconds; never
  steal or remove an unacquired stale lock. Close an owned lock before removing
  it on every success/failure path.
- Reject startup failures with the fixed RuntimeLoggingError. Public write
  catches failures, emits a value-free diagnostic and returns false. It retains
  no arbitrary exception message, raw configuration/path or business result.

## C++ ownership and compatibility

Allocate a logger with the owning Context's `make_resource<RuntimeLogger>()` or
the UserContext global-resource proxy. Its configuration strings use that
explicit allocator. Options support explicit deep copies into another domain.
Each write receives scratch storage from its caller and retains no safe_fields.
There is no hidden process cache or singleton. Concurrent writers each use
their own owner-thread Context scratch storage; join them before destroying the
logger or either referenced allocation domain.

C++ records identify their runtime as `cpp`; the reference uses `rust`.
Configuration errors use the fixed C++ exception in place of the constructor's
Rust Result. Size parsing retains a fallible Result. Compare timestamps and
the top-level runtime identifier explicitly; keep business values, nested
timestamps, SQL text, errors, archives and presentation observable.

The component accepts already privacy-projected fields. It does not authorize
plaintext bindings or arbitrary exception messages. The trusted runtime's SQL,
audit and operation adapters must still apply their own privacy contracts.

## Executed evidence

Evidence is retained under
`measurements/migration/2026_11_23_rust_8_2_0/`:

| Check | Result and boundary |
| --- | --- |
| Locked original `runtime_logging::` suite | 31 parent tests, with 14 nested process-worker tests; all pass. This includes original-only integration behavior not yet accepted in C++. |
| Public original/C++ observations | 266/266 after the trailing-separator correction; configuration, endpoints, startup, writes, JSON/human, archive validation, presentation mismatches and rotation. |
| Focused native profile | 22/22: 14 new logger checks plus eight existing logging/telemetry regressions. |
| Focused ASan/UBSan profile | 22/22, with final leak scanning disabled. Includes Context closure, global copies and joined concurrent writers. |
| Real file/concurrency checks | Exact UTF-8 threshold, oversized whole records, UTC rollover/restart, canonical aliases, failed-write preservation, 101 thread records and 404 cross-process records, foreign-lock timeout and invalid environment bytes. |
| Acceptance corruption controls | Ordinary and optimized Python reject 16 malformed receipts, 17 malformed/unsafe corpora, six original-log corruptions and one invalid CLI receipt; Boolean/integer/float substitutions also fail. |

The first original observer build failed on duplicate imports, which were fixed.
The first completed differential matched 265/266 and exposed the path difference;
its original receipt and mismatch remain unchanged. A separate candidate replay
proves 266/266. Original sources were not patched. Disposable isolated source and
target directories were removed after consumption; compact diagnostics remain.

The JUnit receipts, exact source freeze, qualification record and artifact
lifecycle record identify this checkpoint. Structure/format checks are separate
from semantic acceptance. No module import, MIPS/QEMU or physical-device result
is claimed for the new component.

## Remaining M5 work

This checkpoint does not complete the full Rust RuntimeLogger module. Remaining
owners include trusted Context assembly and application-owned default caching,
SQL/audit projections and sink routing, classified local operation logging,
LocalLogTelemetry and scope idempotence, SDK-independent execution logging,
generated-list/request/stream ownership, physical statement correlation/export,
and cancellation/early-close cleanup. Broader file-URL and RFC3339 presentation
inputs need further boundary comparisons before full component acceptance.
Umbrella/module exports and installed consumers are also separate qualification.

HTTP/storage SPI, Checker/message work and all other open M0-M7 exits remain in
the complete plan. A public component test is not complete M5 acceptance.
