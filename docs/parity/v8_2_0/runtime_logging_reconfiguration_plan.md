# RuntimeLogger public reconfiguration

This step preserves the directly mutable public fields in Rust 8.2.0's
`runtime_logging.rs` before trusted Context integration. It does not complete
M5 or the complete M0-M7 migration.

## C++ interface and ownership

Keep existing public field reads as const borrows of private owned state. Add
`set_log_name`, `set_log_format`, `set_path`, `set_max_size` and `set_max_files`.
String/path updates copy into the logger's allocation domain before replacing
the current value. No caller Context or temporary string is retained. Borrowed
configuration views do not survive mutation or Context destruction.

Mutations require the allocation owner's thread and exclusive caller access,
matching the reference's mutable borrow. Use a native shared configuration gate
to exclude mutation during an active write; reject overlap instead of waiting
inside allocator callbacks. Writers retain shared configuration access through
record construction, presentation and output. Keep this separate from the
existing serialized destination I/O gate. Native locks are lifecycle-owned
resources; they do not own Context data or extend a Context's lifetime.

## Reference behavior

Field assignment does not repeat constructor validation or startup logging.
Changing the name does not rename the destination. Changing presentation may
make an existing active file incompatible; preserve the ordinary write failure
and presentation-before-pruning behavior. Size and retention updates support the
full unsigned field ranges, including zero, as direct Rust assignment does.

Retargeting accepts native paths, not initialization URLs. It neither creates
parent directories nor canonicalizes the path again. Clearing the path restores
the original console stream selection. Native paths containing NUL must fail
output without truncating a filename at the C API boundary. No unsafe name or
format value authorizes raw business fields or arbitrary exception diagnostics.

## Acceptance

Use separate original and C++ public reconfiguration observers/corpora while
preserving the existing 266 + 149 cases and receipts. Compare every intermediate
configuration, write result, stream, file/archive and fixed failure diagnostic.
Cover invalid post-construction formats, renamed/escaped names, zero/full-range
limits, target changes and missing parents, console restoration and NUL paths.

Native tests must verify source Context closure after setting Global-owned
strings, optional-path ownership, rejected off-thread changes and rejected
overlap with a write whose scratch allocation is deliberately held pending.
Verify relevant native and ASan/UBSan gates, ordinary/optimized corruption
controls and exact source transitions. Formatting remains development-only.

Trusted Context/default caching, SQL/audit adapters, local/generated/physical
operation telemetry, stream cleanup and module/consumer delivery remain later
requirements; do not use this component checkpoint to claim full acceptance.
