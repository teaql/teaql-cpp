# Historical logging replay and current routing

This continues the complete [8.2.0 migration](../../migration_8_2_0_plan.md).
Ordinary logging and resource lifetimes now have separate current-version
qualification. Obsolete 5.0.6 observers must retain their original behavior and
source guards through explicit historical execution.

## Locked execution

`../baselines/logging_v5_0_6_checkpoint.lock.json` fixes C++ 0.1.0 at
`77652acb641c07a42546b4d90240b38bafd92e61`, Rust 5.0.6 and its generator.
Use a clean detached worktree, the exact pinned tools and original sources.
Only known `.tools`/reference links may be added temporarily. Do not alter
production/test bodies, corpora, expected outputs, source contracts or registered
commands in that checkpoint.

The preflight establishes two independent frontends: six observer/unit targets
per frontend; eleven native tests and eight module tests including full fixture
closures. These include both ordinary unit fixtures, all 94 LogManager and 1,427
audit-event CLI cases, the complete formatter corpus, source/admission controls
and the module source-binding fixture. The shared public-profile source guard
is retained; full execution of its unrelated ID/query/Decimal/SQLite corpora is
a separate historical domain.

Unlike the historical in-memory fixture closure, these selected logging checks
do not require its absolute-origin gate adaptation or auxiliary working-directory
restoration. Keep every actual fixture dependency; do not add observer rewrites
or remove guards to make replay pass.

## Sequence and evidence

1. Execute the unchanged checkpoint under native and modules_native separately.
   Wait for configure/build completion before running observers. Preserve exact
   selections, full CTest inventories, source/tool identities, binary hashes,
   JUnit outcomes and original comparison counts. Require every fixture to run
   without skip/failure.
2. Reclaim each disposable build after consuming its results, then remove known
   links and inspect tracked/untracked source before normal worktree removal.
   Retain unexpected source instead of forcing deletion. Keep compact reports
   and original command diagnostics; never clean shared caches or another task.
3. Qualify receipt/selection/cleanup validation directly and imported under
   ordinary and optimized Python. Invalid input must fail before compilation or
   candidate execution. Historical cache reuse requires complete validated
   immutable evidence, not just a success field or existing directory.
4. Map current old-version test names and their shared fixture consumers before
   changing registration. Delegate obsolete logging/formatter comparisons to the
   qualified historical receipt, preserve original scripts and sources, and
   keep 8.2.0 RuntimeLogger/lifecycle/differential checks independently active.
   Shared guards cannot silently establish current-runtime source acceptance.
5. Verify native/module registrations, corruption controls and the selected
   current execution closure. A successful original replay alone does not
   finish current routing, explicit new formatter behavior, broader audits,
   refreshed current SDK consumers or any remaining M0-M7 exit.

This is historical source replay, not new 8.2.0 runtime parity, MIPS/QEMU,
physical-device execution or release acceptance. No production function change
or sanitizer repetition is required for the replay-only step.

The current routing inventory identifies a shared boundary: the public-profile
source fixture also guards ID/query/Decimal/SQLite comparisons and the custom
and paired binding joins. The logging CLI fixture also guards both joins. A
later registration change must account for those consumers and their complete
source responsibilities, rather than delegating a shared guard while silently
leaving current consumers under an unrelated historical qualification. The
separate strict evidence consumer validates selections, original programs,
observation counts, cleanup and immutable reuse; the collector remains bound to
its exact executed source. Passing the replay is progress before that routing
transition, not proof that the current default suite is green.

## Current formatter follow-up

The locked 8.2.0 `HumanReaderFormatter::format_sql_log` always emits the
business trace field, including `traceChain=[]` for an empty entry trace.
The current C++ formatter emits that field only for a nonempty entry trace.
Its separate caller trace and request-tree output also need explicit new-source
observations. Preserve the original formatter corpus unchanged in this replay;
qualify the current formatter through a separate 8.2.0 comparison covering
empty/nonempty caller and business traces, absent/empty/nested request trees,
intent/outcome fields and safe SQL fallback. A historical formatter pass does
not close that current-version difference.
