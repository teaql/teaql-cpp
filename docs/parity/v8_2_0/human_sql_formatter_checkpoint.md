# Current human SQL formatter checkpoint

This selected M5 work follows the [formatter plan](human_sql_formatter_plan.md)
and the complete [8.2.0 migration](../../migration_8_2_0_plan.md). It qualifies
the current public human SQL formatter, not complete M5, current historical-test
routing, module/installed delivery or the entire migration.

## Corrected behavior

`HumanReaderFormatter::format_sql_log` now always emits its business trace field,
including `traceChain=[]` when `SqlLogEntry.trace_chain` is empty. The separate
caller trace remains optional and request trees retain absent/empty distinction.
Only this output branch changes; public APIs, allocators, Context ownership,
privacy projection, other formatter behavior and dependencies are unchanged.

The locked Rust reference is
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. An independent public observer
executes the original formatter against 315 shared canonical cases. All 794
original Rust source files and Cargo.lock remain unchanged; only a new example
registration is appended in the owned archive. Original target/source cleanup
reclaims 400,588,599 measured file bytes. C++ uses explicit Global/User storage
and an application-owned logger for its test Context assembly.

## Executed qualification

Evidence has the `human_sql_formatter_` prefix in
`measurements/migration/2026_11_23_rust_8_2_0/`.

- Original and final C++ results match 315/315. Only the leading formatter-owned
  UTC wall-clock prefix is normalized. Business timestamps, Unicode/control
  characters, JSON key order, whitespace and all other output remain exact.
- Independent empty/single/multi caller and business traces cover every TraceKind.
  Absent, empty and nested request trees retain parent identities and optional
  methods. All execution outcomes, nullable/empty intent, safe SQL/fallback,
  microsecond rounding/saturation, SQL operations and long text/chains are covered.
  Full input snapshots remain unchanged by formatting. Unrelated raw SQL,
  physical-path and Context trace canaries never appear in the returned text.
- The unfixed candidate matches 206/315. All 109 mismatches are precisely the
  missing empty business-trace field. Every initial actual/expected pair and its
  original candidate/source binding remains available; no reference expectation
  is changed to obtain passing results.
- Current native CTest passes 49/49, including four new ordinary/optimized
  comparison/control entries, the retained formatter unit and the preceding
  logging/lifetime/privacy selection. Complete registered commands match the
  actual executed CTest log. Retained 60 standalone, 192 SQL privacy and 45
  routing observations pass under their existing scope boundaries. The separate
  24 Context observations pass under both Python modes.
- Ordinary/optimized direct/imported validators reject eight invalid corpora,
  fifteen malformed original records and three invalid observer protocols.
  Three invalid CLI inputs cannot execute or publish. A deliberately changed
  actual result is rejected as 314/315; valid complete forwarding succeeds and
  existing comparison evidence cannot be overwritten.
- Pinned formatting application/check passes for 1,977 handwritten C++ files.
  Module-path verification checks structure/provenance only. This output-only
  runtime change uses native qualification; no new sanitizer, cross-architecture
  or module/installed-consumer acceptance is claimed.

## Observer preparation and retained history

The first C++ observer assembly was rejected before comparison because eager
default Context logger initialization created a file named `off`. That token
belongs to the older LogManager's off switch; RuntimeLogger accepts it as a
filename. This is a fixture assembly issue, not a discovered runtime defect.

The corrected observer explicitly injects its managed Global logger. Its sole
startup file belongs to the parent runner's owned directory and is removed after
all User/Global resources close. Parent cleanup also covers failed child runs.
The original rejection, actual startup record, fixture/contract snapshots and
exact forward/reverse fixture transition remain. The public Rust observer,
canonical corpus and original formatting results are unchanged by this fix.

## Remaining work and artifact lifecycle

The [historical replay](historical_logging_checkpoint.md) remains a separate
unchanged C++ 0.1.0 / Rust 5.0.6 qualification. Current old-version test
registration and shared source-guard integration still need their explicit
transition, preserving independent ID/query/Decimal/SQLite and binding-join
coverage. The old-config LogManager unit failure is not relabeled as passing.
Wider fault/common-constructor audits, refreshed current module/installed
consumers and every other open M0-M7 exit remain required.

Exact predecessor/source patches, final input hashes, raw diagnostics, comparison
counts, executable identities, JUnit output and command bindings are retained.
Owned Rust execution, case/control, fixture-replay and source-replay directories
are removed after their children finish. Stable preset outputs remain for reuse;
shared caches, existing source and other sessions are untouched. Read
`human_sql_formatter_checkpoint.json` for structured scope and artifact hashes.
