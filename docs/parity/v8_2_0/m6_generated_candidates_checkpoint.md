# Current generated candidate workflows

All 388 historical candidate inputs now execute against the locked Generator
4.3.0 / Rust 8.2.0 pair and match separate native C++ execution. This completes
the candidate-input continuation in the
[constants and sample plan](m6_constants_candidates_sample_plan.md). The complete
type, configuration, constant topology, sample and delivery matrix remains open.

## Inputs and actual behavior

The current combined model replaces the historical Record/Platform fixture
roles with Document/Tenant and populates its required quantity and active
fields. The input ancestry is retained by hash and reconstructed in the gate.
Historical expected results are not reused: the original compiler produces all
current outcomes independently.

| Responsibility | Complete original/native cases |
| --- | ---: |
| Typed constant updates, loaded/unloaded reads, repeated assignment and shared copy views | 160 |
| Normal/minimal Q trees, positive/negative constant, scalar, literal-null and nullability filters, repeated composition | 128 |
| Actual SQLite positive/negative candidate and NULL filtering | 64 |
| Audited Save, no-op, partial-view admission, stale and provider failure | 36 |

Every complete record is compared. Structured E failures retain human text and
all wire locations, paths, suggested loading guidance and rendered expressions.
Save records retain returned values, findings, pending status and every column
in all five physical tables before and after execution. Both the explicit human
Person predicates and non-human Document predicates compile and execute.

The only observation adaptation is the four declared C++ application method
spellings in E diagnostic renderings. Raw Rust observations remain separate.
Field names, locations, errors, Q trees, projections, values, versions, ordering
and JSON scalar types are not normalized.

## Demonstrated generator correction

The first complete native comparison found 3,780 differing leaves in 540 unloaded
candidate E diagnostics. All were the storage key `status_id` appearing where
the original diagnostic uses the business property `status`. Other observations
already matched.

The generator now uses the centralized canonical property naming function for
the current candidate diagnostic path. Loaded-state checks and value access
continue to use the storage key, matching their separate source responsibilities.
The historical generation branch retains its previous path. No runtime/kernel
implementation changes were needed.

Fresh emission changes six candidate method bodies in `expressions.hpp` and the
generated source manifest. Every other generated implementation is byte-identical.
All 497 qualified runtime production owners remain unchanged. The corrected
emission compiles and matches all 388 complete original records under the
ordinary default Context limits and a null default PMR resource.

The selected 22 Java tests pass. An existing JSON test still expected the
unqualified `Record` return type superseded by the earlier generated Business-ID
fix. Its assertion now requires `::teaql::Record` and explicitly forbids the
obsolete unqualified spelling. The initial observer descriptor-borrow correction,
fixture SQL-name collision, failed producer getter attempt and stale assertion
remain in source preimages and failure logs; none is relabeled as a passing run.

## Admission and artifact evidence

Ordinary and optimized Python each reject 62 altered inputs through direct and
imported validators. Controls include changed bindings, missing/reordered cases,
changed E/SQL/Save data, changed historical input hashes and altered ancestry.
They verify that only the declared E method spellings change between raw and
C++-native expectations.

Receipts are under `measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_generated_candidates_full_storage_original.json` and its worker retain the
  fresh complete original execution.
- `m6_generated_candidates_expression_fixed_emission.json` and
  `m6_generated_candidates_expression_fixed_native.json` retain corrected
  generation and the full successful native comparison.
- `m6_generated_candidates_expression_transition.json` verifies exact producer
  and emitted-body changes; the previous failed comparison is retained.
- `m6_generated_candidates_oracle_controls.json` and its optimized counterpart
  qualify both validator paths and complete input ancestry.
- `m6_generated_candidates_checkpoint.json` binds current observers, gates,
  producer sources, test results and artifact cleanup.

No compatibility exception, sanitizer, module, installed-consumer or physical
device qualification is introduced by this component. Continue nullable constant
assignments, remaining scalar/temporal and configuration recipes, topology,
inherited/Business-ID samples, progress logging and complete M6/M7 delivery.
