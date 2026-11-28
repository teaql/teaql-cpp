# Generated Business-ID lifecycle checkpoint

All sixteen complete native C++ observations match the unchanged locked Rust
8.2.0 / Generator 4.3.0 execution. Both complete generated definitions and all
three typed-constructor observations also match. M6, M7 and the overall
migration remain open.

The focused model generates DocumentNumber with the default daily-permuted-v1
profile and SerialNumber with the explicit daily-sequence profile, prefix LEG
and eight digits. Both use the trusted Tenant root and fixed business date.
The public fixture key contains bytes 00 through 1f; it is deterministic test
material. Generated runtime setup installs the actual SQLite allocator.

Each profile covers creation, provider failure followed by same-object retry,
immutable persisted identifiers, rejection of an invalid supplied identifier,
missing key/root behavior, consecutive allocation and a changed business date.
The permuted model saves a Document and Entry graph. Typed generated lookup
reads the persisted identifier. Complete pending changes, versions, findings,
Fix evidence, Policy plans, audit payloads, business rows and allocation rows
remain in the observations. Retry retains the assigned number and does not
advance its allocation row again. The explicit legacy profile works without a
key; the default profile reports the missing capability.

Two generator defects were repaired before qualification:

- A valid model named Record shadowed the runtime Record alias in generated
  JSON declarations. Generated runtime value containers now use
  `::teaql::Record`; the modeled type and metadata keep their original names.
- The generated `require_value` helper assumed every error exposed
  `to_string`. It now also accepts the existing string error carrier used by
  generated Business-ID constructors. Other error rendering keeps its previous
  path.

The observer uses an explicit alias for the modeled Record when both namespaces
are imported. No generated artifact was hand-edited. Runtime production
sources, dependencies and approved compatibility exceptions remain unchanged.

Evidence is retained under
`measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_generated_business_id_typed_columns_original.json` and its worker receipt
  contain the fresh original compiler execution, complete source/artifact
  identities and successful owned-directory cleanup.
- `m6_generated_business_id_typed_error_emission.json` and
  `m6_generated_business_id_typed_error_native.json` bind the corrected emitted
  sources to successful C++ compilation, execution and exact complete results.
- Ordinary and optimized `m6_generated_business_id_oracle_controls` receipts
  each reject 64 corruptions through direct and imported helpers. They cover
  source/artifact binding, profiles, constructors, pending state, retry, dates,
  allocation rows, missing capabilities, findings and governance.
- The first original observer incorrectly referenced a non-exported direct
  rusqlite crate and treated an owned optional state as a borrowed optional.
  The failed receipt and exact observer preimage remain retained. The corrected
  observer reads every modeled SQLite column through its actual typed API.
- Initial C++ failures, generator/observer preimages and the separate corrected
  emissions remain retained. Nineteen focused Java tests passed for protocol
  naming, metadata, compiler transport and JSON-input contracts. The subsequent
  string-error template correction is exercised by the final native workflow.

This is native integration evidence. It does not claim a new sanitizer,
installed-consumer, named-module or device run. Inherited/configured graphs,
remaining generation options and full M6/M7 delivery continue under
[the governed graph plan](m6_governed_graph_completion_plan.md).
