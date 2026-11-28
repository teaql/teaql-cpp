# M1 runtime exit: correctness foundations

The full eight-row [M1 requirement audit](m1_foundation_audit.md) now has its
remaining historical observer-routing exit qualified by
[the active routing checkpoint](historical_query_active_routing_checkpoint.md).
Rust remains fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`; no source
branch, old expected output or historical qualification is relabeled.

| Requirement | Complete evidence boundary |
| --- | --- |
| Fallible IDs, zero/exhaustion and terminal state | Complete original Context SPI observer: 24 sequences / 456 steps, original component tests and current ID/concurrency/admission checks. The old wrapping-counter corpus stays historical. |
| Reservation before entity construction | Locked generator order and corrected runtime `newEntity` caller use canonical `ENTITY_NAME` before construction. Seven creation cases and current query/ledger checks cover failed construction, model diagnostics, bindings and allocation state. New emission remains M6. |
| Trusted Context roots and joined identity | Initial root admission plus later M2 recovery/post-Fix, M3 family-root/inherited storage and M4 canonical/native owner mapping qualifications close the early partial boundaries. Rejections occur before protected I/O. |
| Exact scalar/finalized payloads | Core/Checker/SQL representability, signed modeled width, Boolean/NULL/omission rules and M2/M4 final-plan/admission/Policy consumers retain distinct source owners. Old decoder cast expectations remain historical; current typed SQL/Decimal cases execute on 8.2.0. |
| Binary and model-owned JSON | Original Binary/traversal/codec tests and all 732 public JSON observations, with current native/lifetime/import evidence, strict keys/aliases/scalars/Base64 and explicit Context copies. Generated definitions remain M6. |
| Request-owned intent and failure order | Complete 618 Core and 204 envelope/SQL observations, later helpers, actual/diagnostic ancestry, population governance and M5 safe logging/observation. The approved nonfilter membership boundary remains explicit. |
| Query diagnostics and keys | All 135 complete Debug/key observations, real cache consumers, explicit retention/copies and lifetime checks; current query/diagnostic/key unit tests remain current. Native-width results do not establish another target width. |
| Navigation and actual imports | All 493 original observations, eight real SQLite governance/navigation cases, ownership checks and the separate unchanged-function export/import transition. Publication of new generated adapters remains M6. |

The Context/creation checkpoint's combined native run passes 137 checks against
twenty-one binaries. Later M3/M4/M5 runtime qualifications and the current
15-check helper selection retain their exact source maps and responsibilities.
The historical/current routing closure now passes 408 native and 306 module
entries, including fifteen current native and three current imported Context
checks. The three current query/diagnostic/key units also pass separately.
Historical receipt checks are not added to a current-runtime feature count.

The current production map remains all 479 inputs from the qualified Context
checkpoint with only the five already-qualified facade declarations added.
The routing work changes test/build selection and source/fixture qualification,
without changing a production function or reducing an abstraction. The later
M5 lookup correction stays confined to checks at their owning import scopes.

M1 runtime requirements are complete. M0's complete source/capability ledger,
M6 Generator 4.3.0 adapters/Assist/workspace delivery and M7 complete installed
runtime-generator qualification remain independent exits. This audit neither
promotes the active upstream lock nor publishes a release, and makes no GPU,
network, physical-router or new cross-architecture execution claim.
