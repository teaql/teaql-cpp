# Current progressive Query and Expression Assist checkpoint

This continues the [progressive Assist plan](m6_progressive_assist_plan.md).
References remain Rust 8.2.0 and Generator 4.3.0 at the exact locked commits.
The component index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_progressive_assist_checkpoint.json`.
Complete source/configuration/Assist reconciliation and M6/M7 remain open.

## Progressive delivery

Current Query actions now contain the already rendered API guide for that model,
with local field/action links, plus the common request contracts. Agents can find
the model's actual predicates, projections, relation selection, inheritance,
matching, statistics, intent and execution contracts without loading every
entity's API into the same context. Fragment links to the shared dynamic-JSON
rules retain their explicit index destination. The guide explains the qualified
explicit/default Top-N boundary and the distinction between ordinary aggregates
and complete-filter facet membership counts.

Current Expression actions include complete model-derived `tryEval` functions
for every emitted getter. Reverse collections additionally have complete size,
first-child ID and indexed-child ID examples. Model-bound encode/decode examples
use the same generated naming profile and the installed Context codec. The
shared E/JSON guide preserves Value/NULL/NotLoaded, loaded-empty collections,
explicit destination retention, structured diagnostics, scalar wire shapes and
the distinction between decoded presentation and authoritative loading.

`to_wire(memory)` returns the native WireNotLoadedDiagnostic record; its
`instance_path` is the JSON Pointer. Runtime protocol names retain snake_case,
while generated and example application methods use lowerCamelCase. The Tool
availability page names the current Rust reference while retaining the separate
versioned Tool package boundary and `MISSING_ASSIST` behavior.

| Locked Assist responsibility | Current delivery and evidence |
| --- | --- |
| Bounded typed Q, one trusted Context and staged intent | Complete query action; actual minimal identity query executes on SQLite. |
| Model/field-specific predicates and relation selections | Model-scoped rendering reuses the generated index and links existing field pages. |
| Criteria alternatives, independent ID membership and inherited readonly views | Current common/model guide preserves the qualified leaf/family distinction and native view rules. |
| Facet membership versus ordinary aggregates | Current Query prose retains complete-filter membership, field-derived reverse counts, CompactRow alias reads and missing-alias semantics. |
| Value, NULL and NotLoaded E terminals | Complete eval/tryEval examples; actual sparse reads verify structured and throwing failure without SQL. |
| List size, first and indexed access | Complete emitted functions execute on a selected graph; an out-of-range loaded read remains empty success. |
| Typed JSON and model naming | Complete Context encode/decode functions execute for sparse/full entities; omission remains NotLoaded. |
| Scalar wire constraints and input authority | Current E prose preserves strict scalar shapes, errors and presentation-only decode authority. Broader configured-field coverage remains separately required. |

## Source and generated-code boundaries

The producer keeps guidance state local to one generation call. Entity and common
contracts reuse the existing index rendering rather than introducing another
query/E implementation. All 497 C++ production owners remain unchanged.

Current selection uses the compiler-qualified reference branch. The legacy
branch retains the prior basic actions and Tool wording. Focused Java regression
passes five tests, including exact SHA-256 checks for representative historical
Query, Expression and Tool pages, native naming and current structured/list/JSON
delivery. Existing legacy progressive-generation tests also pass.

Actual emitter replays use the sealed ordinary and inherited original compiler
facts. They are development emitter replays, not fresh original compiler jobs.
Both SDKs preserve every generated implementation byte. Changed files are the
current Query/Expression action pages, Tool wording and marker bookkeeping.
Field pages, the full index, library boundaries and runtime adapters retain their
previous bytes. Generated SDKs are never hand-edited.

The complete emitted C++ blocks are extracted without body edits: 52 ordinary
and 45 inherited documents, with 26 explicit create/update callback-template
instantiations. Both sets compile against the pinned native runtime. The
ordinary process actually executes Query, scalar/list E, diagnostics and typed
JSON. The inherited process establishes compilation of every action, not a new
inherited persistence execution claim. Final prose-only refinements preserve
all of those compiled C++ blocks byte for byte.

The existing extractor passes six valid direct/imported checks and rejects eight
malformed-fence/text-only-field corruptions under ordinary and optimized Python.
Generated relative links are checked separately. No Python gate implementation
changes. The first ordinary probe assumed a JSON return from `to_wire`; its exact
failed source and compiler result remain retained. A link-check fixture also
mistook a C++ lambda for a Markdown link; the corrected check excludes fenced
code. Neither failure is relabeled as runtime or generated implementation parity.

## Remaining qualification

This component improves progressive delivery for qualified Q/E mechanisms. It
does not complete every configuration/field/alias combination, every action or
runtime-customization responsibility, a public Assist deployment, the inherited
pending decisions or final generated installed/module/package acceptance.
Those requirements retain their existing M6/M7 owners. Source/configuration
inventory, broader guidance completeness, historical SQL routing and portable
evidence remain required. No new sanitizer, MIPS, physical-device or release
claim is made for this guidance-only runtime continuation. Pinned formatting,
source catalogs and task-owned artifact cleanup are indexed separately.
