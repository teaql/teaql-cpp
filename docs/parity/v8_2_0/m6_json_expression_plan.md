# Current model JSON and structured E diagnostics

This implements step 5 of `m6_runtime_adapter_plan.md` without narrowing the
remaining M6/M7 obligations. The previous turn completed the generated roll-up
and readonly-view components; their sealed source, artifacts and results remain
historical checkpoints of their exact implementations.

## Source contracts

The locked Generator 4.3.0 expression template uses Core ExpressionPath rather
than parsing EvalResult's display string. Property identity, generated native
method spelling, list index, first-element access and terminal operations are
distinct metadata. The first missing node is frozen while later traversal
extends the attempted path. NULL remains a legitimate value; NotLoaded is a
structured failure. No entity IDs or fallback values enter the diagnostic.

Rust 8.2.0's NotLoadedDiagnostic retains failure/attempted ObjectLocations,
canonical break point, the native expression and its single broken marker.
Wire output contains canonical segments, naming-profile JSON pointers and
location-only preload guidance. It does not guess Q methods. Native error text
renders that same structured diagnostic. Preserve complete observations and
declare exact C++ native method spellings separately from the raw Rust records.

Generated model JSON must install its real codec and naming configuration into
trusted Context assembly, preserve the existing metadata/authority checks and
delegate decoding to the runtime. Keep accepted C++ JSON/configuration
correctness exceptions explicit against the new references. Application input
cannot install runtime capabilities or authorize persistence.

## Runtime-first sequence

1. **Core location ownership, unchanged behavior.** Move JsonFieldNamingProfile,
   LocationSegment, WireLocationSegment and ObjectLocation declarations and
   implementations from runtime Checker files to Core. Preserve every existing
   signature, namespace and function body. The runtime header includes the new
   Core declaration. Add Core exports and prove a consumer links without the
   runtime. Qualify this structural move separately from new E behavior, including
   an actual named-module consumer when changing module exposure.
2. **Core expression diagnostics.** Implement ExpressionPath,
   NotLoadedDiagnostic, WireNotLoadedDiagnostic and PreloadGuidance using the
   qualified location owner. Retain canonical segments and explicit native call
   metadata; copy allocator-aware state only into its declared destination.
   Avoid third-party dependencies and default-resource ownership. Qualify full
   original public paths, wire records and human rendering before generator use.
3. **Runtime expression integration.** Add `tryEval()` for scalar/entity/list
   payloads and current typed path propagation to the shared RuntimeExpression
   owner. Distinguish member, index, first and operation steps. Keep Context and
   source-object checks, explicit destination copies, NULL fallback behavior and
   original error propagation. Ordinary wrappers retain no Context ownership.
   Preserve historical expression diagnostics as identifiable historical behavior.
4. **Thin generated adapters and JSON configuration.** Supply the actual E root,
   field/accessor, relation/list and terminal metadata plus the model's naming
   profile. Regenerate the fixtures; never edit generated artifacts. Audit JSON
   codec/profile installation and metadata observation before claiming complete
   current model-bound JSON acceptance.
5. **Generated acceptance and guidance.** Compare scalar/relation/list reads,
   missing versus NULL, attempted paths, profiles, punctuation/Unicode and human
   messages against unchanged original generation. Exercise real SQLite loading,
   actual expiry, explicit retention, native execution and selected sanitizers.
   Update Assist and capability status only for verified behavior. Full graph,
   governance, configuration, package/module and final migration gates remain
   part of the original goal.

Preserve exact predecessor sources before structural or behavioral changes.
Active source guards must admit only declared successors; do not rewrite old
receipts or historical acceptance scripts. Gate decisions use unconditional
checks and require valid/corrupt ordinary and optimized Python coverage,
including imported helpers. Use stable profile outputs and remove task-owned
disposable compiler products after retaining compact evidence.

## Qualified progress

Steps 1 and 2 are qualified independently in
`m6_location_move_checkpoint.md` and `m6_expression_core_checkpoint.md`.
The Core source transition is recorded in
`tests/migration_8_2_0/m6_expression_core_sources.py`;
the preceding guards remain unchanged historical transitions. The complete
216-record Core comparison runs through `run_eval_location.py`, with explicit
native, sanitizer and named-module profiles. This does not qualify generated E
behavior or close the remaining steps.

Step 3 is qualified in `m6_expression_runtime_checkpoint.md`: checked Context
results, typed traversal and NULL/NotLoaded terminals are exercised against
complete original generated records, with explicit lifetime and module checks.

The generated E portion of step 4 is qualified independently in
`m6_generated_expression_checkpoint.md`. Actual generated adapters match the
terminal corpus, three naming configurations and a real SQLite projection and
relation workflow. The current source gate is
`tests/migration_8_2_0/m6_generated_expression_sources.py`; earlier source
transitions and receipts remain unchanged.

Current generated model JSON installation is qualified independently in
`m6_generated_json_checkpoint.md`: complete original/generated input records,
inherited wire mappings, four module variants and actual SQLite graph output
exercise the shared runtime codec. The production source gate remains the
generated E successor; JSON integration changes only the emitter and guidance.

Configured SnakeCase/PascalCase artifacts and generated typed batch decoding
are qualified in `m6_json_configuration_batch_checkpoint.md`. The runtime
implementation and the CamelCase generated C++ bodies remain unchanged.

Remaining work includes complete subtype/dynamic-field/configuration and E
alias/candidate matrices, Checker/Fix and mutation integration, and current
module/installed delivery. The graph, governance and full M6/M7 obligations
retain their original scope.
