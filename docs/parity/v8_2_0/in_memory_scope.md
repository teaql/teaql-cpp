# Public in-memory execution and the private test oracle

The Rust reference is 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Its runtime `lib.rs` declares
`memory` as a private module under `#[cfg(test)]`, immediately following the
comment `Deterministic test oracle; the published runtime uses provider executors.`
There is no production MemoryDataService backend to deliver as a public C++ API.

The same file publicly exports `inmemory_engine`, including ExprEvaluator,
InMemoryQueryEngine, InMemoryQueryError and InMemoryQueryErrorKind. Those are
production responsibilities and remain fully in scope. Their row evaluation,
typed failure, exact numeric, grouping/HAVING, sorting and pagination contracts
must be qualified against the locked source. Statistical and numeric changes
belong to the applicable M1/M3 work; this clarification does not qualify them.

The C++ `tests/parity/memory_data_service.hpp` explicitly remains a test-only
fixture for the retained reference. Preserve its historical 5.0.6 contracts.
Any new 8.2.0 memory.rs comparison needs a separately versioned fixture/corpus
with its actual source disposition. That is M0/M7 test evidence, including the
new checked lifecycle arithmetic; it must not silently become a new production
provider or be relabeled as complete runtime parity.

Earlier 8.2.0 progress notes described this remaining work as "production
in-memory lifecycle parity." That description was inaccurate. The active
requirement is public row-engine migration plus versioned private-oracle
alignment. Existing command outcomes, hashes and historical receipts are not
changed by this documentation correction. SQLite remains the only planned
database backend.
