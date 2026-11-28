# Historical entity-runtime observer routing checkpoint

This selected M0/M7 work follows the [routing plan](historical_entity_runtime_plan.md)
and the complete [migration plan](../../migration_8_2_0_plan.md). It preserves
historical acceptance independently from current Rust 8.2.0 runtime work. It
changes development registration and verification, without changing current
runtime functions or generated artifacts.

## Complete original execution

The [checkpoint lock](../baselines/entity_runtime_v5_0_6_checkpoint.lock.json)
selects C++ 0.1.0 at `77652acb641c07a42546b4d90240b38bafd92e61`, the retained
Rust 5.0.6 reference and its original generator. The unchanged seven-observer
registry covers 4,226 inputs per frontend:

| Observer | Inputs |
| --- | ---: |
| Identity graph and mutation ledger | 241 |
| Entity runtime model | 252 |
| Dynamic ledger | 147 |
| JSON graph views | 2,304 |
| Consuming loaded view | 512 |
| Entity runtime equality | 338 |
| Dynamic runtime-state Debug | 432 |

An owned original worktree executes the complete native closure, 10/10, and the
complete module closure, 10/10. The original native corruption control and the
entity/private-runtime source fixtures remain mandatory. Module execution also
retains its original whole-registration source-binding fixture. Both original
builds finish successfully before command inventories, executable identities or
outputs are consumed. There are 8,452 historical observations across the two
frontends; these are not current 8.2.0 acceptance.

Two source validators have absolute paths bound by existing historical receipts.
The owned checkout temporarily links those validators to the byte-identical
retained origin, without changing their bodies. Per-process read auditing checks
every observed retained-origin input against the original checkout. The merged
map retains 757 original source/data identities. Original checkout reads remain
tracked and unchanged; 602 original package/header/module/test source identities
are checked before removal. Both location adapters are restored before clean
tracked/untracked and nested-repository checks and worktree removal.

## Explicit current registration

Eight native and seven module registrations consume the complete strict receipt.
Their only execution prerequisite is its dedicated checked fixture. They have
explicit `historical_5_0_6`, `historical_native64` and `entity_runtime` labels.
CTest consumption checks evidence and does not compile. The separate
`teaql_historical_entity_runtime_replay` target initializes missing evidence or
strictly validates existing evidence; it never overwrites a completed record.

Five historical-only observer targets per frontend become explicit replay
targets. The JSON graph-view and consuming loaded-view targets remain real
current executables because their `--self-test` paths check current Context
behavior. Both header and imported module units retain those commands and
actual current execution. CMake verifies these target roles at configuration.

Registration qualification compares every preceding unrelated row, not only a
small sample. It preserves 1,619 native rows and 2,426 module-profile rows. The
latter inventory contains 681 unrelated unbuilt header executables, whose
commands CTest did not expose: their properties and names are preserved, without
claiming command or execution evidence for them. Shared guards and every other
source-fixture consumer remain unchanged. The previous logging-route validator
accepts the seven removals from its module-binding consumer set only after the
new complete routing validator succeeds. Its historical contract stays intact.

Current 8.2.0 qualification remains independent: 2,208 exact raw Debug outputs,
53 typed-view observations, 108 governed graph-Save observations and the four
Context snapshot-cache contracts retain their existing versions and exceptions.
No legacy raw expectation is edited to admit new diagnostic formatting.

## Verification and retained diagnostics

The actual current native selection passes 41/41; the modules_native selection
passes 24/24, including the two imported current unit executables. These are
selected closures, not complete current frontend or release acceptance.

The selected actual native and module results, command logs, complete inventories,
JUnit and current executable hashes use the `historical_entity_runtime_` prefix
in `measurements/migration/2026_11_23_rust_8_2_0/`. The final checkpoint receipt
records their exact counts and source identities. These selections are not
complete current default suites or complete current module/installed delivery.

Both ordinary and optimized Python exercise direct and imported validators:
12 malformed locks, 44 malformed receipts, 12 malformed JUnit inputs and sixteen
registration corruptions. Actual CTest probes reject a malformed receipt, skip
its dependent consumer and prove its marker never runs. Five CMake script probes
keep routing off for cross-MIPS, native32, ARM64, Windows and disabled testing;
they execute no cross compiler or emulator. Module-path verification proves
structure/provenance only. This development-only change needs no new sanitizer,
MIPS or physical-device qualification.

The first complete original execution passed all twenty tests, then its new
consumer rejected the original Python `-B` argument as if it were a script path.
Its terminal process failed during that final verification. The completed
execution report remains unchanged, and the initial consumer is retained as
`historical_entity_runtime_consumer_v1.py.gz`. The explicit consumer transition
corrects option parsing and strengthens exact CTest selection, pre-build closure
and raw-output checks. Qualified consumption validates the unchanged execution
without rebuilding it or pretending the initial verification passed.

Preflight and execution remove their owned worktrees and builds after completion,
reclaiming 2,173,753,722 and 3,321,532,762 file bytes respectively. Source replay
and corruption-control directories also have exit cleanup. Compact evidence and
stable preset outputs remain; shared caches, source data and other sessions are
untouched.

The complete default shared-guard migration, other historical runtime families,
current module/installed consumers, M4 dictionaries/indexed values/finalized
borrows, M6 generation and every unfinished M0–M7 requirement remain open. This
checkpoint does not qualify the complete migration or change the approved
recovery Fix/admission exceptions.

For fresh local evidence after relocation:

```bash
source scripts/toolchains/activate.sh
cmake --preset native -DTEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE="$PWD/build_native_current/historical_evidence/entity_runtime_5_0_6"
cmake --build --preset native --target teaql_historical_entity_runtime_replay
```

Exact original command paths belong to their execution receipt. Regenerate local
evidence through the replay target when those paths change; do not rewrite the
retained receipt to impersonate a relocated execution.
