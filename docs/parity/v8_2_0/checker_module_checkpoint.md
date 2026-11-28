# RuntimeModule presentation model checkpoint

The passive presentation model now follows RuntimeModule assembly into
UserContext. This component passes native, selected ASan/UBSan and actual
`import teaql_runtime` comparisons against unchanged locked Rust 8.2.0.
The migration and the reopened M5 exit remain incomplete pending generated
metadata and full graph acceptance.

## Behavior and ownership

The change is limited to two production owners: `module.hpp` stores and copies
the optional model, and `schema.cpp` installs a managed destination copy after
entity JSON metadata and before language. All preceding installation steps
remain in order. A supplied model replaces the Context model; an omitted model
preserves it. Explicit model merge remains a separate operation.

The module owns its model value in its explicit allocation domain. Installation
copies into the receiving Context, because replacing a module's embedded
optional value would invalidate a borrow of that value even while the module
object remains alive. Captured findings retain their original presentation after
later module/model replacement. Global and sibling copies carry independent
nested strings and aliases, with explicit Global reference rebinding.

## Evidence

All receipts are in `measurements/migration/2026_11_23_rust_8_2_0/`.

- `checker_module_public_original_worker.json` records 120 complete original
  scenes across fifteen languages. Apply, into_context, clone, builder
  replacement, omitted/empty/partial models and explicit merge retain whole
  findings, three wire profiles, Debug, warning order, metadata markers,
  renderer requests and model revisions.
- `checker_module_native.json`, `checker_module_sanitize.json` and
  `checker_module_modules_corrected.json` match all 120 original records.
  The importing consumer includes only standard headers before its module import.
  Its first compile exposed a missing standard `<map>` include; the exact
  include-only source transition and failed receipt remain retained.
- `checker_module_lifetimes_native.json` and
  `checker_module_lifetimes_sanitize.json` verify actual source Context deletion,
  builder replacement, explicit module destruction, sibling/Global retention,
  Global rebinding and release of every User block. Installed models remain valid
  after the module that supplied them is destroyed. Leak scanning is disabled.
- `checker_module_completion_ctest.log` records the rebuilt existing RuntimeModule
  integration consumer passing `runtime_generic_completion_contracts`.
- Source controls reject 50 corruptions in each Python mode; original-observation
  controls reject 40 in each mode. Both exercise direct and imported helpers.
  The initial negative fixture reversed a single-profile list, which changed
  nothing; the corrected fixture actually duplicates that profile. The validator
  is unchanged and the failed control attempt remains retained.
- Fourteen active consumers change only their source-guard import through retained
  preimages. Binding controls reject 24 corruptions per mode across 716 inputs.

`checker_module_predecessor.json` retains the complete preceding 497-owner map
and both production preimages. `checker_module_candidate.json` freezes the two
reviewed changes. The final checkpoint binds current sources, observers, controls
and receipts. No new runtime dependency, ownership domain or compatibility
exception is introduced.

## Next delivery

Follow [the generated model plan](m6_checker_model_generation_plan.md): emit
source-defined metadata, compare the complete artifact with the locked
generator's recorded hash, and install it through all four generated module
factories. Then replay all twelve generated graph Save cases and continue the
remaining inherited/configuration, installed/module and M6/M7 acceptance work.
