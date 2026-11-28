# Standalone logging runtime checkpoint

This is selected M5 runtime work under the complete
[8.2.0 migration](../../migration_8_2_0_plan.md), following the
[standalone plan](standalone_logging_plan.md). It is not complete standalone
logging, M5, M7 or M0-M7 acceptance.

## Behavior and ownership

Ordinary LogManager SQL and audit output now delegates to the same
application-owned default RuntimeLogger used by trusted Context construction.
Public method signatures and explicit scratch allocation are preserved. SQL
checks the cached off gate before cloning/projecting its entry, then applies
the independently cached legacy SQL policy. Audit applies its legacy policy,
projects without plaintext upgrade and uses the reference's 1,024-byte safe
field bound. The obsolete ordinary banner/direct writer is removed.

Sensitive audit output remains independently eligible when ordinary logging is
off. Its payload level, entity filter, acknowledgement, formatter and separate
endpoint retain their own responsibilities. Ordinary output never grants raw
binding or credential disclosure. No backend, exporter or dependency is added.

Default-cache initialization failure now preserves failed state in the owning
GlobalContext. This adapts the reference's poisoned default-cache mutex to the
owner-thread C++ runtime; it is not a process singleton. Reverting environment
settings cannot silently recover default assembly. Existing Context logger
borrows remain usable, explicit injected/scoped loggers bypass that failed cache,
and independent GlobalContext applications do not inherit the failure. Request
payloads and projections stay in their explicit scratch Context.

## Executed evidence

All evidence uses the `standalone_logging_` prefix in
`measurements/migration/2026_11_23_rust_8_2_0/`.

- The new public-API corpus has 60 cases against the unchanged locked Rust
  commit `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It covers actual files and
  console destinations, json/human presentation, policy filtering, safe SQL and
  audit projection, cache timing, startup reuse, independently selected sensitive
  audit output, failed writes and format-change initialization failure.
- The original archive also passes all four unchanged formatter/privacy tests.
  All 794 preexisting Rust sources and Cargo.lock remain unchanged. The example
  observer is added separately, with a recorded manifest addition.
- Native and ASan/UBSan each match all 60 standalone observations, in ordinary
  and optimized Python. Both retain all 24 original Context observations, also
  repeated with optimized Python.
- Current registered CTest selections pass 11/11 in each profile: seven Context
  checks, two standalone differentials and two gate-control selections. The new
  Context case verifies failed-cache persistence, an already bound logger,
  explicit injection/options and application isolation. Final leak scanning is
  disabled.
- Direct/imported Python validators reject 14 corrupt corpora, 28 malformed
  receipts, four invalid original logs and three malformed JSON protocols in
  both modes. Four CLI controls reject invalid input before candidate execution
  or report publication. The changed Context runner has valid CLI/imported
  forwarding and invalid-choice controls with owned-directory cleanup.
- Pinned clang-format application/check succeeds for 1,975 handwritten C++
  files. Exact source replay and freeze receipts distinguish this function work
  from the earlier HTTP/storage module-delivery snapshot.

Only transport-owned timestamps and the explicit `rust`/`cpp` runtime label are
normalized. Business values, trace paths, privacy flags, failures, destinations,
record ordering and file contents remain observable.

## Retained failures and limits

The initial C++ comparison matches 9/60. Ordinary routing and the independent
audit-debug gate raise both profiles to 59/60. The remaining format-change case
exposes the missing failed-cache state: Rust rejects the later restored-default
lookup, while C++ originally resumed writing. The final cache change matches
60/60 without changing the original outputs; its exact two-file replay is kept.

The first original collector failed after both Cargo commands passed because
its test-name parser omitted digits in `utf8`. The one-pattern correction and
initial failure report remain separate evidence; original tests are unchanged.

The existing old LogManager unit fixture still fails under the new ordinary
logger because it configures `debug` and `/dev/null`, which the locked
RuntimeLogger rejects. Its actual exit code and diagnostics are retained in
`standalone_logging_legacy_fixture_gap.json`; it is not counted as passing.
Unchanged historical observers and the complete hash-bound logging CLI still
need an isolated historical replay. Current ownership, warning and quiescence
checks need valid new-version fixtures, including Global shutdown logging.
Explicit human SQL formatter trace/request-tree additions, broader default-cache
faults, fresh module/installed consumers and all other stage exits remain open.

The two original disposable archives/targets reclaim 897,450,946 file bytes.
Owned control and source-replay directories are removed after use. Stable native
and sanitizer preset outputs remain for compatible incremental work; compact
logs, expected outputs, source hashes and failure reports are retained. No
MIPS/QEMU, physical-device execution, full-suite or release claim follows.
