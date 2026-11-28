# SQL diagnostic privacy checkpoint

This partial M5 checkpoint follows the
[qualification plan](sql_diagnostic_privacy_plan.md) at the locked Rust 8.2.0
and Generator 4.3.0 references. Native and ASan/UBSan each pass 82/82 focused
CTest entries. The complete M0-M7 migration remains active.

## Shared observation boundary

The canonical 192 cases combine twenty-four metadata scenarios with local SQL
logging, diagnostic capture and correlation flags. The original runs public
transaction execution through a scripted metadata provider. C++ exercises its
corresponding Context metadata boundary. Both initial and final candidates
match all 192 original observations without production changes.

The comparison retains complete safe SQL entries, SQL payloads in the unified
buffer and diagnostic attributes. Scenarios cover unknown/mismatched parameter
policies and masks; unclassified SQL, unsafe literals, missing/unused bindings,
unknown dialect and prior omission; Unicode and nested credential values;
request-tree name/detail/method projection and current mutation lineage;
reverse/large elapsed times, host-sized result counts and maximum affected
counts; failed/cancelled outcomes, child statements and absent optional metadata;
and optional capability/sink faults.

Every original business call succeeds. Observed source bindings, request trees,
lineage, traces, intent, debug text and child statements remain unchanged. Safe
retention and unified SQL payloads agree. Credential, nested-credential,
untrusted-debug and stale-lineage canaries are absent from the observations.
The count boundary uses the native 64-bit host; this is not MIPS acceptance.
Result-count telemetry preserves the locked source's signed conversion, while
elapsed and affected-row attributes retain their explicit signed limits.

Ordinary retention and diagnostic export remain safe under the explicit
plaintext acknowledgement. The exact sensitive-logging warning is observable
and agrees in four cases. Only the separately excluded standard-SDK startup
notice is outside the semantic projection; raw protocol hashes retain it.
Unrecognized diagnostics, repeated warnings and candidate-supplied warning
evidence are rejected.

## Failures and requalification

The first original collection compiled successfully but stopped when its gate
rejected the expected plaintext warning. Its report and logs are retained.
The gate now observes warning presence instead of treating that source-defined
security notice as an unexpected failure. The Rust fixture and production
sources were unchanged.

The first native and sanitizer selections each passed 81/82. An older local
logging test expected `AuthorizationTimeout` to classify as authorization.
The locked `telemetry.rs` matcher places timeout after cancellation and before
authorization; the current C++ matcher already agrees. The assertion and its
explanation were updated to the locked source. Both failed selections and
their exact test-source predecessor are retained. No historical receipt was
rewritten as current acceptance.

Python controls reject twelve corrupt corpora, thirty-two receipts and fourteen
protocol results directly and after import. Incomplete case lists, invalid
request-tree types, nonfinite/nested parameters, duplicated JSON keys and
Boolean/integer confusion are rejected. Six CLI preflight failures cannot run
a candidate. Ordinary and optimized Python both pass.

## Evidence and limits

Evidence uses the `sql_diagnostic_privacy_` prefix under
`measurements/migration/2026_11_23_rust_8_2_0/`. The original additive example
preserves all 794 original Rust production/test sources and Cargo.lock. Source,
fixture, corpus, protocol and binary hashes accompany the observations. Exact
source replay includes the older test's explicit expectation transition.

The 82-entry selection uses 28 executables and includes eighteen pure Python
controls, existing actual-file logger routing and sensitive-audit tests,
checked destination copies, callback-close rejection, ordinary log projection,
generated/physical observation and real SQLite transaction/cursor regressions.
The new corpus itself performs no database or file-destination I/O. It does
not replace those existing integration owners with a scripted-provider claim.

The pinned formatter checks all 1,961 handwritten C++ files. Module-path checks
establish structure/provenance only. Final leak scanning is disabled; no
MIPS/QEMU, physical-device, new release or complete M5 acceptance is claimed.

The failed and successful original-collection directories were removed after
their compact evidence was retained, reclaiming 824,901,948 bytes. Replay and
parent receipts are removed after verification; stable preset builds, source,
reference checkouts and other sessions' caches remain available.

Broader request/generated observation corpora, standalone logging, HTTP/storage
contracts, generated delivery and the remaining M0-M7 exits remain required.
