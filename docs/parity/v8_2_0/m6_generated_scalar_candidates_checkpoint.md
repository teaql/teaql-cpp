# Current scalar and temporal candidate checkpoint

All 376 historical scalar-candidate inputs now match fresh Generator 4.3.0 /
Rust 8.2.0 observations in native C++. Comparison retains the complete Q filter,
decoded rows, explicit target loading/value, errors and SQL parameter/intent
diagnostics. No historical expected results are reused. The separate actual-bool
compiler refusal remains an explicit source boundary.

## Model and effective coverage

The combined Document/Tenant model retains eight authentic type/candidate
declarations. Each scene preserves its original target-field database values;
companion fields receive explicit valid fixture values. The gate reconstructs
all input ancestry and verifies every generated fixture row against its source.

Normal queries keep identity, name, Tenant ID and the original target field;
companion fields are unselected. Minimal queries retain the source's minimal
projection. This isolates each historical one-field contract while using the
complete current metadata model.

| Branch | Scenes | Returned rows | Loaded target values | Error scenes |
| --- | ---: | ---: | ---: | ---: |
| Text | 52 | 108 | 54 | 0 |
| Integer | 52 | 108 | 54 | 0 |
| Nullable integer | 52 | 92 | 46 | 0 |
| Number / Decimal | 44 | 68 | 34 | 0 |
| Double | 44 | 68 | 34 | 0 |
| Date | 44 | 34 | 0 | 18 |
| Timestamp | 44 | 72 | 36 | 0 |
| Historical `boolean` token | 44 | 68 | 34 | 0 |

The current compiler identifies the last token as String; it is not actual Bool
coverage. Number uses rust_decimal, Date uses NaiveDate and timestamp uses the
runtime Timestamp type. All 618 returned rows and 292 loaded targets remain in
the receipt. Minimal unloaded targets remain distinct from actual NULL.

## Preserved source boundaries

The locked generated Date field rejects the SQLite Text value in 18 scenes.
The remaining Date observations are minimal or empty results; this checkpoint
does not claim a successful loaded Date. C++ matches the complete error behavior.
Do not generalize this fixture outcome to every runtime Date capability.

A separate fresh `bool(candidates=true,false)` model fails in the original
generator's compiled request code: two calls each to missing `with_choice_is`
and `with_choice_is_not`, all E0599. The current gate retains the exact four
errors, actual compiler exit and unchanged SDK identities. It publishes no C++
source from that refusal and uses no failed crate as a runtime oracle. Ordinary
bool fields without these explicit candidate declarations retain their separately
qualified support.

The initial mixed-model observer selected all eight fields. Its 376 records
matched, but the unrelated Date error blocked normal reads for other branches.
That narrow boundary remains retained. The corrected observer isolates the
original target projection and records its actual value and loading flag before
the complete comparison is accepted. The first corruption-control attempt also
retains its empty-row indexing failure and exact predecessor; active controls
choose a genuinely populated observation.

## Evidence and remaining scope

Ordinary and optimized Python each reject 84 corruptions through direct and
imported helpers. Controls cover bindings, input/model/SQL ancestry, target and
companion data, trees, rows, loading, SQL intent/parameters and unrelated compiler
failures. Comparison performs no value, type, field-name or diagnostic
normalization.

Receipts are under `measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_generated_scalar_candidates_projected_original.json` and its worker retain
  the fresh complete original execution. `m6_generated_scalar_candidates_emission.json`
  seals the unchanged model's C++ implementation reused by both observer scopes.
- `m6_generated_scalar_candidates_projected_native.json` retains the complete
  successful target-isolated native comparison.
- `m6_generated_scalar_bool_original_worker.json` retains the exact actual-bool
  source refusal. The initial metadata and mixed-field executions remain separate.
- `m6_generated_scalar_candidates_projected_oracle_controls.json` and its
  optimized counterpart qualify the active unconditional validators.
- `m6_generated_scalar_candidates_checkpoint.json` binds final sources, complete
  observations, source boundaries and task-owned artifact cleanup.

Runtime and generator production owners are unchanged in this component. No new
dependency or compatibility exception is introduced. This native checkpoint does
not qualify wall-clock sample recipes, configuration carriers, topology,
sample-progress logging or installed/module delivery. Those remain required by
the [full continuation plan](m6_constants_candidates_sample_plan.md) and M6/M7.
