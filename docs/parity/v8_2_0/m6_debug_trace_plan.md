# Preserve trace chains in generated Debug evidence

This continues the concrete action-source review in
[M6 source reconciliation](m6_source_configuration_inventory.md). The locked
Generator 4.3.0 Debug action includes both the business `trace_chain` and the
physical `trace_path` in its safe SQL evidence. The current C++ example omits
them even though the qualified runtime `SqlLogEntry` already owns both.

## Implementation and acceptance

1. Preserve complete producer preimages and the actual historical Debug page.
   Add both `TraceChain` members to current `SafeSqlEvidence` only. Copy every
   node with the explicitly supplied destination allocator in construction,
   copy construction and allocator-aware move construction. Retain the
   historical page byte for byte.
2. Describe the existing distinction between business request lineage and
   physical execution route. Copy the already projected runtime evidence;
   do not reconstruct traces, include bindings or alter runtime logging.
3. Regenerate a current SDK through the configured formal service. Compile
   complete emitted C++ blocks without rewriting their bodies. On real SQLite,
   verify both complete chains match the original log entry, safe evidence omits
   binding values and each nested string belongs to its destination allocator.
   Explicit Global and second-UserContext copies must survive source Context
   destruction. Checked source references must expire and User blocks must be
   reclaimed. Destroy the allocator-aware value snapshot returned by
   `sql_logs()` before closing its Context. A local reference that extends that
   temporary's lifetime does not extend the allocator's lifetime. Cover empty
   chains as well as actual query chains.
4. Run focused producer regressions, native execution and selected sanitizers
   for the new nested-copy lifetime responsibility. Qualify actual modules and
   isolated installed consumers for the complete emitted example. Apply/check
   pinned C++ formatting and retain compact commands, source identities, failures
   and outcomes. Reap task-owned processes and remove disposable products.

The runtime implementation and generated library implementation must remain
unchanged. These are application guidance and ownership checks against existing
M5 logging semantics; they are not a new Rust semantic oracle. Preserve both
pending inherited decisions and the remaining complete M6/M7 source, integration,
portable-evidence and baseline-handoff obligations.
