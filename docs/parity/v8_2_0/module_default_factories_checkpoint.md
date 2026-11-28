# Destination-owned module defaults

Native, selected ASan/UBSan and actual importing integration pass for the
corrected factory implementation. The complete current native M5 union passes
168/168; the separate reopened-exit audit records its full requirement closure.
Complete M6/M7 and the overall migration remain open.

## Resulting behavior

RuntimeModule stores allocator-owned default registration descriptions. Applying
one constructs its default Checker, typed adapter and Behavior in the receiving
UserContext. Independent receiving Contexts own independent resources. The
generated factories use these runtime entry points through thin adapters;
metadata, schema/bootstrap, Checker/Behavior dispatch and message rendering
retain their existing independent owners.

Explicit registrations retain their declared borrow lifetime. They replace a
preceding default for the same entity, and a later default replaces the explicit
entry. A User-owned custom resource cannot gain Global lifetime through a
module copy. Explicit Checker registration reads the entity name once, matching
the locked original registry contract; removing a default factory does not call
the application getter again.

## Source and evidence

Four production owners change: RuntimeModule registration/copy, module
application, and private Checker/Behavior registry support. The source inventory
remains 497. `module_factory_predecessor.json` preserves the complete preceding
map and four preimages. The initial candidate, callback correction and final
`module_factory_override_candidate.json` remain separate, with exact source and
guard preimages. Historical candidates and receipts are not rewritten.

All receipts below are under
`measurements/migration/2026_11_23_rust_8_2_0/`.

- The original four-factory worker compiles and executes unchanged Rust 8.2.0
  with Generator 4.3.0. Its complete passive artifact equals the C++ artifact.
  The configured model includes labels in three languages, a fourth-language
  fallback, list classifiers, explicit aliases, PascalCase wire names and an
  inherited entity.
- `module_factory_override_generated_native.json` and
  `module_factory_override_generated_sanitize.json` match all 32 factory,
  assembly and language scenes. Each retains six complete findings before and
  after supplying-module destruction, plus four retained-language snapshots:
  408 findings per profile, including human text, Debug and three wire profiles.
  All 153 warning codes match in order and multiplicity.
- `module_factory_override_runtime_native.json` and
  `module_factory_override_runtime_sanitize.json` test actual source deletion,
  explicit Global retention, independent receiving resources, last-registration
  precedence, one entity-name callback through both registration overloads, and
  refusal to promote User borrows. User blocks are reclaimed after close.
- `module_factory_override_import_identifiable.json` executes both factory
  templates through an actual `import teaql_runtime` consumer, including real
  Checker mutation and independent Behavior state after source Context deletion.
  The first minimal fixture lacked `id_value()`; the corrected fixture satisfies
  the existing IdentifiableEntity contract without changing runtime code.
- `module_factory_override_module_native.json`,
  `module_factory_override_module_sanitize.json` and
  `module_factory_override_module_modules.json` retain all 120 complete preceding
  module observations at the final production map.
- `module_factory_override_graph_native.json` and
  `module_factory_override_graph_sanitize.json` repeat all twelve complete
  generated graph records through the updated factories, including Policy,
  Fix/Check, rollback and committed audit-delivery failure.
- The final source controls reject 54 corruptions per Python mode, generated
  findings/artifact/warning controls reject 68, active binding controls reject
  24, and the exact M5 native selection rejects 18. Direct and imported valid
  and invalid inputs are exercised in ordinary and optimized Python.

The first new observer used an unavailable JSON helper and a provisional
Behavior factory name; their failed compiler receipts and exact observer
preimages remain retained. The first validator omitted finding IDs from its
expected row keys; its correction preserves those original IDs. The original
integrated failure at `with_checkers/into_context/en` demonstrates the actual
ownership gap. The preliminary module build was stopped only in its verified
task-owned process group before the callback correction; final import evidence
must use the corrected source. No other session was signalled.

## Stage boundary

The [reopened M5 audit](m5_checker_message_exit_audit.md) reconciles its full
requirement matrix with this component and the current 168-test native union.
Generation remains a development step. Keep the remaining
inherited/configured graphs, Business IDs, transactions, request/E/JSON options,
installed/module consumers and final M6/M7 delivery open under
[the governed graph plan](m6_governed_graph_completion_plan.md). No new dependency,
compatibility exception, publication or physical-device claim follows here.
