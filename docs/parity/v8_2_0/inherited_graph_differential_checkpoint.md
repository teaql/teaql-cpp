# Governed inheritance graph differential with an explicit exception

This is a historical intermediate source point. The
[current continuation](inherited_graph_admission_checkpoint.md) restores the
stricter M2 recovery-admission boundary. The Policy-order change below was an
implementation mistake and does not supersede that contract. Retained receipts
and hashes describe this intermediate implementation.

This continues the [selected Save checkpoint](inherited_graph_save_checkpoint.md)
and follows the [shared observation plan](inherited_graph_differential_plan.md).
The locked Rust runtime is 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`; Generator 4.3.0 remains the
delivery target. This checkpoint qualifies the selected common corpus with the approved exception.
Complete I3/M3, generated C++ delivery and the M0–M7 goal remain open.

The common corpus contains 24 workflows and 108 Save observations. It exercises
real SQLite creation, static parent and child views, no-op and edited Save,
partial/stale rejection, deletion, recovery, business repair, Checker rejection,
Policy denial and retry, deep inherited edits, and a late graph-write failure
followed by retry of the retained graph. Quoted and Unicode strings are data.
Observers delegate business behavior to their runtime owners and independently
inspect the physical tables. Rust production source, manifests and locks remain
unchanged; its standalone observer uses the existing generated fixture.

The comparison retains 93 exact matches and fifteen observations accepted under
[`RECOVERY_NUMERIC_REPRESENTATION_FIX_8_2_0`](recovery_numeric_representation_fix_exception.md).
The user explicitly chose C++ business-change semantics: unchanged recovery does
not run business Fix merely because the source SQLite snapshot represents an
unsigned field as I64. All remaining physical rows, versions, typed views, Policy
plans, rejection boundaries and safe audit payloads agree under the model
projection. The comparator checks the exact fifteen scenario/step identities and
both callback lists; it cannot hide missing/extra callbacks or another difference.
Earlier unresolved 93/108 results and their strict-gate failures remain historical
evidence, with their original source preimages retained. New qualified receipts
must distinguish exact observations from accepted exceptions.

The projection excludes only Checker presentation text and the source fixture's
`student_capacity` and `school_type` findings, which have no counterpart in the
handwritten C++ model. Non-Checker error text and unknown findings remain checked.
The original diagnostic sequence admits one exact excluded telemetry SDK notice,
two exact generated bootstrap notices per workflow, and six exact label fallback
notices at their expected positions. Raw diagnostics remain retained. Extra,
missing or reordered diagnostics are rejected. Both observers use the public safe
audit sink; no private original sink is exposed by modifying source.

Three production owners changed. `RawAuditEvent::map_field_names` maps all audit
collections with Context allocation and preserves colliding aliases, including
collision chains. Entity data-service delivery translates physical foreign-key
names to model properties before attaching privacy metadata. Ledger Policy
planning stops adding an early Recover-version guard absent from the locked
source. The ledger execution preflight still rejects invalid recovery versions;
allowed invalid requests roll back without entity reads or writes. A denied
Policy runs before transaction creation. Ordinary graph planning retains its
earlier recovery check. Regression checks cover both paths, exact reviewed
versions, denial precedence, zero entity effects and retained retry intent.

The handwritten model fixture now declares inherited relations, required fields,
shared property order and the production typed Checker/Fix adapter explicitly.
The runtime-state bridge already had a LedgerEntity fallback; absence of an
explicit `runtime_state_any` hook was not evidence that a ledger path was skipped.
These fixture corrections do not qualify Generator 4.3.0 output.

The original execution evidence is retained in
`inherited_graph_differential_original_intent/` under
`measurements/migration/2026_11_23_rust_8_2_0/`. Earlier compile/observer failures,
the rejected early audit comparison, and the recovery-admission regression remain
diagnostics. An audit comparison run after a failed build used an older executable
and is explicitly excluded from acceptance. Verification of this checkpoint must
use the final successfully completed build and its recorded hashes.

Final native and ASan/UBSan selections each pass 47/47 CTest entries: the nine
selected graph contracts, audit mapping, recovery, version, snapshot and lifecycle
regressions, two existing event contracts, and four registered shared differential
and corruption-control entries. The shared candidate records preserve all 108
observations under each profile. The pinned formatter checks 2008 handwritten
C++ files.

Ordinary and optimized Python controls retain 108 valid source observations and
reject 27 malformed receipt cases, seven semantic corruptions, five diagnostic
corruptions and eight exception corruptions. An invalid receipt cannot start the
candidate process. Full source transition replay, current native/sanitizer results and exact artifact cleanup
belong to this checkpoint's separate measurement receipts. Leak scanning stays
disabled. No MIPS, physical device, generated artifact or installed-consumer
acceptance is claimed. Retain the explicit exception while completing the
remaining runtime, metadata, delivery and historical-routing exits before
closing M3/M0–M7.
