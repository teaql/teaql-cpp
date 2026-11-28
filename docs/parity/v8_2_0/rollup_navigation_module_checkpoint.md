# Roll-up navigation module checkpoint

This follows the [native functional checkpoint](rollup_navigation_native_checkpoint.md)
and [separate export plan](rollup_navigation_module_plan.md). The only production
change is two using-declaration exports in `teaql_core/src/lib.cppm`. Every other
production input, including `request.hpp` and `request.cpp`, retains the exact
native functional checkpoint bytes. The importing consumer source is unchanged.

An actual `teaql_runtime` importer calls both helpers, validates explicit Global
retention after source UserContext deletion, rejects an expired ordinary header,
and clears a new User query without modifying its sibling. The linked consumer
passes **1/1**. The captured compiler command proves that
`TEAQL_NAVIGATION_MODULE=1` selected the import prelude of the frozen source.
Exact commands, compilation binding, registration, JUnit, executed-command log
and binary identity are retained in `rollup_navigation_module_run.json` and its
named artifacts in the migration measurements.

Nine imported source controls reject changed function/consumer bytes, corrupted
parent/preimage data and any export change beyond the two specified declarations.
They pass in ordinary and optimized Python; invalid source is rejected before a
compiler can start. The separate full source transition retains reversible replay
and its five corruption controls per mode. Neither gate relies on Python assert.

The 493 original common observations and 45 native/21 sanitizer results remain
the distinct functional evidence recorded before exports. They are not relabeled
as new module corpus executions. This phase executes one importing ownership
consumer and does not rerun sanitizer or MIPS profiles for export declarations.
Complete M1/historical routing, generated publication/adapters, installed delivery
and every other unfinished M0/M3/M5/M6/M7 exit remain open.
