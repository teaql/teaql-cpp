# Generated Checker model and graph replay report

The generated presentation artifact now matches the locked Generator 4.3.0
artifact byte for byte. All twelve retained graph Save observations match
unchanged Rust 8.2.0 in native and selected ASan/UBSan execution. This resolves
the earlier eleven-of-twelve graph comparison without adding an exception.
M5, M6 and M7 remain open for their remaining acceptance requirements.

## Implementation and reference

The independent `cpp_support` producer emits `teaql/checker-model.json` and
`generatedCheckerPresentationModel(user_context)`. Its four module factories
delegate installation to the qualified RuntimeModule owner. Context allocation,
destination copying and rendering remain runtime responsibilities. The active
native generation role uses the locked target-version rule; historical Rust
generation defaults are unchanged. Generated Assist describes the new model.

The JSON method and its descriptor helpers are copied from the exact locked
`CheckerPresentationGeneration` source. They preserve canonical identities,
aliases, labels, reverse roles, classifiers, sanitization, ordering, collisions
and semantic revision. The graph model's complete artifact SHA-256 is
`7e39c583985f9c42cfaaba1037d8e6f7688725b66f675a8427d895d2d74fb60d`.
It equals the artifact retained by the original compiler worker. Emission
replays sealed compiler facts; it is not a new original Rust compilation.

## Executed evidence

Receipts are under `measurements/migration/2026_11_23_rust_8_2_0/`.

- `m6_checker_model_metadata_comparison_stable_artifacts.json` compares 26 exact
  outputs from the actual original and candidate Java implementations in
  separate classpaths. Two models cover inheritance, configured wire naming,
  all fifteen locale labels, classifiers, sanitization, alias collision and
  version decisions. Artifact sets remain unchanged throughout the comparison.
- `m6_checker_model_guidance_java_tests.log` records thirteen passing focused
  metadata and compiler-generation tests. Exact-comparison controls reject
  twenty corruptions per Python mode, through direct and imported helpers.
- `m6_checker_model_graph_native_corpus.json` and
  `m6_checker_model_graph_sanitize_rebuilt.json` compare all twelve complete
  graph observations: findings, Policy plans, callback/Fix order, rows,
  rollback and committed audit-delivery failure. No message-only comparison or
  normalization substitutes for complete equality. Leak scanning is disabled.
- `m6_checker_model_final_emission.json` retains the final emitted sources.
  Relative to the graph-tested emission, implementation bytes are identical.
  Only Assist and JSON object-key order in the marker manifest differ; the
  marker manifest's parsed value is unchanged. Generated fixtures were not
  edited manually.

## Build correction

The first sanitizer integration linked an outdated SQLite provider archive
against the changed UserContext header. The archive predated the header, and
the diagnostic reported an invalid ContextResources pointer during schema
execution. Rebuilding the selected provider and its dependency closure removed
the failure; the unchanged graph probe then passed all twelve observations.
No runtime algorithm or compatibility exception was changed for this build
problem. Preserve the failed receipt and always build the dependency closure
before linking a standalone probe after a public layout change.

The first native invocation omitted the shared corpus environment variable; its
failure remains retained separately. Build logs also retain Ninja's incremental
database recovery warning. Successful terminal build exits and actual probe
results establish the recorded acceptance, not an assumed incremental no-op.

## Remaining work

The generated graph exercises the integrated factory used by that application.
The runtime's separate 120-scene module comparison and lifetime tests remain
qualified. A focused generated application still needs to exercise all four
factories with configured labels and selected nested findings. Continue
inherited/custom graph configurations, Business IDs, outer transactions,
installed/module consumers and the final M6/M7 audit before declaring complete
migration acceptance.

Disposable compiler/observer outputs are removed by the existing owned-directory
drivers. Keep generated source fixtures, failed and successful receipts and
compact logs; retain only the stable build directories for further work.
