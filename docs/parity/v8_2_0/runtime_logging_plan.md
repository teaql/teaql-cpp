# Runtime logging and generated execution ownership

The complete Rust 8.2.0 / Generator 4.3.0 migration remains active. The next M5
owners are locked to `telemetry_sql.rs`, `telemetry_stream.rs` and
`runtime_logging.rs` at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.

## Dependency sequence

1. Migrate RuntimeLoggingOptions, RuntimeLoggingError, parse_log_size and the
   application-owned RuntimeLogger. Preserve configuration/name precedence,
   portable names, endpoint validation, canonical destination identity, startup
   records, JSON/human presentation, format checks before destructive rotation,
   UTF-8 byte limits, UTC-day rollover, retention, exclusive destination locking
   and value-free failures. Use C++20/standard system facilities only.
2. Qualify public configuration/writes against the original using isolated
   owned directories. Test actual files, multiple logger instances, threads and
   processes; preserve foreign archives, stale locks and business outcomes.
   Ordinary and optimized Python must reject corrupt inputs and receipts.
3. Assemble the capability through trusted UserContext/Global proxy setup.
   Default configuration belongs to the application's GlobalContext, not a
   process singleton. A configured logger can belong to Global or User scope.
   Native I/O/mutex cleanup uses make_resource; configuration strings use that
   explicit allocator. Each write receives explicit Context scratch storage and
   retains no request fields. Applications do not need to obtain GlobalContext.
   The [reconfiguration checkpoint](runtime_logging_reconfiguration.md) preserves
   the reference's mutable public fields through allocator-safe setters and
   owned state. Existing C++ reads are const borrows; optional assignment cannot
   retain another Context. Retargeting, presentation, name and unsigned
   size/retention changes have original/native comparisons. Mutation requires
   exclusive access, as the reference's mutable Rust borrow does.
4. Add local operation records and classified telemetry adapters before wiring
   observe_generated_list, request and stream boundaries. Disabled SDK telemetry
   must not disable independent local operation logging. Retain original
   business results/errors and value-free failure classification.
5. Carry generated execution ownership only during a poll/cancel activation.
   Same-context helper requests are children; unrelated/concurrent roots and
   other contexts remain independent. Source ownership is not a persistent
   UserContext flag. Any transient current-poll marker is a non-owning borrow,
   restored at every exit, with no Context data retained globally or in TLS.
   Preserve owner-thread rules and release children before their root on cancel.
6. Preserve independent physical SQL statement telemetry, actual correlation,
   privacy-projected diagnostic export, lazy cardinality and stream cleanup.
   These responsibilities need their own shared owners and original/native
   evidence before complete M5 or generated observation acceptance is claimed.

## Boundaries

Keep RuntimeLogger distinct from the retained LogManager and provider/runtime
layers. No full OpenTelemetry SDK/exporter, HTTP backend, database provider or
third-party URL dependency is added. C++ emits the language-native `runtime`
identifier `cpp`; all other record/presentation semantics remain versioned.
Default logger caching is application owned under the agreed C++ lifetimes.

A logger's public write accepts already safe fields; it cannot authorize raw SQL
bindings, credentials or arbitrary exception messages. Runtime-owned callers
must use the existing privacy projections. Source references, 5.0.6 history and
qualified checkpoints remain unchanged. Complete M0-M7 is not reduced to these
M5 substeps.
