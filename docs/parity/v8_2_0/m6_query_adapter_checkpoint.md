# Current generated statistical query adapters

Qualified on 2026-11-26. The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_query_adapter_checkpoint.json`.
This is an M6b component; the full generated request contract and M6/M7 remain
incomplete under the [runtime adapter plan](m6_runtime_adapter_plan.md).

Current native-metadata generation adds lowerCamelCase `having`, `addAggregate`,
selected-result ordering and per-field distinct-count methods. The adapters
delegate directly to the already qualified Core builders through the existing
trusted runtime selection hook. HAVING uses cumulative AND; aggregate inputs
retain complete NamedExpr ASTs. Field methods use the compiler-observed query
key rather than confusing a foreign-key member with its physical column.
Cross-Context Expr/NamedExpr inputs require explicit destination copies.
GBK ordering retains its declared AST and fails explicitly at the deferred
SQLite capability boundary. No collation dependency is introduced.

Actual SQLite execution seeds six rows across three groups. Two HAVING clauses
exclude the third group, while selected aggregate aliases determine the order
of the remaining cells. The test also executes foreign-key distinct counts,
nullable/all-NULL scalar counts, an empty Boolean population, unchanged-query
rejection of foreign Context inputs and explicit GBK errors. An escaped request
rejects after actual Context deletion, with no retained User blocks. All of
these current generated checks pass on native.

An explicit maintainer-only worker probe then compiles against the same original
domain artifact as the metadata observers. The model and public service cannot
select this probe. Its source and compiled-artifact hashes are retained, and
original SDK sources/artifacts are checked unchanged. Seven public generated
Rust requests and actual generated C++ requests produce exactly equal complete
SelectQuery Debug strings: default, minimal, statistics, foreign-key, nullable,
Boolean and GBK shapes. No string normalization or field projection is applied
to those Debug records. This observes the Core query, not the request's separate
QueryOptions, relation selections, live publication or execution logs.

Selected Java checks pass **97/97**. The initial Java compile used an unavailable
getter for a template naming property; the correction calls the central
`FieldDescriptorNaming.originalName` helper. Its failure log is preserved.
Current worker checks pass **22/22** in both ordinary and optimized Python.
Direct/imported oracle admission rejects 21 corruptions in each mode, including
coerced completion, altered references/metadata/source/artifacts and missing or
reordered cases. Full handwritten formatting/checking passes for 2,062 files.

All 479 runtime production inputs remain unchanged. Probe executables, original
Rust targets and owned Java bridges were removed after retaining compact
evidence. M6 still requires full ordinary request/option reconciliation, live
roll-up publication, typed inheritance matching/views, model JSON and structured
E diagnostics, complete Checker/graph integration and updated progressive
Assist. The installed/module/full acceptance and final baseline handoff remain
M6/M7 obligations.
