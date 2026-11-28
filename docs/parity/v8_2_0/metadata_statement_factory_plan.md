# Metadata statement factory implementation plan

Continue M5 against the exact Rust 8.2.0 and Generator 4.3.0 migration locks.
Preserve the generated-stream checkpoint and the complete M0-M7 objective.

1. Restore MetadataStore::sql_statement_telemetry with the reference's default
   absence. UserContextMetadata delegates dynamically to its UserContext.
   The returned factory is a Context-lifetime borrow, not shared ownership.
2. Match data_service/base.rs::mutate_observed: construct the provider operation,
   then select the metadata factory, then activate it around each provider poll.
   Retain that selection across Pending; select again for the next physical
   command in a batch. Restore activation before result logging and callbacks.
   No metadata factory means preserve any ambient factory, not clear it.
3. Preserve the source boundary: the generic base query helpers do not select
   this metadata factory. Their existing ambient request/provider activation
   remains independent. Stream forwarding and transaction fallback contracts
   remain separate obligations rather than implicit behavior of this hook.
4. Enforce the C++ ownership rule before provider polling. A Global factory can
   lend to User work; a sibling User factory cannot. Rejected work is cancelled
   and joined. Intent rejection must occur before executor or metadata-factory
   callbacks. Keep typed errors, version checks and partial batch accounting.
5. Verify dynamic logging/SDK capture flags, first-poll selection, Pending
   retention, per-command reselection, ambient fallback/restoration, optional
   observer laziness, exception/error cleanup and foreign allocation domains.
   Include an actual SQLite mutation through a custom MetadataStore, affected
   base/context/entity mutation regressions and relevant ASan/UBSan tests.
6. Execute unchanged locked original observation tests separately. Bind the
   source contract to registry.rs, data_service/types.rs and base.rs. Record
   exact C++ source transitions, test/source/binary hashes and cleanup receipts.
   Do not claim a shared differential or complete metadata/extension acceptance
   from the separate original and candidate tests.

Remaining M5 dynamic metadata/privacy and extension boundaries, shared
observation corpora, standalone logging, HTTP/storage, generator and M6/M7
delivery retain their existing exit requirements. Network adapters remain
excluded. No generated artifact or reference source is edited by this slice.
