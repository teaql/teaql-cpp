# Runtime measurements

This directory stores measured build and runtime observations, their source
checkpoints, configuration, and supporting evidence. Each dated record is a
snapshot of a particular experiment. It is not an automatic claim about the
latest source revision or every device in the same architecture family.

The Rust 8.2.0 migration evidence is delivered through three immutable compressed
snapshots and their [catalog](../docs/parity/v8_2_0/evidence_catalog.json). The
complete 27,489-file tree retains 9,263,611,024 original bytes, with 385,933,595
bytes of compressed objects. Every snapshot and a complete combined restoration
have passed verification. The [delivery report](../docs/parity/v8_2_0/m7_portable_evidence_plan.md)
and [final receipt](../docs/parity/v8_2_0/evidence_finalization_receipt.json) retain
the cutoff, hashes and cleanup results.

Before development configuration or gates that use those files:

```bash
python3 scripts/evidence_catalog.py verify --catalog docs/parity/v8_2_0/evidence_catalog.json
python3 scripts/evidence_catalog.py prepare --catalog docs/parity/v8_2_0/evidence_catalog.json --root .
```

The raw `migration/2026_11_23_rust_8_2_0/` tree is ignored by Git and remains
available locally. Preparation preserves an existing modified tree and reports
the mismatch. Stored absolute paths continue to describe the original runs;
restoration does not rewrite observations or rerun an original runtime. Runtime
consumers do not require this development evidence.

| Target | Experiment | Recorded date | Evidence |
| --- | --- | --- | --- |
| Native headers/modules and MIPS/QEMU | D5 source-scoped integration: native 1,759/1,759 with separate affected follow-ups, module 897/897 and MIPS/QEMU 755/755; installed Graph/JSON consumers pass; D1/D2 and baseline handoff remain open | 2026-11-28 | [Integration report](../docs/parity/v8_2_0/m7_test_execution_plan.md) |
| Native C++, selected ASan/UBSan and locked Rust 8.2.0 | M6 parent execution: twelve exact publication records, two real SQLite timing cases with every statement matched, 25 affected native CTests and retained request/publication regressions; generated integration remains open | 2026-11-26 | [Parent execution checkpoint](../docs/parity/v8_2_0/m6_parent_execution_publication_checkpoint.md) |
| Native C++, selected ASan/UBSan and locked Rust 8.2.0 | Partial M3 joined metadata/schema/reads: 349 exact observations and nineteen original tests; twelve new checks, expanded native 98/102 with four historical failures, sanitizer 57/57 | 2026-11-25 | [Joined inheritance checkpoint](../docs/parity/v8_2_0/joined_inheritance_checkpoint.md) |
| Native C++, selected ASan/UBSan and locked Rust 8.2.0 | Partial M3 Decimal SQL/schema and typed rows: 584 exact observations, seven original tests; native 66/67 with one retained unmigrated historical executor failure, sanitizer 36/36 | 2026-11-25 | [Decimal integration checkpoint](../docs/parity/v8_2_0/sqlite_decimal_integration_checkpoint.md) |
| Native C++, focused ASan/UBSan and locked Rust 8.2.0 | Partial M3 exact SQLite Decimal callbacks: final 233/233 after a qualified negative-display correction, four original tests, 37 native and eighteen sanitizer checks; growing intermediates, interruption and native allocation-failure cleanup | 2026-11-25 | [Exact Decimal checkpoint](../docs/parity/v8_2_0/sqlite_decimal_kernels_checkpoint.md) |
| Native C++, focused ASan/UBSan and locked Rust 8.2.0 | Partial M3 SQLite moments/bitwise kernels: 199 exact observations, seven original tests, 26 native and ten sanitizer checks; lazy registration, retry/error order and native cleanup | 2026-11-25 | [SQLite kernel checkpoint](../docs/parity/v8_2_0/sqlite_statistical_kernels_checkpoint.md) |
| Current native/module configurations and strict historical receipt reuse | Partial M0/M7 logging routing: 69 native and 75 module-profile checks; nine native/five module historical routes, current unit aliases, exact independent shared-row preservation and failed-fixture admission controls | 2026-11-25 | [Dedicated logging routing](../docs/parity/v8_2_0/historical_logging_routing_checkpoint.md) |
| Native C++ and locked Rust 8.2.0 | Partial M5 human SQL formatter: initial 206/315, final 315/315 exact observations after correcting the empty business trace field; 49 current checks and ordinary/optimized controls; historical routing remains open | 2026-11-25 | [Human SQL formatter checkpoint](../docs/parity/v8_2_0/human_sql_formatter_checkpoint.md) |
| Original C++ 0.1.0 native and named modules / Rust 5.0.6 | Partial M0/M7 historical logging: 11 native and 8 module checks, unchanged source/expectations, complete post-link and executed-command bindings; strict ordinary/optimized cache controls; current routing remains open | 2026-11-25 | [Historical logging checkpoint](../docs/parity/v8_2_0/historical_logging_checkpoint.md) |
| Native C++ and focused ASan/UBSan | Partial M5 LogManager lifetime qualification: 44 checks per profile, actual User/Global final records and upstream reclamation, seven controlled writer-close rejections, owner-thread enforcement and retained public corpora | 2026-11-24 | [LogManager lifecycle checkpoint](../docs/parity/v8_2_0/log_manager_lifecycle_checkpoint.md) |
| Native C++, focused ASan/UBSan and locked Rust 8.2.0 | Partial M5 standalone logging: 60 exact public observations, 24 retained Context observations, four original tests and 11 current checks per candidate profile; failed default-cache state preserved, old logging gates still require migration | 2026-11-24 | [Standalone logging checkpoint](../docs/parity/v8_2_0/standalone_logging_checkpoint.md) |
| Native named modules and relocated header/module SDK consumers | Partial M5/M7 HTTP/storage delivery: 11 producer checks, 416 shared observations, 11 checks and 416 observations per installed frontend; exact Context declaration move and Core boundary negatives | 2026-11-24 | [Module delivery checkpoint](../docs/parity/v8_2_0/optional_module_delivery_checkpoint.md) |
| Native C++, focused ASan/UBSan and locked Rust 8.2.0 | Partial M5 object-storage core: 236 exact public observations, three unchanged original tests, 100 checks per candidate profile, stream receipts/native cleanup and a qualified locale correction | 2026-11-24 | [Object-storage checkpoint](../docs/parity/v8_2_0/object_storage_checkpoint.md) |
| Native C++, selected ASan/UBSan and locked Rust 8.2.0 | Partial M5 mutable logger configuration: 84 new sequences, 499 retained public observations, 35 tests per profile and explicit allocation/concurrency contracts | 2026-11-24 | [Reconfiguration checkpoint](migration/2026_11_23_rust_8_2_0/README.md#runtimelogger-reconfiguration-checkpoint) |
| Native C++, selected ASan/UBSan and locked Rust 8.2.0 | Additional M5 logger boundaries: 149 new and 266 retained public observations, 26 tests per candidate profile; reconfiguration and Context integration remain open | 2026-11-24 | [Logger boundary checkpoint](migration/2026_11_23_rust_8_2_0/README.md#runtimelogger-boundary-checkpoint) |
| Native C++, selected ASan/UBSan and locked Rust 8.2.0 | Partial M5 RuntimeLogger component: 266 exact public observations, 31 original parent tests and 22 tests per candidate profile; Context/operation integration remains open | 2026-11-24 | [RuntimeLogger checkpoint](migration/2026_11_23_rust_8_2_0/README.md#runtimelogger-component-checkpoint) |
| Native C++, selected ASan/UBSan and locked Rust 8.2.0 | Public helper differential: 468 exact observations; SQLite membership: 20 exact and 12 corrected cases under an explicit source exception; 90 native and 78 sanitizer tests | 2026-11-24 | [Helper/membership checkpoint](migration/2026_11_23_rust_8_2_0/README.md#public-helper-differential-and-membership-policy-checkpoint) |
| Native C++, selected ASan/UBSan, modules and locked Rust 8.2.0 | Selected runtime-helper ownership: 82 native, 70 sanitizer, five import checks and seven unchanged original unit tests; helper differential remains open | 2026-11-24 | [Runtime helper checkpoint](migration/2026_11_23_rust_8_2_0/README.md#runtime-helper-request-ownership-checkpoint) |
| Native C++, selected ASan/UBSan, modules and locked Rust 8.2.0 | Selected QueryRequest ownership and SQL provenance: 68 native, 50 sanitizer, four imports, 204 matching public observations and 13 original tests | 2026-11-24 | [Request-envelope checkpoint](migration/2026_11_23_rust_8_2_0/README.md#queryrequest-and-sql-provenance-checkpoint) |
| Native C++, selected ASan/UBSan, modules and locked Rust 8.2.0 | Selected Core request headers and statistical population governance: 66 native, 58 sanitizer, four import checks and 618 matching Core observations | 2026-11-24 | [Request-tree checkpoint](migration/2026_11_23_rust_8_2_0/README.md#request-tree-and-statistical-population-governance-checkpoint) |
| Native C++, selected ASan/UBSan, modules and locked Rust 8.2.0 | Selected M3 statistical SQL executor: 35 native, 27 sanitizer, three import checks and 464 matching public-executor observations, including 412 real primitive SQLite executions | 2026-11-24 | [Statistical execution checkpoint](migration/2026_11_23_rust_8_2_0/README.md#statistical-sql-executor-checkpoint) |
| Native C++, selected ASan/UBSan, modules and locked Rust 8.2.0 | Selected M3 statistical SQL compiler/decoder: 51 native, 18 sanitizer, three import checks and 116 shared observations, including 98 real primitive SQLite executions | 2026-11-24 | [Statistical SQL checkpoint](migration/2026_11_23_rust_8_2_0/README.md#statistical-sql-compiler-and-decoder-checkpoint) |
| Native C++, selected ASan/UBSan, modules and locked Rust 8.2.0 | Selected M3 Core statistical planning: independent populations and owner bindings; 33 native, 17 sanitizer, two module checks, 27 original unit tests and 1,000 differential cases | 2026-11-24 | [Core statistical plan checkpoint](migration/2026_11_23_rust_8_2_0/README.md#core-statistical-plan-checkpoint) |
| C++ 0.1.0 historical native/module replay and active 8.2.0 routing | Selected M0/M7 memory observer routing: original 10 native/8 module tests and 8,732 live C++ outcomes per frontend; current 26/11 routing checks with explicit historical receipt reuse | 2026-11-24 | [Historical observer replay](migration/2026_11_23_rust_8_2_0/README.md#historical-memory-observer-routing) |
| Native C++, ASan/UBSan and locked Rust 8.2.0 | Partial M5 SQL/audit/basic operation routing: 75 native and 75 sanitizer checks; 45 public routing sequences and explicit privacy/SDK boundaries | 2026-11-24 | [Routing checkpoint](migration/2026_11_23_rust_8_2_0/README.md#sql-audit-and-basic-operation-routing-checkpoint) |
| Native C++, ASan/UBSan and locked Rust 8.2.0 | Partial M5 Context logger assembly: eager defaults, checked injection, scoped options; 64 native and 64 sanitizer checks, 24 scoped constructor sequences and 94 retained LogManager outcomes | 2026-11-24 | [Context logger checkpoint](migration/2026_11_23_rust_8_2_0/README.md#context-logger-assembly-checkpoint) |
| Native C++, focused ASan/UBSan, modules and locked Rust 8.2.0 | Partial M3 public row engine: exact SUM/errors, COUNT DISTINCT and aggregate result processing; 18 native, 12 sanitizer, two import checks, 23 original unit tests and 1,114 differential cases | 2026-11-24 | [Public row-engine checkpoint](migration/2026_11_23_rust_8_2_0/README.md#public-in-memory-query-engine-checkpoint) |
| Native C++, targeted ASan/UBSan and original Rust 8.2.0 | Partial M1 Binary values, canonical Base64, native BLOB/dynamic storage and privacy; 53 native, 28 sanitizer and five original-reference checks | 2026-11-23 | [Binary checkpoint](migration/2026_11_23_rust_8_2_0/README.md#subsequent-binary-checkpoint) |
| Native C++, targeted ASan/UBSan and original Rust 8.2.0 | Partial M1 Context-root admission: prior/requested ownership, selected paths, callback lifetime and real SQLite rejection; 39 native, 14 sanitizer and 16 original tests | 2026-11-23 | [Context-root checkpoint](migration/2026_11_23_rust_8_2_0/README.md) |
| Native C++, targeted ASan/UBSan and original Rust 8.2.0 | Partial M1: ID reservation, creation and scalar admission; 25 native, 18 sanitizer and 51 original scalar tests; full migration remains open | 2026-11-23 | [Foundation migration evidence](migration/2026_11_23_rust_8_2_0/README.md) |
| Rust 8.2.0 and Generator 4.3.0 | Initial compatibility assessment from locked Rust 5.0.6; source/publication inspection, without runtime execution | 2026-11-23 | [Source review and delta inventory](upstream/2026_11_23_rust_8_2_0_review/README.md) |
| Native SQLite/core and locked Rust 5.0.6 generator | P0-P7 completion: 1103 native tests, 201 compiler cases, 403 Java tests; goal accounting, failure recovery and exact evidence hashes | 2026-11-21 | [Run report and structured record](generator/2026_11_21_cpp_generator_parity/README.md) |
| Native C++ and Java generator | Typed generated model/query/expression frontend, compiler rejections, real SQLite and selective sanitizer checks | 2026-10-11 | [Generator evidence](generator/2026_10_11_cpp_frontend/README.md) |
| Native Clang23 and targeted ASan/UBSan | Early SQLite adapter retirement, production regression coverage and active target graphs | 2026-10-10 | [Retirement evidence](maintenance/2026_10_10_sqlite_retirement/README.md) |
| Native Clang23, sanitizer and MIPS headers | M0-M5 final module release audit, qualified defaults and complete evidence | 2026-10-10 | [Final module release](modules/2026_10_10_module_release/README.md) |
| Native Clang23, matched Debug profile | Sequential complete/consumer build timings, child RSS and BMI sizes | 2026-10-10 | [Isolated measurements](modules/2026_10_10_module_performance/README.md) |
| OpenWrt GCC14.3/musl/MIPS74K under QEMU | Current header release 387/387, original examples, 427 dependencies | 2026-10-10 | [MIPS release](modules/2026_10_10_module_mips/README.md) |
| Native Clang23 source snapshot | Complete header/module clean and controlled incremental edit/restoration contracts | 2026-10-10 | [Build qualification](modules/2026_10_10_module_builds/README.md) |
| Native Clang23 ASan/UBSan | Complete imported selection, separate BMI configuration, leak scanning disabled | 2026-10-10 | [Module sanitizer checkpoint](modules/2026_10_10_module_sanitizer/README.md) |
| Native Clang23 and GCC16 header consumer | M5 installed SDKs, prefix relocation and independent consumers | 2026-10-10 | [Packaging checkpoint](modules/2026_10_10_module_packaging/README.md) |
| Local native Clang23 | M4 service cycle removal, canonical bodies, dependency graph and runtime ABI | 2026-10-10 | [Structural checkpoint](modules/2026_10_10_module_structure/README.md) |
| Local native Clang23 | M3 runtime/SQLite imports, all75 root contracts and canonical import examples | 2026-10-10 | [Runtime/provider checkpoint](modules/2026_10_10_module_runtime/README.md) |
| Local native Clang23 | M2 data-service/SQL interfaces, SPI and real SQLite import contracts | 2026-10-10 | [Service/SQL checkpoint](modules/2026_10_10_module_services/README.md) |
| Local native Clang23 | M1b memory/async/core production interfaces and import-only contracts | 2026-10-10 | [Module pilot checkpoint](modules/2026_10_10_module_pilot/README.md) |
| Local native workspace | Rust-shaped package moves, underscore names and unchanged production contents | 2026-10-10 | [M1a move checkpoint](modules/2026_10_10_workspace_move/README.md) |
| Local native, sanitizer and MIPS tools | Locked toolchain upgrade and real named-module probes | 2026-10-10 | [Upgrade checkpoint](toolchains/2026-10-10-upgrade/README.md) |
| Local Clang and repository inventory | C++20 modules risk assessment and isolated compatible time facade | 2026-10-10 | [Assessment and limited probe](modules/2026-10-10-assessment/README.md) |
| Native, ASan/UBSan and OpenWrt MIPS/QEMU | Six-stage final acceptance: complete regressions, live examples and requirement audit | 2026-10-10 | [Final report and evidence](parity/2026-10-10-stage6-final-review/README.md) |
| Netgear WNDR4300, MIPS 74Kc | Static and dynamic executable size comparison | 2026-10-05 | [Report and data](mips-wndr4300/2026-10-05-linkage/README.md) |
| Rust 8.2.0 migration | Telemetry operation/propagation activation, exact public observations and native/sanitizer regressions | 2026-11-24 | [Report and evidence](migration/2026_11_23_rust_8_2_0/README.md#telemetry-activation-checkpoint) |
| Rust 8.2.0 migration | Typed request observation, SDK-disabled logging, audited Save and native/sanitizer regression | 2026-11-24 | [Report and evidence](migration/2026_11_23_rust_8_2_0/README.md#classified-request-observation-checkpoint) |
| Rust 8.2.0 migration | Poll-scoped physical SQL telemetry, observed-write metadata and SQLite cursor cleanup | 2026-11-24 | [Implementation checkpoint](../docs/parity/v8_2_0/sql_statement_telemetry_checkpoint.md) |
| Rust 8.2.0 migration | Generated list observation, scoped identity and source-owned request suppression | 2026-11-24 | [Runtime checkpoint](../docs/parity/v8_2_0/generated_list_observation_checkpoint.md) |
| Rust 8.2.0 migration | Generated stream publication, cancellation ancestry and Context-close ownership | 2026-11-24 | [Runtime checkpoint](../docs/parity/v8_2_0/generated_stream_observation_checkpoint.md) |
| Rust 8.2.0 migration | Optional metadata statement factory and per-command mutation activation | 2026-11-24 | [Runtime checkpoint](../docs/parity/v8_2_0/metadata_statement_factory_checkpoint.md) |
| Rust 8.2.0 migration | Shared ordinary/dynamic stream capture decisions and first-poll diagnostic timing | 2026-11-24 | [Runtime checkpoint](../docs/parity/v8_2_0/stream_capture_decision_checkpoint.md) |
| Rust 8.2.0 migration | Shared buffered transaction-stream observations, optional extension defaults and Context-close cleanup | 2026-11-24 | [Runtime checkpoint](../docs/parity/v8_2_0/transaction_stream_observation_checkpoint.md) |
| Rust 8.2.0 migration | Shared safe SQL retention/export, request-tree privacy, numeric boundaries and explicit debug warnings | 2026-11-24 | [Runtime checkpoint](../docs/parity/v8_2_0/sql_diagnostic_privacy_checkpoint.md) |
| Rust 8.2.0 migration | Core HTTP values, trusted Context providers and shared native-safe cancellation | 2026-11-24 | [Runtime checkpoint](../docs/parity/v8_2_0/http_capability_checkpoint.md) |
| Rust 8.2.0 migration | Joined SQLite mutations, snapshots, rollback/retry and ordered diagnostic provenance | 2026-11-25 | [Selected write checkpoint](../docs/parity/v8_2_0/joined_mutation_checkpoint.md) |
| Rust 8.2.0 migration | Joined write suspension, failure, cancellation and Context cleanup across real SQLite leases | 2026-11-25 | [Lifecycle checkpoint](../docs/parity/v8_2_0/joined_mutation_async_checkpoint.md) |
| Netgear WNDR4300, MIPS 74Kc | SQLite numeric conversion and emulator configuration | 2026-10-08 | [Report and reproduction](mips-wndr4300/2026-10-08-sqlite-numeric/README.md) |

Reports use English, record exact bytes before rounded units, and distinguish
executable size from shared-library requirements. Emulator results and physical
device results must be identified separately. Do not infer latency, RAM use, or
compressed firmware size from executable file size.

Store structured results and enough configuration to interpret or reproduce an
experiment. Keep compiled executables, shared libraries, SDK archives, and build
trees in their ignored build locations; record their hashes and measured sizes
here. New experiments should use a new dated directory rather than overwrite
an earlier source checkpoint's results.

The readonly subtype foundation is recorded in
[migration/2026_11_23_rust_8_2_0/runtime_subtype_checkpoint.json](migration/2026_11_23_rust_8_2_0/runtime_subtype_checkpoint.json):
21/21 selected native and 21/21 ASan/UBSan checks, six original tests and 53 exact
shared observations. Source transition and disposable-original cleanup are
retained separately. Complete governed inherited graph Save and the full
migration remain open.


The [governed inherited graph Save checkpoint](migration/2026_11_23_rust_8_2_0/inherited_graph_save_checkpoint.json)
records nine SQLite contracts, 38/38 native and 38/38 selected ASan/UBSan checks and two
unchanged original lifecycle/recovery-list tests. It retains final sanitizer
qualification, initial fixture failures, the original deep own-field defect,
explicit C++ exception, source transitions and owned-output cleanup separately.
Generated delivery, a shared graph-Save corpus and complete M0-M7 remain open.

The [shared graph differential](../docs/parity/v8_2_0/inherited_graph_differential_checkpoint.md)
qualifies 24 workflows and 108 Save observations: 93 exact matches and fifteen
explicitly approved recovery Fix exceptions. New qualified results remain separate
from the earlier unresolved strict-gate failures and selected graph acceptance.
Build/check receipts, raw observations and cleanup remain retained. The complete
migration remains open.

The [current admission continuation](../docs/parity/v8_2_0/inherited_graph_admission_checkpoint.md) restores the previously
documented stricter M2 pre-Policy recovery guard. The earlier removal was an
implementation mistake, retained as intermediate evidence. The shared corpus
checks six exact admission-order exceptions within the fifteen Fix-affected
observations; 93 observations remain exact. Complete I3/M3 and M0–M7 stay open.

The [runtime diagnostic and snapshot foundation](../docs/parity/v8_2_0/runtime_state_debug_checkpoint.md) now matches 2,208
complete named-key runtime-state observations, without normalization. It adds
Context-owned shared original rows and real lazy materialization, with explicit
destination copies and four allocation/lifetime contracts. Full indexed metadata,
historical observer routing, module/installed consumers and every unfinished
M0–M7 exit remain required. The existing recovery exceptions remain in force.

The [historical entity-runtime routing checkpoint](../docs/parity/v8_2_0/historical_entity_runtime_checkpoint.md) now executes the
complete unchanged C++ 0.1.0 / Rust 5.0.6 closures, 10/10 per frontend, retaining
4,226 observations per frontend. Current routing passes 41/41 selected native
and 24/24 selected modules_native checks, with both shared Context unit binaries
remaining current. It preserves all unrelated available registration commands
and every preceding property/name; unbuilt unrelated module-profile header rows
remain explicitly without command/execution evidence. No production function or
historical expected output changes. Shared-guard migration, other historical
families, complete current module/installed delivery, M4 indexed metadata, M6
and all unfinished M0–M7 exits remain open.

The [immutable generated-symbol foundation](../docs/parity/v8_2_0/indexed_symbols_checkpoint.md) qualifies 32 complete
dictionary observations per native, imported-module and ASan/UBSan frontend,
with static lifetime admission, distinct ordered/hashable IDs and actual mixed
header/module identity. Native passes 31/31 plus two retained Core checks;
modules_native passes 8/8 and selected ASan/UBSan 3/3 with leaks off. Current
Debug/view/graph observations retain their existing scope and exceptions. Sparse
indexed values, ledger/descriptor binding, generated delivery and every
unfinished M0–M7 exit remain required.


The Rust 8.2.0 migration directory now retains the sparse `MutationValues`
checkpoint: 81 locked-crate sequences and 876 complete states per current
frontend, 90 native / 28 module / 16 sanitizer selected checks, and the complete
historical mutation fixture replay (7 native / 8 module checks, 2,048 observations
per frontend). See `migration/2026_11_23_rust_8_2_0/indexed_mutation_values_checkpoint.json`.
Source replay, scoped cleanup, failed initial selections and the unchanged old
SQLite NUMERIC expectation remain explicit; this is not full baseline acceptance.

The Rust 8.2.0 [generated identity/ledger checkpoint](migration/2026_11_23_rust_8_2_0/indexed_ledger_checkpoint.json)
records M4 S3's 176 shared sequences / 728 exact steps per frontend, ten unchanged
original Rust regressions and selected native/module/sanitizer closures of
102/12/44 checks. It retains explicit Context deletion, model admission,
source-transition replay and raw original/candidate receipts. Full M4 and M0–M7
acceptance remain open; see the [contract](../docs/parity/v8_2_0/indexed_ledger_checkpoint.md).

The Rust 8.2.0 [shared descriptor checkpoint](migration/2026_11_23_rust_8_2_0/shared_descriptors_checkpoint.json)
records canonical Context-owned descriptor data/handles and cached metadata delivery.
It retains four unchanged original Rust tests, 67 shared sequences / 281 exact
steps per frontend and selected 129/22/58 native/module/sanitizer checks. Raw
metadata diagnostics and storage identity are compared without normalization.
See the [runtime contract](../docs/parity/v8_2_0/shared_descriptors_checkpoint.md);
complete M4 and M0–M7 acceptance remain open.

The active 8.2.0 migration also records finalized mutation consumers and borrowed
preflight under `migration/2026_11_23_rust_8_2_0/finalized_consumers_*`; see
`docs/parity/v8_2_0/finalized_consumers_checkpoint.md`. Distinguish successful
current qualifications, explicit C++ adaptations and retained discovery attempts.
Requalified selected closures pass 184 native, 30 module/mixed and 83 sanitizer
checks; leak scanning is disabled. The initial lifetime failure and corrected
source retain distinct receipts. Complete M4 and M0–M7 remain open.

The subsequent pending dynamic-owner mapping uses the `dynamic_checker_` and
`pending_dynamic_original` prefixes in the same migration directory. It records
69 current native checks, ten real SQLite Save scenarios and 28 unchanged Rust
tests, with raw setup/admission failures, source replay and owned-output cleanup
kept separately. See the [runtime contract](../docs/parity/v8_2_0/pending_dynamic_checker_checkpoint.md).

The [M4 exit audit](../docs/parity/v8_2_0/m4_exit_audit.md) records current closures
of 201 native, 44 module/import/mixed and 100 sanitizer checks against 82 binaries.
The `m4_exit_` receipts keep unchanged production/function-body hashes, the initial
compiler failure and exact reproducer archives, source replay and scoped cleanup.
M4 qualification does not close the complete migration.

The [query diagnostic/key component checkpoint](../docs/parity/v8_2_0/query_provenance_debug_keys_checkpoint.md)
uses the `query_provenance_` prefix in the same migration directory. It records
135 exact full original observations, selected 21/1/14 native/import/sanitizer
checks, receipt/input corruption controls and explicit source-domain
normalization before Global retention. Public navigation and complete historical
query-shape routing remain separate unfinished exits; M1 stays in progress.

The [roll-up navigation functional checkpoint](../docs/parity/v8_2_0/rollup_navigation_native_checkpoint.md)
uses the `rollup_navigation_` prefix. It records 493 exact original public-helper
observations, selected 45 native/21 sanitizer checks and eight actual SQLite
scenarios. Function qualification precedes a separate module export transition;
full M1 and migration acceptance remain open.

The [separate navigation export checkpoint](../docs/parity/v8_2_0/rollup_navigation_module_checkpoint.md)
records one importing consumer and nine source guards per Python mode under the
`rollup_navigation_module_` prefix. Functional inputs remain byte-identical; the
previous native/sanitizer results retain their original scope and source hashes.

The [current M1 Context/creation checkpoint](../docs/parity/v8_2_0/m1_context_id_checkpoint.md)
uses `context_id_` and `m1_current_native` records. It retains 24 exact full-runtime
original Context sequences / 456 steps, the canonical creation caller correction,
137 current native checks across 21 executables and replay of 732 original JSON
observations. The `m1_foundation_audit.md` requirement matrix distinguishes later
qualifications from early remaining-work notes. Historical observer routing and
all unfinished migration exits remain separate work.
