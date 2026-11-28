# Generated list panic cleanup activation

Exception: `GENERATED_LIST_PANIC_CLEANUP_SCOPE_8_2_0`.

The user explicitly selected the C++ cleanup order after reviewing the shared
840-case public observation comparison. Keep the C++ business-task cleanup in
the original Context's active list observation, then propagate the unchanged
business exception. This is an intentional lifecycle boundary, not a general
exception for telemetry or error results.

The unchanged Rust 8.2.0 source is
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Its public
`UserContext::observe_generated_list` selects its instrumented branch when
called. For an instrumented list whose statement-factory capability is false,
the scripted future's panic unwinds its destruction after leaving the SDK
activation. With statement diagnostics enabled, the original future's retained
wrapper instead destroys it inside that activation. C++ `AsyncOperation` always
quiesces failed work before propagating its exception; the list's active poll
still owns that cleanup. No C++ production function changes for this decision.

The exact shared exception set has 32 cases: kind `list`, initial SDK noop
`false`, first SQL-diagnostics decision `false`, consumption `end`, outcome
`panic`. It crosses both SDK changes, both initial suspension choices, four
nesting choices and the corpus's two diagnostic sequences beginning with false.
The sole permitted difference is `work_stops`: original `[""]`, C++
`["Probe.list"]`. Every operation name, attribute, parent, terminal event, scope
release, provider request/capture, poll, returned value, error/panic identity,
diagnostics decision and restored ambient Context must remain exact.

This decision matters if a cleanup hook itself reads observation Context or
starts another observed operation. It does not authorize omitted cleanup,
cleanup after Context reclamation, a changed business error, a new terminal
event, retained ambient activation, or any exception for requests or streams.
The comparator requires the C++ cleanup order in every declared case and
rejects every undeclared difference; it never truncates the observations.

The initial comparison remains **808 exact / 840**, with 32 differences.
After this decision, ordinary and optimized comparisons report **808 exact
plus 32 approved exceptions**, and retain all 840 candidate observations.
Original observations remain unchanged in
`measurements/migration/2026_11_23_rust_8_2_0/shared_observation_original_public_metadata/`.
Direct/imported controls reject changed panic/results/metadata, wrong cleanup
activation, a widened exception, corrupt seals and incomplete corpora in both
Python modes. This selected observation corpus does not close the full M5 or
M0–M7 migration by itself.
