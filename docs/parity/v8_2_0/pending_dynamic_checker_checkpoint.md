# Pending dynamic-owner Checker mapping

This continues M4 after the finalized-consumer checkpoint. It fixes the pending
owner that has a dynamic-field edit but is absent from the loaded root graph.
It does not declare complete M4 or M0–M7 acceptance.

## Runtime correction

An original native row uses the foreign-key property `parent_id`. A generated
ledger can address the same association by its canonical name `parent`. The
pending-owner reconstruction previously inserted both names into one row;
Checker admission then rejected a valid edit as a duplicate mapping.

The runtime now obtains trusted Context metadata and calls the existing
`storage_values_from_ledger` and `storage_fields_from_ledger` helpers before
overlaying native values and setting dirty hints. Loaded and dirty fields use
the same native namespace on entry to the existing Checker adapter. That adapter
provides canonical business names to customer Checker/Fix and maps results back
for the existing ledger merge. SQL still resolves the separate physical column
name, including `Legacy Parent ID` in the SQLite regression.

The locked Rust `preflight_pending_dynamic_entities` in
`teaql-runtime/src/entity_save.rs` owns these same metadata and mapping steps.
The C++ correction reuses qualified helpers and adds no provider, ownership
domain, generated artifact or compatibility exception. Current delete/recover/
create decisions and sequential callback status rechecks remain in their existing
owners. Numeric carrier representation alone still does not trigger Fix.

## Executed checks

| Evidence | Outcome and boundary |
| --- | --- |
| Direct pending-owner regression | Sixteen named/indexed scenarios cover changed and NULL relations, the retained native spelling, dynamic-only edits, Checker denial and duplicate/unknown/non-writable mappings. Invalid inputs reject before Checker and retain pending intent. |
| SQLite audited Save | Ten named/indexed scenarios cover relation edits, explicit NULL, Checker and Policy denial, and trigger failure followed by retry. Both native and extension storage remain unchanged after the failed attempt; only commit increments the pending owner's version and delivers its audit. Policy receives canonical finalized fields. |
| Current native integration | 69/69 checks against twelve rebuilt binaries, including retained dynamic Save, Fix, preparation, Policy, recovery and indexed-admission cases. |
| Unchanged locked Rust suites | 23 runtime dynamic-field-query tests and five SQLite storage tests pass on the complete original crates. These are reference-suite results, not 28 new C++ differential observations. |
| Imported log-admission controls | Ordinary and optimized Python each accept the full original execution and reject ten changed logs. Only the exact retained telemetry startup notice is excluded when finding executed test names; raw logs stay hash-bound. |

The first C++ regression failure, a test-only member-name compilation error and
the initial Rust probe dependency/lock setup failures remain distinct diagnostics.
An earlier successful Rust run was rejected by test-log admission because its
startup notice split a test-status line; it remains discovery evidence. The final
receipt records the complete 28-test execution and unchanged source/lock checks.
The standalone probe adds the original workspace's exact `futures-executor`
entry while preserving every existing standalone resolution; no compiler gate
is allowed to update the lock during execution.

This correction changes internal mapping calls without changing public types,
module exports, asynchronous ownership or cleanup. Routine qualification uses
native checks. The preceding finalized-consumer checkpoint retains its separately
executed module and sanitizer evidence; those results are not relabeled as this
source revision's profile runs. Complete current-consumer qualification remains
an M4/M7 exit obligation.

Source reconstruction, closing hashes and owned-probe cleanup are retained under
the `dynamic_checker_` and `pending_dynamic_original` measurement prefixes.
Complete the M4 requirement/consumer exit audit, historical diagnostic routing,
M6 generation and every other unfinished M0–M7 exit separately.
