# Current sample Info metadata and source checkpoint

The [Info continuation plan](m6_sample_info_plan.md) adds actual source-aware
records to the existing Context-owned sample runtime. The current native
full/focused replays match all 163 inputs, 208 calls and 1,443 complete Info
records. Both real metadata filtering and actual imported record retention
execute successfully. The generated focused ASan/UBSan replay also matches all
23 inputs and 32 calls with leak scanning disabled. The machine-readable
checkpoint binds the final source/artifact checks below.

## Runtime contract

`SampleDataLogMetadata` provides Info severity, the actual selected target and
native `std::source_location`. `SampleDataLogRecord` owns its target/message in
the operation UserContext and retains those real source coordinates. Its
allocator-aware copy explicitly moves retained content into the destination
scope; ordinary wrappers do not extend Context lifetime.

The existing sink keeps `enabled(user_context)` and `info(user_context, message)`.
Its metadata-aware `enabled` overload filters before formatting; `on_record`
defaults to the old callback. Legacy emitters remain message-only. Current
emitters distinguish an explicitly empty target from absent metadata. Missing/
disabled sinks do not format or allocate records, and cross-Context targets
reject independently of logging enablement. Existing callback guards protect
the active Context and sink owner.

The sample state copies the target when the operation is constructed and carries
it through nested model steps. Current compiler-qualified generation supplies
`<C++ domain namespace>::sample_data`; historical emitted implementation and
guidance remain unchanged. Each current publication changes exactly one
implementation target selection, plus current guidance and manifests. No
generated source is edited manually. No new runtime dependency is added.

## Complete observation surface

The unchanged Rust 8.2.0 / Generator 4.3.0 originals remain the authority. Their
real targets retain the Rust crate suffix; the native counterpart uses its
actual C++ namespace spelling. This is the sole Info-record spelling adapter.
Complete original records remain retained. Level, message, order, enablement and
all business, callback, plan, audit, SQL, error and post-close fields stay exact.

Native source records identify real file/function/line/column coordinates at
all six runtime emission sites. Validation checks each coordinate against the
executed header and its sequence/model owner. These native coordinates are
retained separately, without inventing Rust file or line values. The previous
message-facade projection is not used for the source-aware comparison.

The full matrix preserves 30,631 SQL entries, 17,621 callbacks, 2,010 Policy
plans, 10,074 safe audit events and zero physical changes after Context close.
The inherited M4 explicit readonly Debug view remains the bounded observer
operation; no new compatibility exception is accepted.

## Qualification and retained failure

Four unique native runtime contracts pass. The first sanitizer run passes three
and exposes a new test-local PMR string whose destructor ran after
`user_context.reset()`. The exact test source and failure are retained. The
corrected test destroys that input wrapper before polling the operation,
strengthening the owned-target test; its native and sanitizer reruns pass.
Production owners do not change for that fixture correction.

All four final native/sanitized metadata/record callback-close probes return the
required protected termination code 86. Two real module consumers, ordinary
direct and optimized imported, verify typed metadata, actual native source,
explicit Global retention and complete User reclamation. Two selected Java
regressions pass. Source-transition controls admit six positives and reject 102
corruptions per Python mode; Info-record controls admit four and reject 62 per
mode. Both control families use direct/imported helpers. Four additional module
driver attempts reject receipt overwrite.

Only four of 497 production owners change: the log facade, existing sample
state/operations, umbrella aliases and primary module exports. The exact module
catalog and isolated lookup extension adds four namespace exports. All previous
runtime/source/observation checkpoints retain their exact predecessor images.

The maximum observed native User arena peak is 91,933,632 bytes with 15,153
registered objects; Global peak is 5,377,600 bytes. These include observation
machinery and are not deployment RSS. The 512 MiB test allowance does not change
production defaults. Leak scanning is disabled. No physical-device or new MIPS
qualification is claimed.

Final evidence belongs to
`measurements/migration/2026_11_23_rust_8_2_0/m6_sample_info_checkpoint.json`.
It binds the completed generated sanitizer result, pinned formatting of 2,199
handwritten C++ files, module/export checks, source/library/manifests and owned
artifact cleanup. Full external Rust logging-crate API parity is outside this
sample facade. Remaining Business-ID/configuration/source/Assist, pending
compatibility dispositions, historical SQL reconciliation, portable evidence
and complete installed/module/M6/M7 delivery retain their original obligations.
