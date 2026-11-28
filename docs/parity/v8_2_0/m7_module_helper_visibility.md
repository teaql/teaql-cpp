# D5 module helper visibility correction

The first complete current module build ended with exit code 1 after 1,293
completed steps. Its unchanged execution receipt and complete log are
`m7_full_modules_build_execution.json` and `m7_full_modules_build.log` under
`measurements/migration/2026_11_23_rust_8_2_0/`. The failed consumer is
`teaql_module_save_preparation_tests`.

The canonical save-preparation test directly instantiates
`teaql::detail::decode_unchanged_ledger_entity<IndexedSavedModel>`. The function
already exists in `teaql_runtime/include/teaql/runtime/entity_save.hpp` and is
available to the header frontend. The module facade does not export its name,
so the actual importing consumer fails at lookup before instantiation.

The module plan requires lookup coverage for existing auxiliary C++ APIs and
preservation of canonical consumer bodies. The runtime facade already exports
selected `teaql::detail` names, including `install_saved_dynamic_fields`, which
the same canonical test also calls. Preserve that established facade convention
for this existing helper. Its namespace and implementation remain unchanged.

## Required correction and verification

1. Retain the exact interface, lookup, export-ledger and source-admission
   before-images. Preserve the original failed invocation. The separately
   qualified resource probe used completed existing module dependencies and
   keeps that earlier interface identity.
2. Add the missing `using ::teaql::detail::decode_unchanged_ledger_entity` in the
   runtime module's existing detail exports. Add the matching lookup and export
   ledger entry. This changes module reachability; it adds no function body,
   ownership domain or application-facing business method.
3. Qualify the exact source successor and the relevant ordinary/optimized,
   direct/imported corruption controls. Keep all other production owners exact.
   Preserve historical declaration and move evidence instead of changing its
   recorded source epoch.
4. Run pinned C++ formatting and export/source checks. Rebuild the actual
   failing importing consumer, lookup contract and required interface dependencies.
   Run their actual CTest closure. Resume complete module compilation with
   independent failure collection so any remaining visibility gaps are visible
   in one retained invocation.

The MIPS header build does not consume `.cppm` interfaces. Keep its original
source identity and outcome separate; a successful header run does not establish
module lookup acceptance. The full migration, module registry review and D5-D7
remain open until their required execution and dispositions are complete.

## Subsequent compiler failure

The focused resource rebuild also terminated, with exit code 135. Clang 23.1.3
received SIGBUS while serializing the SQLite provider module AST. This is a
compiler crash; its root cause is not yet established. No permission failure or
approval rejection was observed. The failed provider output must not be used as
a completed module dependency.

`m7_native_epoch_modules_native_resource_build.json` retains the command and
terminal status. `m7_module_compiler_crash_diagnostic.json` records the
compiler-generated reproducer, compressed source and invocation, and observed
module-file identities after termination. The archives total 710,857 bytes.
After bit-exact archive verification, their 5,377,709 bytes of duplicate temporary
inputs were removed; `m7_module_compiler_crash_cleanup.json` retains the cleanup
identities. The compressed source and invocation remain available for diagnosis. Earlier
successful importing-probe evidence keeps its original dependency identities.

The complete MIPS build was separately interrupted after five consumers failed
to locate `sqlite3.h`; only the verified build process owned by this task was
stopped and reaped. Its exit code 130 is not a successful build. The SQLite
provider's dependency propagation must be corrected before resuming that build.

## Applied declaration successor

The exact successor is recorded in `m7_build_declarations_candidate.json`.
The helper alias, lookup and catalog are updated; the provider now propagates
the existing SQLite dependency to its consumers. Function bodies and Context
ownership remain unchanged. The current source guard admits this exact
transition while retaining the preceding 497-owner checkpoint.

The five originally failing MIPS targets now compile and link successfully.
Binding/facet QEMU execution and the complete current resource probe pass;
see `m7_build_declarations_mips.json` and
`m7_build_declarations_mips_execution.json`.

The affected importing rebuild has now finished successfully on the declaration
successor, including the formerly crashing SQLite module. The missing helper
consumer, combined import contract and current resource consumer all link.
`m7_build_declarations_modules.json` retains that completed 221-step invocation.
The actual CTest closure then passes 5/5, including both required source fixtures
and all 143 resource inputs/174 result comparisons. Binary identities remain
unchanged throughout execution; see `m7_build_declarations_modules_execution.json`.

The earlier compiler crash has not recurred in this rebuild. Its root cause is
still unproven; do not attribute it to the dependency correction or relabel its
failed invocation as successful. Complete module integration remains a separate
D5 exit.
