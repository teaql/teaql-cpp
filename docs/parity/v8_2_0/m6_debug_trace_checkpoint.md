# Complete Debug trace evidence

The [Debug trace plan](m6_debug_trace_plan.md) now passes all four current
consumers and selected ASan/UBSan execution. The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_debug_trace_checkpoint.json`.
Full M6/M7 acceptance remains open.

## Source contract and delivered example

Generator 4.3.0's locked Debug action preserves both business `trace_chain`
and physical `trace_path`. Current C++ `SafeSqlEvidence` now carries both complete
`TraceChain` values. Construction from `SqlLogEntry`, explicit destination copy
and allocator-aware move copy every node using the destination allocator.
Kind, entity type, optional ID and comment retain their native values.

The example copies already projected runtime evidence. It does not reconstruct
lineage or include raw bindings/rendered SQL. Existing SQL, parameter count,
full native duration, row count, affected rows and summary fields are unchanged.
Empty chains remain empty.

Both actual formal service/compiler jobs use the exact locked Generator 4.3.0
and Rust 8.2.0 references. The second adds the diagnosed snapshot-lifetime
guidance; complete C++ example bodies remain identical. Relative to the preceding
recovery SDK, only `assist/runtime/debug.md` and three bookkeeping/provenance
files change. Every generated library implementation byte and all 497 runtime
production owners remain unchanged. The historical Debug page retains SHA-256
`6bf2d8c9968123e2a059a37c055c6b348311d7540ad549575998d97f236c4945`.

## Actual ownership and evidence checks

All three complete emitted runtime-support blocks compile without body edits.
The maintained probe executes a real parameterized SQLite query and compares
every evidence field and both complete chains with the original log snapshot.
The binding canary remains absent from SQL and trace metadata. The evidence
type exposes neither raw bindings nor rendered SQL.

The probe checks the allocator of each chain and every nested string. Copies
made through `user_context.make_global`, explicit Global rebinding and a second
UserContext retain all data after source destruction. Allocator-aware move is
checked separately. Clearing original logs preserves copied evidence. Original
and destination checked references fail after their Context closes; all User
blocks are reclaimed while the explicit Global copy remains valid. The default
PMR resource is null throughout execution.

The first native probe crashed; unchanged-source ASan identified a test-owned
`sql_logs()` value snapshot whose destructor ran after Context reclamation.
Binding that returned vector to a local reference had extended the value's
lifetime. The corrected probe leaves the entire snapshot scope before close:

```cpp
{
    auto logs = user_context.sql_logs();
    // Inspect or explicitly copy while the owning Context remains open.
}
user_context.close();
```

This is the existing explicit-lifetime contract, not a runtime copy defect.
The complete failed source, native SIGSEGV and ASan heap-use-after-free report
remain retained. Current Debug prose now states the snapshot lifetime rule.
No runtime fix, sanitizer suppression or new compatibility exception is used.

## Verification and remaining work

The focused producer selection passes 87 tests without failures or skips,
including exact historical Debug bytes. All 293 generated relative file links
resolve. Pinned formatting applies/checks 2,230 handwritten C++ files. The
selected sanitizer run keeps address/undefined checks active and leak scanning
disabled as agreed.

| Consumer/profile | Result |
| --- | --- |
| Native headers | Complete emitted blocks and real SQLite/lifetime workflow pass. |
| Selected ASan/UBSan | Same complete workflow passes after the diagnosed test-scope correction. |
| Workspace modules | Actual production imports compile and execute the same workflow. |
| Isolated installed headers | Same complete workflow passes against the selected installed candidate. |
| Isolated installed modules | Matching BMIs built from installed interfaces compile and execute the workflow. |

Both installed consumers separately reject an existing 0.1.0 target and an
unversioned target: four actual negative configurations. All processes are
terminal and reaped. Retained records measure 2,552,219,394 bytes of disposable
compiler/consumer products removed. The intermediate/final generated source
fixtures retain 4,413,412 bytes to preserve the actual generation transition;
compact diagnostics and the initial failing source remain. Stable build
profiles, databases and shared caches are preserved.

The [source/action reconciliation](m6_source_configuration_inventory.md)
continues against the complete locked inventory. Pending inherited
sample-ID/committed-state dispositions, final domain/package delivery, portable
evidence and baseline promotion retain their M6/M7 scope. These are C++ ownership
and guidance checks against existing M5 logging semantics, not a new Rust
semantic oracle or a physical-device/publication claim.
