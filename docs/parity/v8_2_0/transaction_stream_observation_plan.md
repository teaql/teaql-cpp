# Transaction stream observation qualification

Continue M5 and the full M0-M7 migration at the exact Rust 8.2.0 / Generator
4.3.0 references. Preserve all previous qualified checkpoints.

1. Compare the public SQL transaction streaming adapter against the locked
   source. Use a non-streaming SQL transport so transaction streams exercise the
   source's buffered fallback, normalized chunk size and delivered-row counts.
2. Share a complete corpus covering capture, optional observers and statement
   factories; empty/nonempty rows; zero/nonzero chunk sizes; unpolled, partial
   and complete consumption; provider success, typed errors and Pending.
   Add focused factory-start/finish/sink faults and compile-error cases.
3. Observe native polls and release, physical statement activation/completion,
   chunk values, observer outcomes/counts/correlation and release-before-sink
   order. Preserve typed native errors. Do not invent SQL diagnostics for a
   compile failure, an unconfigured provider or the optional legacy SPI.
4. Qualify C++ extension defaults separately from source-independent business
   results: legacy stream overrides continue to work; SQL-forwarding extensions
   propagate the explicit WakeSignal through the contextual entry point. The
   default cannot fabricate SQL identities for an opaque provider. Confirm
   stream cancellation releases pending transaction borrows before terminal use.
5. Collect the original public observations in an owned additive-example copy.
   Keep original source and Cargo.lock unchanged. Retain initial differences
   before any production correction, and qualify all required corrections with
   relevant native/ASan/UBSan integration and ordinary/optimized acceptance gates.
6. Record exact source transitions, input/binary hashes, scope limits and cleanup.
   The scripted transport qualifies the SQL adapter contract; actual SQLite
   native leases remain covered by their provider-specific integration gates.

This stage does not establish complete diagnostics/privacy, every third-party
adapter, standalone logging, HTTP/storage, generator or M6/M7 acceptance. Existing
unwind/resource tests remain separate evidence; do not relabel a limited public
corpus as all possible caller recovery after a provider panic.
