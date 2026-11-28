# Trusted Context logging assembly

Preserve the locked Rust 8.2.0 `UserContext::default` / `new_with_logger`
responsibilities with the two explicit C++ allocation domains. This remains
partial M5 until execution adapters and the remaining migration exits pass.

## Construction and ownership

- Every ordinary UserContext constructor obtains its logger during construction,
  before publishing the Context. Failure closes the unpublished User arena and
  restores the live-Context count. Do not defer initialization to the first log.
- Cache default destinations in the application's GlobalContext, keyed by the
  exact five-variable environment snapshot and current working directory. There
  is no process singleton. Use temporary User storage for cache-hit lookup so
  repeated request construction does not retain lookup data in Global memory.
- A constructor accepting an existing registered logger skips default assembly.
  The logger must belong to the same Global domain; unrelated/sibling User
  resources cannot lend to a new Context. C++ borrows do not extend lifetime.
- A constructor accepting RuntimeLoggingOptions creates a User-owned logger
  before other request resources. Options are copied into that User domain.
  This permits request-scoped configuration even when the process defaults are
  invalid, without a preceding default startup event.
- Trusted post-construction installation accepts only registered Global or same-
  User resources. Keep checked ResourceBorrow identity/liveness validation and
  expose the capability through UserContext. Business code needs no GlobalContext.

## Reference boundaries and validation

Default cache identity uses the exact captured environment, including absent
versus explicitly default-valued settings, and freezes each existing Context's
destination. New configurations create another application-owned logger; reused
keys append without another startup record. Separate GlobalContext applications
own separate caches. Context close invalidates its borrowed accessor.

Preserve RuntimeLogger's strict json/human and ordinary-file/console rules.
Legacy LogManager configuration is a separate contract: `debug`, `/dev/null`
and its `off` switch must not be silently accepted as new RuntimeLogger options.
Legacy component fixtures may inject an independent valid logger to isolate the
capability being tested. Retain exact transitions and historical source evidence;
do not relabel changed Context behavior as a passing old-baseline comparison.

Qualify eager startup, default reuse, environment/cwd changes and restoration,
existing/injected and User-owned destinations, invalid defaults, expired and
foreign resources, failed-construction cleanup and absence of Global growth on
cache hits. Use actual files and the locked original Context constructors.
Run relevant native/sanitizer checks; a common-constructor change also needs a
broad native regression audit. Keep honest failure records and unresolved gates.

SQL/audit projection and routing, classified local operation telemetry,
generated-list/request/stream ownership, physical statement correlation and
cleanup remain subsequent shared owners. No external SDK/exporter is added.
