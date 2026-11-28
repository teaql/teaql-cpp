# M4 metadata and ledger exit audit

Reference: Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Follow the complete M4 row in
`migration_8_2_0_plan.md` and all five steps in `indexed_metadata_plan.md`.
The implementation and current-consumer audit qualifies M4 at this checkpoint.
This does not qualify the complete M0–M7 migration or its generated delivery.

## Requirement audit

| Requirement | Locked source and C++ responsibility | Acceptance evidence |
| --- | --- | --- |
| Immutable model, entity, field and relation dictionaries | Core `symbol.rs`, entity/macros symbols SPI; static literal-backed C++ dictionaries, distinct ID/slot types and generation/layout identity | [Dictionary checkpoint](indexed_symbols_checkpoint.md): 32 complete records, source validation/lookup/hash/order behavior, malformed layouts, compiler admission, actual import and mixed identity checks |
| Sparse indexed values and genuinely named extras | Core `mutation.rs`; separate `MutationValues`, `MutationField`, `EntityValues`, snapshots and generated values | [Sparse-value checkpoint](indexed_mutation_values_checkpoint.md): 81 sequences / 876 states, ordered sparse replacement/removal, explicit NULL versus absence, name/slot equality, cache invalidation and mutable legacy transition |
| Trusted model/field/relation binding | Runtime entity state, registry and graph owners; optional symbols through typed keys, rows, registered metadata, slot ledgers and relation identities | [Binding checkpoint](indexed_ledger_checkpoint.md): 176 sequences / 728 steps, ten unchanged original tests, foreign-model rejection, atomic composition and named compatibility; [finalized consumers](finalized_consumers_checkpoint.md) adds real SQLite dynamic-owner rejection before Policy |
| Shared immutable descriptor contents with isolated edits | Core `meta.rs`, inheritance metadata and cached factories; distinct C++ descriptor handle/data, copy-on-write contents and checked parent handles | [Descriptor checkpoint](shared_descriptors_checkpoint.md): four unchanged tests, 67 sequences / 281 exact states, full diagnostics, storage projections, retained writable-alias isolation, const parent propagation, failure retry and independent readers |
| Context-owned metadata delivery | Core/runtime metadata factories and typed reconstruction; one trusted per-User cache shared by query setup and Checker | Descriptor/finalized-consumer cases verify Context-aware factories, parent reuse, recursive/failing construction, separate Users, operation-specific isolation and reuse without process-global Context data |
| One finalized field change set for Policy/privacy/execution | Runtime mutation policy, save and data-service owners; distinct lifecycle/version responsibilities, frozen Context reference and canonical indexed Policy values | [Shared snapshot](ledger_snapshot.md), finalized-consumer corpus and SQLite regressions cover callback edits after review, original/final privacy operands, dynamic provenance, denied writes, cancellation and outer transaction ownership |
| Borrowed preflight and Checker mechanics | Runtime `entity_save.rs`, `entity_runtime.rs` and `checker.rs`; synchronous guarded relation view, borrowed originals/ordered entries, sparse typed reconstruction and raw Fix overlay | Finalized-consumer cases verify recursive hydration, reentrant write rejection, exception unwinding, one original borrow, automatic fields and effective business changes. [Pending-owner correction](pending_dynamic_checker_checkpoint.md) verifies canonical/native values and dirty hints through actual SQLite Save |
| Explicit Global/User ownership and expiry | C++ Context arenas, checked anchors and explicit destination copies; static names may be program data, mutable values/caches remain scoped | Actual User deletion, expired wrappers/callback rejection, explicit Global retention, nested destination allocation and cleanup run in the value/binding/descriptor/finalized selections. The initial S5 ASan failure and its corrected source are retained separately |
| Measured allocation behavior | Independent allocation/managed-ID observations, separate from value/debug correctness | Literal lookup and warmed scoped descriptor/borrowed reads check zero allocation in their declared loops. Legacy writable materialization, cold construction, metadata edits and cross-domain copies retain explicit costs; there is no blanket allocation-free execution claim |

The named compatibility facade has one authoritative representation. Its mutable
map boundary deliberately transitions storage; it does not create a second
writable field store. Generation-local IDs and pointer identities remain separate
from business IDs, database IDs and wire identities. Runtime/provider/transport
layers remain independent.

## Common observations and adaptations

Retain each corpus as its own contract. Dictionary records, 876 sparse-value
states, 728 ledger steps, 281 descriptor steps and 144 finalized-consumer records
are different observation sets and must not be added into an invented feature
coverage percentage. The finalized corpus distinguishes 126 exact observations
from eighteen retained C++ exception-restoration adaptations. The earlier unused-
alias/cache discovery receipts remain separate representation evidence.

The approved recovery numeric-carrier/Fix, stricter recovery admission and other
recorded graph/statistical exceptions are unchanged. A representation difference
alone must not trigger Fix. No new compatibility exception is introduced by the
pending-owner mapping or this audit.

## Current consumer qualification

Rebuild the complete affected M4 header/import/mixed selections against the
current production source and retain their exact CTest fixture closures. The
current pending-owner workflow uses the same handwritten model/scenario function
bodies with either classic headers or imported TeaQL declarations. Its imported
path covers ten SQLite outcomes: named/indexed relation changes, NULL, Checker
denial, Policy denial and rollback/retry.

The first import attempt also ingested the classic TeaQL headers in the same
consumer and crashed the pinned compiler while reading module declarations.
Using the existing import prelude and suppressing those duplicate TeaQL header
includes allowed all ten workflows to compile and run. The production source
and model/scenario namespace bodies are unchanged; hashes, compiler diagnostics
and compressed exact reproducer files are retained. This is a bounded observed
workaround, not a general claim about every header/module combination.

The final current selections pass 201/201 native checks against 44 binaries,
44/44 module/import/mixed checks against 17 and 100/100 ASan/UBSan checks against
21. Leak scanning is disabled. These selections execute the original-source
dictionary/value/ledger/descriptor/finalized-consumer comparisons and affected
SQL/runtime regression closures. The 18 retained C++ exception restorations
remain explicitly separated from exact common observations.

The 479 production inputs match the preceding dynamic-owner checkpoint. Only
the fixture/scenario import preludes and module test registration change for
this audit; namespace-body hashes establish unchanged function implementations.
Exact selected commands, fixture closures, JUnit, 82 tested binary identities,
source reconstruction and scoped cleanup belong to the sibling
`m4_exit_checkpoint.json` and closing seal. Module lookup and source-path checks
support delivery/provenance and do not replace those executed semantic checks.

## Boundaries retained outside M4

Historical metadata/SQLite diagnostic routing and baseline/shared guard migration
remain M0/M7 obligations. Full installed-package and example qualification remain
M7 obligations. Generated symbol/model/Assist/workspace emission remains M6 and
must use the locked Generator 4.3.0 in the independent `cpp_support` workspace.
Other unfinished M1/M3/M5 requirements keep their own exits. No release, GPU,
external integration or physical-router acceptance follows from an M4 audit.
