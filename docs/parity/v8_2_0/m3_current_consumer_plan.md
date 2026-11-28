# Current M3 consumer qualification

Follow the complete [M3 exit audit](m3_exit_plan.md) and the independent
[M0–M7 migration plan](../../migration_8_2_0_plan.md). Rust remains locked to
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. This continuation does not close a
stage from a selected consumer run.

## Current native checkpoint

The rebuilt current kernel selection passes 152/152 checks against 26 binaries.
It includes the complete selected row-engine, statistical plan/compiler/executor,
population governance, SQLite numeric kernels, joined inheritance/write,
subtype, governed graph differential and runtime-state observer families.
`m3_current_native_replay_complete_read_views/report.json` retains the actual
selection, commands, binary identities, JUnit and command log. It uses the
supported native build, not a clean-room installation.

Three handwritten observers now serialize immutable descriptor payloads through
`read()`. Their old generic JSON overload calls were ambiguous after the shared
descriptor migration. Function outputs, original Rust observations and generated
libraries remain unchanged. Exact source transitions retain the failed builds
and the explicit read-view corrections.

The separate runtime-helper selection passes 15/15 against two binaries. Its
existing-database fixture now uses `DECIMAL_TEXT` for the two modeled Decimal
columns and expects an exact Decimal aggregate. The historical NUMERIC schema,
dataset, runtime fixture and generated library remain unchanged. This fixture
does not qualify generated startup or schema reconciliation. The attempted
modeled-schema setup exposed its independent generated root/bootstrap and
reverse-one-to-one UNIQUE requirements; those failed attempts remain diagnostic
records rather than passing helper evidence.

All 479 production inputs match the preceding Context/ID checkpoint. These
observer and fixture corrections add no runtime behavior or dependency.

## Actual module consumers

1. Reuse the existing canonical consumer preparation, retaining function bodies
   and recursively copied test fixtures while replacing TeaQL declaration
   includes with an actual `teaql_provider_sqlite` import. Do not edit generated
   domain libraries, production functions or module export declarations.
2. Add the current joined metadata/read, atomic write, readonly subtype,
   inherited graph Save and SQLite Decimal integration observers. Replay their
   unchanged original comparisons and ordinary/optimized corruption controls
   against the actual imported executables.
3. Execute the existing joined-write suspension/failure/cancellation scenarios
   through the same canonical import preparation. Retain the existing Core
   statistical, SQL compiler/executor, public row-engine and runtime-helper
   import consumers in the selected run.
4. Verify the complete generated consumer/fixture body manifest and the actual
   module target registrations. Build every selected target to successful link
   before any execution; keep complete commands, closure, JUnit and binary/source
   identities. Preserve failures rather than weakening expected outcomes.
5. Reconcile these results with every owner in the M3 exit matrix. Generated
   Generator 4.3.0 delivery remains M6; installed/full-pair qualification remains
   M7. Historical 5.0.6 routing keeps its separate original receipts.

Use the stable `modules_native` directory. Do not run routine sanitizer or MIPS
profiles for declaration/consumer delivery. Preserve shared caches and other
sessions; retain compact evidence and reclaim only owned disposable outputs.

The first current module build failed inside pinned Clang 23.1.3 while
serializing `BusinessIdDefinition` into the SQLite provider facade. No consumer
ran. A subsequent single-target, serial rebuild succeeds with unchanged source;
this observation does not establish the cause of the first compiler crash.
The failed build, stack and a 707,229-byte compressed reproducer remain under
`m3_current_modules_replay`. Its exact 5,352,864 uncompressed temporary bytes were
removed after capture. The complete selected module execution continues in a
separate record and still requires its actual terminal outcome.
