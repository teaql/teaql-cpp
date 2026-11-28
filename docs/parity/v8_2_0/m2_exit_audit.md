# M2 runtime exit audit

Reference: Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. This audit follows the M2 row in
the active migration plan. It qualifies the runtime stage; it does not qualify
the complete runtime/generator pair or close M0-M7.

## Requirement audit

| M2 requirement | Source and implementation responsibility | Evidence and result |
| --- | --- | --- |
| Context Fix runs only for creation or effective business changes | Source `context_fix.rs`/`checker.rs`; Context clock activation, mutation-aware Checker input and split typed dispatch | [Clock/Resolver](context_fix_scope.md), [Checker](checker_mutation.md), mixed-role Fix identity checks; qualified |
| Fix assignments are isolated | Source typed Checker and `entity_save/context_undo.rs`; local materialization, exact raw-setter merge and restoration of managed/custom fields | Checker isolation, sparse/raw NULL cases, callback failure/cancellation and [Save restoration](save_restoration.md); qualified |
| Finalized values and lifecycle versions validate before Policy | Source final Checker/model hook, `mutation_version.rs` and `mutation_policy.rs`; Core checked transitions, graph/ledger preflight and command-boundary revalidation | [Checked arithmetic](mutation_version.md), [runtime admission](runtime_version_admission.md), final-value rejection and no-protected-I/O checks; qualified with the documented stricter recovery-admission exception |
| Policy, privacy and execution retain finalized field changes | Source `ledger_policy_plan_from`/`execute_ledger_plan_internal_with_changes`; one checked Context-owned const snapshot | [Shared snapshot](ledger_snapshot.md), owned/outer callback mutation, privacy, dynamic provenance and reference-expiry cases; qualified |
| No-op and cancelled-child handling | Source restoration preparation and cancelled-root rejection; explicit positive-original proof and separate lifecycle intent | Restored-value/NULL/alias cases, unchanged loaded-view geometry, cancelled-only child and cancelled root; qualified |
| Graph restoration and distinct lifecycle roles | Source graph planner, ledger execution and recovery commands; typed original versions, pending scalar corrections and transaction-owned root readback | [Recovery](graph_recovery.md), [corrected commands](recovery_command.md), [mixed graph](ledger_lifecycle.md), equal numeric IDs across two entity types; qualified |
| Outer transaction ownership | Source executor-owned Save entry; pending ledger and caller-owned commit/rollback/audit activation | Outer restoration, recovery, snapshot and mixed lifecycle cases; qualified |
| Real SQLite rows, audit/Policy order, rollback and retry | Source transactional saver, commit-audit queue and post-commit error boundary | Actual mixed rows, stale-child rejection, trigger rollback, commit-hook rejection, successful retry and committed audit failure; qualified |

The graph-version review also checks the source's distinction between an
unclassified preassigned-ID zero version and known update intent. The Rust and
C++ guards both reject zero when original/dirty update evidence is present and
preserve explicit Create/Reference roles. No additional exception was introduced.

## Current integration evidence

The [native exit receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/m2_exit_native.json)
passes 98/98 selected tests against 16 rebuilt binaries. It records a 646-file
package snapshot containing production and test sources, actual selection,
binary hashes and test output. The historical hashes and outcomes are unchanged.
This run combines the previously separate clock/Resolver, Checker, restoration,
checked-version, recovery, snapshot, mixed-lifecycle and relevant existing
SQLite/Policy contracts on one current candidate.

Memory/lifetime and module responsibilities retain their separately scoped
receipts in the linked checkpoint documents. The latest lifetime selections
include snapshot retention/expiry, pending cleanup and transaction rollback;
the public recovery/snapshot interfaces have independent module consumers.
Original source observations include the unmodified Rust unit selections and
four real SQLite lifecycle comparisons. These receipts have different source
boundaries and are not renamed as one full sanitizer or module run. Physical
router execution and final leak scanning remain deferred/disabled as agreed.

## Stage boundary

M2's explicit runtime exit requirements are qualified at this source checkpoint.
M4 indexed dictionaries, descriptor/layout identity and borrowed preflight/Checker
mechanics remain open. Model-aware localization is M5. Generator 4.3.0 adapter
delivery is M6; existing generated artifacts are not evidence of that delivery.

The [memory module disposition](in_memory_scope.md) keeps the public row engine
in scope while retaining private `cfg(test)` executors as versioned M0/M7 test
evidence. It does not add a production storage backend. M1's wider foundations,
M3 statistics/inheritance and every other outstanding stage retain their full
requirements. Complete baseline acceptance remains unproven.
