# Current scalar and temporal sample checkpoint

All 85 historical sample-field inputs match fresh Generator 4.3.0 / Rust 8.2.0
execution in native C++. Complete comparison retains physical before/after
tables, transaction state, sample reports, dependency skips, errors and actual
clock admission. No historical expected results or value/error normalization
are used.

| Model | Scenes | Sample calls | Successful reports | Error reports | Retained business rows |
| --- | ---: | ---: | ---: | ---: | ---: |
| Temporal and scalar fields | 45 | 49 | 49 | 0 | 2,220 |
| Optional `jsonMe()` field | 40 | 40 | 20 | 20 | 0 |

The temporal calls create 660 SampleRecord rows and 1,320 SampleLink rows across
isolated databases. The 2,220 figure counts complete post-call snapshots; repeated
rounds retain earlier rows and are not additional distinct creations. All three
physical tables, including Platform, remain in each snapshot.

## Qualified behavior

The temporal model preserves every authentic field and optional counterpart:
text, signed/unsigned numeric recipe boundaries, Decimal, double/float, bool,
Date, Timestamp and time text. Seeds include the retained upper-u64 boundary.
Cases retain missing/present roots, repeated Tiny generation and Small fanout.
Two reference fields exercise selection from a shared pool and unused-reference
preference. Queries and saves use the generated runtime, including built-in
Checker/Fix and actual SQLite persistence.

Both source and C++ use the same explicit SQLite fixture. This checkpoint does
not substitute for schema/bootstrap acceptance, which has separate current
catalog evidence.

Four fixed wall clocks are retained: 123, 946684800789, 1709208000456 and
1735689600123 milliseconds. Each observation checks both the runtime clock and
standard system clock against its input and confirms that a monotonic clock
advances. A separately fixed BusinessClock does not replace the wall clock used
by the generated sample recipes.

The retained Linux test shim is compiled with the pinned Clang 23.1.3 into an
owned temporary directory. Original observations start a fresh child process
for each clock group. The synchronous C++ observer selects the clock before
creating each isolated Context. SDK and runtime clock sources remain unchanged;
the shim is never linked into a runtime library. Source, compiler and shared
object hashes, terminal commands and cleanup remain in the clock receipts.

The C++ observer retains the historical test's explicit 1 GiB per-User budget
and allows 2 GiB for simultaneous observation/result Contexts. The null default
PMR resource remains enabled. These are evidence-collector settings; this
checkpoint makes no default-budget or deployment-footprint claim.

## Preserved source boundaries

For optional `jsonMe()`, missing-root cases skip generation successfully.
Present-root cases stop when the generated sample text `jsonMe() 1` cannot be
materialized as the typed JSON field for Checker. All 20 errors match exactly;
no business row is committed. Ordinary typed JSON support is qualified elsewhere.

The independent quoted-JSON model fails before execution with the original
compiler's string-literal syntax error. Its exact diagnostic, exit code, complete
source identity and cleanup are retained. No C++ implementation is published
from that failed crate, and it is not used as a runtime oracle.

## Evidence and remaining work

The final native runs bind both thin C++ entry files and the shared handwritten
observer header before and after execution. Earlier passing native runs are
retained separately; adding the shared-source binding does not alter outcomes.
The workflow extension has exact source preimages.

Ordinary and optimized Python each exercise direct/imported validators, actual
imported clock execution, and 157 rejected corruptions. These cover original
source/artifact identities, complete input/model ancestry, clocks, rounds,
snapshots, transaction cleanup, source failures and supporting-source admission.
Acceptance uses unconditional checks.

Receipts are under `measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_generated_sample_fields_{temporal,json_runtime}_original.json` and their
  workers retain fresh complete original observations; the matching
  `_original_clock.json` receipts own their test shim.
- `m6_generated_sample_fields_json_literal_original_worker.json` retains the
  independent original compiler failure.
- The two `_emission.json` receipts seal separate current C++ generation.
- `m6_generated_sample_fields_{temporal,json_runtime}_source_bound_native.json`
  and matching clock receipts retain the complete final native executions.
- `m6_generated_sample_fields_source_bound_oracle_controls.json` and its
  optimized counterpart retain the active controls.
- `m6_generated_sample_fields_checkpoint.json` binds final sources, complete
  outcomes, source boundaries, controls and task-owned artifact cleanup.

Runtime production owners and the producer implementation are unchanged.
Full formatting checks all 2,144 handwritten C++ files. Module-path verification
checks structure only. No new dependency, compatibility exception, sanitizer,
MIPS/device, named-module or installed-consumer claim is introduced.

Remaining recipe operand/temporal-boundary variants, configuration
aliases/carriers, constant topology, inherited and Business-ID samples,
sample-progress logging/lifecycle and complete delivery remain required by the
[continuation plan](m6_constants_candidates_sample_plan.md). M6/M7 remain open.
