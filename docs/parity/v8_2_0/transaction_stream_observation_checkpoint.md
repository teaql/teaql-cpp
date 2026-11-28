# Transaction stream observation checkpoint

This partial M5 checkpoint follows the
[qualification plan](transaction_stream_observation_plan.md) at Rust 8.2.0
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Generator 4.3.0 remains locked and
unchanged. The complete M0-M7 migration remains active.

## Shared public observations

The complete 300-case corpus uses the public SQL transaction streaming adapter
in both runtimes. A scripted SQL transport exercises the buffered transaction
fallback without adding a database provider. The 288 base combinations cover
capture, optional observer and statement-factory flags; zero/five rows;
zero/two-row requested chunks; unpolled, partial and complete consumption; and
provider success, typed failure and Pending. Nine cases inject factory-start,
scope-finish and observer faults. Three cases request an unknown entity.

Observations include provider calls, native polls and activation, release,
physical scope starts/outcomes/destruction, delivered values and chunk sizes,
observer counts/outcomes/correlation, original error identity and release before
completion delivery. Both initial and final candidates match all 300 original
observations. No production correction is required for this slice.

The original probe is an additive example in an owned copy of the exact locked
workspace. All 794 original Rust production/test sources and Cargo.lock remain
unchanged. The example, manifest augmentation, source and binary hashes are
recorded separately. An application-owned no-op panic hook contains the output
of deliberately faulting diagnostic callbacks; no production callback behavior
is replaced. All protocol cases require empty stderr.

## C++ extension and lifetime boundaries

Twelve separate C++ cases qualify the explicit ownership adaptation:

- A legacy stream extension retains its business result through inherited
  optional-observer/contextual defaults. These defaults do not invent SQL
  diagnostics or physical statement identity for an opaque provider.
- A SQL-forwarding extension explicitly forwards WakeSignal through the
  contextual hook. Physical activation, correlation and delivered-row counts
  survive the extension boundary.
- Unpolled, partial and Pending streams block commit/rollback until cancellation;
  an exhausted stream permits terminal use. Rejected terminal attempts do not
  consume the transaction. Successful terminal use rejects subsequent work.
- Context close stops Pending native work before scope completion, observer
  delivery and arena reclamation. An unpolled handle starts no native work.

The shared corpus uses a scripted transport, not actual SQLite I/O. Existing
SQLite transaction/cursor integration entries remain in the focused regression
selection. The limited corpus does not qualify every external adapter or
caller recovery after a provider panic.

## Acceptance and evidence

Native and ASan/UBSan each pass 66/66 focused CTest entries using 24 executables,
including fourteen pure Python control entries. New Python controls reject
sixteen corrupt corpora, twenty-four receipts and eleven protocol results,
directly and after import. Incomplete case lists, duplicate/nonfinite JSON and
Boolean/integer confusion are rejected. Six CLI failures verify that invalid
receipts cannot invoke a candidate. Ordinary and optimized Python both pass.

The first C++ probe build failed because test JSON arrays supplied an allocator
twice. The fixture was corrected before initial semantic comparison; the failed
build log is retained. This was not a production runtime failure.

Evidence uses the `transaction_stream_observation_` prefix under
`measurements/migration/2026_11_23_rust_8_2_0/`, including initial/final
comparisons, original-source collection, per-profile source/artifact receipts,
source freeze and an exact replayable transition. Formatting checks all 1,960
handwritten C++ files with the pinned formatter. Module-path verification
checks structure/provenance only. No MIPS/QEMU or physical-device run is claimed.

The original probe's owned source/build directory was removed after collecting
compact evidence, reclaiming 405,833,847 bytes. Source-transition replay and
parent receipts are also removed after verification. Stable preset build trees,
reference checkouts, source and other sessions' caches remain available.

Complete metadata/privacy and broader request/generated/physical observation
corpora, standalone logging, HTTP/storage contracts, generator delivery and
M6/M7 qualification remain open. This checkpoint does not complete M5 or the
whole migration.
