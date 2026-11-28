# Context logger assembly checkpoint

This partial M5 change preserves Rust 8.2.0's eager default logger assembly and
explicit logger injection. The reference is
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`; the
[assembly plan](runtime_logging_context_plan.md) defines the intended boundary.
The complete M0-M7 migration remains active.

## Ownership and initialization

Every ordinary UserContext constructor obtains its logger before publishing the
Context. Initialization failures close the unpublished User arena and restore
the application's live-Context count. Logger initialization is not deferred to
the first accessor or operation. Explicit logger and options constructors bypass
default configuration, including invalid process defaults.

The application's GlobalContext owns a default cache keyed by the exact five
logging environment variables and current working directory. Absent and explicit
default values remain distinct. Restoring a key reuses its logger without another
startup record; existing Contexts retain their original capability. Cache-hit
environment and directory snapshots use temporary User storage. Independent
GlobalContexts own independent caches rather than sharing Rust's process cache.
This is an explicit adaptation to the two approved C++ allocation domains.

An injected logger must be a registered resource in the same application's
Global domain. RuntimeLoggingOptions construction instead copies options into a
User-owned logger before other request resources. Trusted replacement accepts
registered Global or same-User resources; sibling User resources, foreign Global
resources and unregistered stack objects are rejected. Context close and explicit
resource destruction invalidate the checked accessor. Borrowing does not keep
the logger or Context alive.

Application assembly can choose a request-owned logger without a GlobalContext
handle:

```cpp
auto& logger = user_context.make_resource<teaql::RuntimeLogger>(options);
user_context.with_runtime_logger(user_context, logger);
```

Options and their nested strings must themselves belong to a live allocation
domain while being copied. A caller-owned options value using User memory must
be destroyed before closing that UserContext, like every allocator-aware value.

## Public reference comparison and scope boundary

The constructor observer runs the actual Rust `UserContext::new` and
`new_with_logger`, recording each action result, startup output and owned file.
The retained corpus contains 24 sequences covering eager initialization, reuse,
replacement, exact environment keys, directory restoration, all console/file
destinations, injected/scoped json and human loggers, and invalid defaults.
Native checks additionally cover checked ownership, individual resource
destruction, constructor cleanup, allocation limits and cache-hit memory growth.

Every original Context construction also calls Rust's standard telemetry startup
module. With telemetry disabled it emits this complete line once per process:

```text
TeaQL telemetry: supported, disabled. Enable full masked diagnostics with TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>
```

The C++ scope excludes that standard OpenTelemetry SDK/exporter adapter. It does
not advertise an unavailable exporter. The differential records this as
`OUT_OF_SCOPE_STANDARD_TELEMETRY_STARTUP_NOTICE_8_2_0`, separately from exact
matches. Original observations retain the complete line; only that exact, single
line is projected for the scoped comparison. Additional diagnostics, duplicate
notices, action results, startup records and files remain observable. This scope
adaptation is not a reference bug and does not qualify core telemetry behavior.

## Legacy fixtures and validation limits

Legacy LogManager tests retain their debug format, off switch, special-device
destinations, privacy and fail-open expectations. Their trusted Context bootstrap
injects an independent valid logger with a fixture-owned temporary destination.
The new RuntimeLogger parser is unchanged. Existing expected vectors are not
rewritten to hide the constructor change.

The hash-bound original LogManager observer remains unchanged. The current
target compiles a separate adapter whose only differences are the include path
and trusted bootstrap; ordinary/optimized controls verify the exact transition
and registration. A separate replay checks all 94 retained LogManager outcomes
and their original source receipt. The complete historical logging gate remains
separate: its pre-migration AuditEvent probe hash no longer matches the ongoing
8.2.0 audit migration. Its validator, contract and original vectors are preserved;
this checkpoint does not claim that complete gate has passed.

Evidence uses the `runtime_logging_context_` prefix under
`measurements/migration/2026_11_23_rust_8_2_0/`. Read the qualification receipt
and JUnit for completed profile results. The initial sanitizer report retains a
test-fixture use-after-free: a stack options object outlived its User arena.
The corrected fixture destroys the options value before Context close.

Focused native and ASan/UBSan profiles each pass 64/64 tests, including all
preceding logger selections, Context/provider shutdown regressions and the new
assembly comparisons. After adding direct/CLI corruption controls for the
separate legacy replay, its four-test selection passes again in each profile.
Final sanitizer leak scanning is disabled. The 24 new constructor sequences
are scoped matches with the explicit telemetry-notice boundary, not exact raw
stderr matches; the preceding 499 public logger observations remain separate.

A prematurely started broad native build was stopped after 94/1477 steps to
converge the Context/fixture change before the full audit. Its log and deferred
audit receipt remain evidence of incomplete work, not a successful full build.
Focused native and lifetime sanitizer checks do not replace the later broad
regression milestone.

SQL/audit routing to RuntimeLogger, classified local telemetry, generated
operation observation, physical SQL correlation, stream/cancellation cleanup,
named-module exports and installed consumers remain subsequent work. Complete
M5 and M0-M7, MIPS/QEMU and physical-device acceptance are not claimed here.
