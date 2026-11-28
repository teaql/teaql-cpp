# Runtime state diagnostics and historical observers

Continue the complete M0–M7 migration after the governed graph admission
checkpoint. Rust stays at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` and the
generator stays at the locked 4.3.0 revision. This work does not remove M3,
M4, generated delivery or installed-consumer obligations.

1. Retain an independent 8.2.0 diagnostic corpus before changing production.
   Observe complete compact and pretty runtime-state/change-set diagnostics,
   empty and active ledgers, loaded rows, cloned views, loaded dynamic values,
   mutation frames, deletion, recovery, commit and original-value reads. Include
   absent and view-qualified subtype tags. Use the unchanged original public
   APIs and bind the observer, corpus and source hashes. Retain raw differences.
2. Implement the actual missing owners. Core owns RuntimeSubtypeIdentity Debug;
   Runtime owns its view field and the loaded-snapshot carrier. If observations
   expose lazy materialization or sharing differences, preserve the actual M4
   allocation behavior instead of printing a cache that does not exist. Keep
   explicit Context ownership, destination copies and invalidation on close.
3. Route the complete affected 5.0.6 observer surfaces to C++ 0.1.0 at
   `77652acb641c07a42546b4d90240b38bafd92e61`. Keep their scripts, corpora,
   expected results and source bindings byte-identical. Execute both original
   header and module frontend closures, with their dependencies and location
   requirements, before consuming a reusable historical receipt. Current
   8.2.0 consumers remain separate and must execute the current implementation.
4. Qualify the full new diagnostic corpus, relevant ledger/view regressions,
   Context lifetime checks for cache changes, and imported ordinary/optimized
   gate controls. Use native by default and ASan/UBSan for ownership changes;
   module/installed consumers retain their explicit delivery gates. Add no SDK
   or runtime dependency. Retain exact source transitions and compact evidence;
   remove owned disposable builds after consumption.

Source owners are Core `entity.rs` and Runtime `entity_runtime.rs`, especially
RuntimeSubtypeIdentity, LoadedEntitySnapshot, LoadedSnapshotCarrier,
EntityOriginalValues and EntityRuntimeState. Source-derived Debug describes
runtime internals; it is separate from safe audit and application logging and
must not bypass their privacy contracts. Do not close I3/M3 or M4 merely because
a representation-only case passes. Broader metadata dictionaries, indexed
values, finalized-plan sharing and generated delivery remain required.
