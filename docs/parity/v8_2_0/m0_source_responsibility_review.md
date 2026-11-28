# M0 source and responsibility reconciliation

This closes the reference, scope and registration inventory stage. It does not
establish semantic acceptance by counting files, declarations or matching names.
M1–M5 have separate runtime exit audits; generated delivery and complete
installed-pair qualification remain M6 and M7.

The [responsibility ledger](source_responsibility_review.json) binds the unchanged
242-file lexical inventory to the exact Rust 8.2.0 and Generator 4.3.0 commits.
It reviews all 109 new, 72 changed and 61 unchanged sources in the six selected
crates. Every one of the 135 changed `src/` candidates is included. The frozen
lexical index retains its original `pending_review` fields and hash; this
separate review supplies their disposition without rewriting the earlier record.

The full 821-path upstream delta is also indexed. It contains 181 changed
selected sources, 580 example/generated-fixture paths, 30 concrete external
integration paths, 20 tooling/release paths and 10 build/documentation paths.
An example or tooling path does not become a production dependency. The ledger
retains the original Git blob identities and assigns an owner to every path.

## Retained responsibility owners

| Source responsibility | C++ owner and acceptance boundary |
| --- | --- |
| Query, expression, intent, request tree, keys and navigation | Core, data-service and runtime; M1, M3 and the separate historical query routing checkpoint. |
| Values, exact numbers, Binary and model-owned JSON | Core, runtime, SQL and SQLite; M1–M3. Loaded, NULL, omitted and authoritative mutation values stay distinct. |
| Metadata, symbols, mutation slots and graph ledgers | Core and runtime; M4. Generated descriptors and mappings remain M6. |
| Governed creation, Context Fix, Checker, Save, Policy and audit | Context, runtime and provider owners; M1, M2, M4 and M5. Preserve finalized validation, restoration and transaction boundaries. |
| Statistical plan, population governance and joined inheritance | Separate Core plan, SQL lowering, runtime policy and SQLite execution owners; M3. |
| RuntimeLogger, LogManager, privacy and observation | Runtime, data-service, SQL and async owners; M5. Core propagation and cleanup remain in scope. |
| HTTP and object-storage contracts | Core and Context-injected runtime providers; M5. Missing capabilities reject explicitly. |
| Local cache/locking, business identifiers and secure documents | Existing core/runtime responsibilities remain. Excluding Redis or server endpoints does not remove these interfaces or local behavior. |
| Framework-independent WebResponse/WebStyle/WebAction and XLS values | Existing Core value/projection APIs remain. These types do not imply an external web framework or spreadsheet backend. |
| Rust derive attributes and generated behavior | Independent `cpp_support` producer plus qualified runtime owners. Preserve descriptor, symbol, scalar, graph, JSON and Checker responsibilities; M6 implements emission rather than Rust procedural macros. |
| Original tests, embedded test modules and catalogs | Versioned reference inputs and selected original/current evidence. The ledger does not claim every Rust test has been ported or executed. M7 reconciles complete selected responsibilities. |

Mixed files have explicit section boundaries in the ledger. In particular,
Context and runtime facades retain capability assembly, core observation and
local lifecycle behavior while excluding automatic external SDK startup.
SQLite retains dialect hooks and explicit unsupported errors while deferring
the GBK encoder and GBK ordering/grouping implementation.

## Exclusions and compatibility decisions

The agreed exclusions remain concrete PostgreSQL/MySQL and specialized providers,
Redis/cloud/web/server integrations, built-in HTTP/S3 transports and complete
OpenTelemetry SDK/OTLP exporters. Their network startup configuration, queues,
health and smoke tests remain with those excluded implementations. Application
adapters can implement the retained C++ contracts. No new runtime dependency is
introduced by this review.

Private `#[cfg(test)] memory.rs` is a test oracle, not a production provider.
The public `ExprEvaluator` and `InMemoryQueryEngine` have separate retained and
qualified M3 responsibilities. [The scope clarification](in_memory_scope.md)
and historical observer receipts preserve that distinction.

All five current compatibility decisions are linked by exact identifier and
document in the ledger: statistical membership policy, inherited ID-only writes,
recovery numeric representation, recovery admission order and generated-list
panic cleanup scope. Older 5.0.6 JSON, quoted-FK, invalid configuration and
keyword decisions remain historical and require an explicit M7 review against
the new producer. They are not automatically carried forward or erased.

## Reference and registration evidence

The retained detached sources and lexical index are checked in ordinary and
optimized Python. Historical in-memory, mutation/value, entity/runtime, logging
and query families retain their original C++/Rust inputs and separate execution
receipts. [Active query routing](historical_query_active_routing_checkpoint.md)
adds the complete shared-source-owner disposition, protects unrelated commands
and fixtures, and executes current Context consumers separately.

M0 inventory and registration are complete. M6 remains responsible for the new
generator, Assist, implementation boundary, editable workspace and dependency
selection. M7 remains responsible for complete current source/example coverage,
actual installed consumers, relevant lifetime/architecture gates and baseline
handoff. Neither a release nor physical-router execution is claimed.
