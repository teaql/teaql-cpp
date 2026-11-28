# Current constant temporal checkpoint

The required-Timestamp model matches locked Generator 4.3.0 / Rust 8.2.0 across
all 1,728 retained inputs and 2,592 operation rounds. Complete database state,
errors, versions, ID floors, active roots, independent clocks, Fix evidence and
all 11,628 retained SQL/parameter/intent records agree without normalization.
The optional-Timestamp model retains an actual four-error compiler refusal.

| Observation | Current result |
| --- | ---: |
| Complete runtime inputs | 1,728 |
| Successful warmup operations | 1,728 |
| Operation rounds | 2,592 |
| Successful rounds | 1,728 |
| Required-clock-field errors | 648 |
| Soft-deleted fixed-ID conflicts | 216 |
| SQL diagnostic entries | 11,628 |
| Public Fix evidence records | 900 |
| Physical changes after Context close | 0 |

The matrix preserves six database states, four module factories, one/two rounds,
logging on/off, three nonnegative wall clocks, three independent BusinessClock
values (including -1 ms), and frozen/advancing wall time. Current models change
only their namespace/version/symbol flags. Historical records supply inputs,
never expected values. Every current expected result comes from a freshly
generated, compiled and executed unchanged original SDK.

## Current clock and Fix semantics

The retained test-only shim controls CLOCK_REALTIME. Rust executes each initial
wall group in a fresh child; C++ sets that clock before creating the isolated
Global/inspection/operation scopes. Both advance the wall before each round,
restore the initial value afterward and verify actual runtime and standard wall
clocks. Monotonic time continues to advance. A separately installed fixed
BusinessClock remains independent of the process wall clock.

DateTime constant seeds preserve the current source's wall-time behavior rather
than substituting XML timestamp text. String-backed `time()` seeds, optional
strings, row versions and every automatic-field value remain raw. Existing roots
and drifted automatic fields retain their source-defined reconciliation rules.

The current runtime publishes 900 Fix records at `Priority.updated_at`, each
with source `Clock` and label `contextFix:now`. Both runtimes match every record.
The historical 5.0.6 observation had empty caller evidence; that historical
receipt is preserved and is not relabeled as current evidence or used to remove
the new records.

Fifteen separate cold Clock API controls compare Timestamp, UTC and explicit
signed values at -1,001, -1, 0, 1 and a modern millisecond value. Four pre-epoch
system-clock calls fail, eleven controls succeed and all numeric results agree.
Explicit -1 values remain valid at every process-wall setting. Actual original
panic stderr and native exception diagnostics are retained separately; no claim
of identical language failure mechanisms or stderr is made. No runtime clock
implementation changes, and the shim is never linked into production packages.

## Optional Timestamp source boundary

The unchanged optional model still fails four E0308 checks in the current
original. Generated constant initialization/reconciliation supplies a bare
Timestamp to an Option<Timestamp> setter. The full original diagnostics,
including the compiler's suggested Some wrapper, remain retained. No generated
source is patched to turn this into a successful original.

The configured pipeline therefore publishes no C++ SDK for this model. Its
clock-wrapper command records a failed qualification step because compilation
was refused; it is distinct from the successful required-model clock runs.
The corpus keeps 1,728 conditional optional-model inputs, which are not counted
as executed runtime cases. This disposition does not remove general C++ optional
Timestamp support or establish an unchanged original runtime oracle for this
constant profile. Historical independent C++ optional compilation retains its
own evidence.

## Ownership, gate controls and remaining migration

A per-case GlobalContext owns the SQLite connection and explicitly copied
observations. The inspection Context resolves that connection. Each operation
uses a fresh UserContext and ID service, rebinds the global reference and installs
actual generated module/schema/provider/executor owners. It is destroyed before
the post-close snapshot. All 2,592 after/after-close pairs agree and live User
bytes return to the inspection baseline. The default PMR resource is null;
production limits remain unchanged.

All five original observer phases bind the same six dependency artifacts.
Original and native clock libraries have the same qualified source/binary hash
and pinned compiler. Complete generated sources remain sealed; native execution
binds the entry/shared helper, linked libraries and all 497 production owners.
No production implementation, emitter or compatibility decision changes.

Ordinary and optimized Python each qualify the complete actual records and
reject 118 corruptions through direct and imported helpers. Controls include
source/input ancestry, exact clock compiler flags and cleanup, independent clock
values, failure membership, physical columns, Fix/SQL/error data, post-close
state and the actual optional source refusal. An initial controller selected an
empty rejected scene for row corruption; its exact preimage and diagnostic are
retained. Final controls select actual populated outcomes and preserve both the
initial failure and successful final results.

Pinned formatting/check covers 2,185 handwritten C++ files, and module-path
verification passes. Native is the relevant profile for these observer/gate
changes. Owned compiler targets, binaries and clock libraries are removed only
after terminal completion. Complete source, outcomes, failures, commands and
hashes remain retained in
`measurements/migration/2026_11_23_rust_8_2_0/m6_constant_temporal_checkpoint.json`.

The [temporal plan](m6_constant_temporal_plan.md) is complete for these two
current dispositions and the declared boundary matrix. Pending inherited-sample
and committed-pending-state decisions remain separate. Remaining operand/sample/
Business-ID families, complete source/Assist/installed/module delivery and every
unfinished M6/M7 exit remain required.
