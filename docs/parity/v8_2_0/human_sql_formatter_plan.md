# Current human SQL formatter qualification

This selected M5 work follows the complete [8.2.0 migration](../../migration_8_2_0_plan.md).
The [historical logging replay](historical_logging_checkpoint.md) remains an
unchanged C++ 0.1.0 / Rust 5.0.6 record. Its formatter corpus is not current
8.2.0 acceptance and must not be edited to match current output.

## Responsibility and known difference

Qualify the public `HumanReaderFormatter::format_sql_log` contract at locked
Rust `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. The caller trace is separate
from `SqlLogEntry.trace_chain`; an absent request tree differs from an empty
tree. Rust emits `traceChain=[]` even when the business trace is empty. The
current C++ formatter omits that field. Preserve intent, outcome, whole UTF-8
text, request-tree serialization, elapsed-time rounding and the explicit safe
SQL fallback. Direct formatting does not replace upstream privacy projection.

## Execution sequence

1. Preserve exact predecessor source bytes before edits. Define one shared,
   canonical input corpus and separate C++/Rust observers calling the original
   public formatter. Cover independent caller/business traces, every TraceKind,
   absent/empty/nested request trees and methods, all outcomes, nullable/empty
   intent, Unicode/control characters, safe SQL/fallback and duration boundaries.
2. Execute the unmodified locked Rust source in an owned temporary archive.
   Augment only its example registration. Record all original Rust source and
   Cargo.lock hashes, compiler/build identities and raw observations. Only the
   formatter-owned leading UTC timestamp may be normalized. Remove the owned
   source/target directory after its children finish; retain compact evidence.
3. Build the separate native C++ observer against the unchanged candidate and
   retain every initial match/mismatch. Then correct the owning runtime function
   without changing public APIs, allocators, source expectations or other
   formatter responsibilities. Rebuild successfully before execution.
4. Qualify strict input/output/reference validation under ordinary/optimized
   Python, including imported helpers and invalid CLI input before candidate
   execution. Retain direct current CTest comparison/control entries and affected
   logging/privacy regressions. Use the pinned C++ formatting application/check.
   This formatting-only change requires native checks; it does not change
   lifetime, asynchronous cleanup, module exports or target-toolchain contracts.
5. Bind exact source transitions, final inputs, terminal commands, artifact hashes
   and owned cleanup. Keep current shared historical-guard routing, wider native
   audits, current module/installed delivery and all other M0-M7 exits open.

No generator, external adapter, dependency, MIPS execution, release acceptance or
full migration completion is part of this selected checkpoint. Do not collapse
the complete migration objective to this formatter comparison.
