# Shared generated-operation observation qualification

Continue the [complete M5 audit](m5_exit_plan.md). The current native diagnostic
selection passes 152/152 against twenty-four binaries, with the Context
checkpoint's production inputs unchanged at that execution. This is current
consumer evidence, not a replacement for the earlier explicitly missing
shared request/list/stream observations.

## Source boundary

Inspect the locked Rust `telemetry_sql.rs`, `telemetry_stream.rs`,
`telemetry_mutation.rs`, telemetry SPI and their public data-service entry
points. Public `UserContext::observe_generated_list` and
`observe_generated_stream` provide original execution boundaries. Ordinary
request observation remains crate-private; reach it through real public
Context/data-service operations rather than copying its implementation into
an observer or publishing a new production API for the test.

The C++ counterpart must call the existing Context/runtime owners. Test SDKs,
providers and scripted async work may record their real callbacks. They must
not implement observation semantics locally, inject invented SQL events or
replace graph Save with ordinary CRUD. Existing real SQLite and lifetime tests
remain independent evidence.

## Work sequence

1. Define a bounded shared input corpus covering SDK noop/enabled selection,
   diagnostics/capture changes, construction versus first poll, returned
   success/error, Pending/resume, cancellation, never-polled handles and panic.
   Keep list and stream publication/count/terminal semantics distinct.
2. Exercise generated ownership and nested same/other Context requests, including
   independently preconstructed requests. Record actual operation names,
   attributes, scope activation/restoration, terminal SDK events, safe local
   logging and native cleanup. Preserve typed error identity and private-data
   canaries rather than classifying private message text.
3. Execute the additive original observer in an owned copy of the exact locked
   workspace. Preserve all original production/test source bodies and Cargo.lock;
   record the explicit example/manifest additions. Keep original and candidate
   protocols separate and retain complete raw observations and hashes.
4. Compare the corresponding C++ public/runtime operations without output-shape
   truncation or undeclared normalization. Keep SDK timestamps, transport labels
   and the already documented excluded startup notice at their exact existing
   boundaries. Investigate differences before changing either implementation
   or a compatibility decision.
5. Qualify valid and corrupted corpora, original receipts, typed protocols and
   actual changed candidate results under ordinary and optimized Python,
   including imported validators and invalid CLI preflight before execution.
6. Run the affected native closure after any runtime correction. Use selected
   sanitizer checks for changed ownership, async or cleanup mechanics; do not
   repeat unrelated profiles. Reconcile the resulting evidence with every M5
   requirement and the separate M6/M7 delivery exits.

Reuse compatible download caches only where original/candidate isolation permits.
Owned original targets, copied executables and case directories need cleanup
registered at creation. Retain compact evidence after processes exit and preserve
shared caches, stable preset outputs, databases and other sessions. No network
adapter, telemetry SDK/exporter, database provider or new runtime dependency is
authorized by this qualification.
