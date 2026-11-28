# Stream capture decision checkpoint

This M5 slice follows the [qualification plan](stream_capture_decision_plan.md)
against Rust 8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` and the
retained Generator 4.3.0 reference. Native and ASan/UBSan each pass 61/61 focused
CTest entries.
The complete M0-M7 goal remains active.

## Public observation and correction

A shared 256-case corpus exercises public EntityDataService::fetch_stream in
both runtimes. It combines sixteen four-read SDK diagnostics scripts, two
select-log settings, ordinary/dynamic-field streams and four consumption modes:
unpolled handle, one chunk, exhaustion and cancellation while Pending. The
provider records request debug/capture flags, observer presence, capability and
intent-classification reads, delivered chunks/rows and exactly-once closure.

The initial C++ candidate matches 128 cases. Every select-log-disabled case has
an extra capability read. Sixty-four cases also differ in each of request
capture, debug capture, observer presence and intent classification. The initial
receipt retains the candidate/probe/production hashes and complete mismatches.

Two boundaries required correction. The diagnostic-source adapter previously
read the SDK capability while constructing an operation, even for empty
aggregate arguments. It now defers nonempty diagnostic augmentation until first
poll and skips the read for empty arguments. The stream's saved capture decision
now constructs its observer without rechecking the live capability. Ordinary
query helpers retain their source-defined live check and share the same observer
constructor, Context binding and privacy callback.

The corrected candidate matches all 256 observations exactly. A separate C++
negative aggregate-request regression checks that construction invokes no SDK
capability, diagnostic classification or provider work. Enabling or disabling
diagnostics before first poll controls the diagnostic-child classification.
This regression does not claim successful relation-aggregate execution.

## Reference and validation scope

The original probe is an additive example in an owned copy of the locked
workspace. All 794 original Rust production/test files and Cargo.lock remain
unchanged; the example and manifest augmentation are recorded separately.
The comparison covers the named runtime/provider observations. The exact
retained Rust disabled-standard-telemetry startup notice is accepted outside
that protocol; other unexpected diagnostics or extra result lines are rejected.

The provider implements ordinary and dynamic stream SPI and validates its
dynamic storage binding, but performs no SQLite or dynamic-value storage I/O.
Observers are retained until source close without emitting invented SQL. This
is a direct shared comparison of the runtime dispatch boundary, not full
stream/SQL/privacy or generated-library parity.

Python validation rejects twelve corrupted corpora, fourteen receipts and
eleven protocol results both directly and through imported helpers. It also
rejects duplicate/nonfinite JSON, distinguishes Boolean from integer values,
and verifies six CLI preflight failures occur before candidate execution.
Ordinary and optimized modes both pass these controls.

## Evidence and remaining work

The direct shared comparison passes 256/256. Each selected profile passes
61 CTest entries, including the shared corpus and corruption controls in both
Python modes, the diagnostic-timing regression and retained observation/lifetime
checks. Each profile rebuilds twenty-three selected executables and records
source/gate/binary hashes. Formatting applies/checks 1,959
handwritten C++ files. Initial probe-only compile diagnostics are retained:
the C++ fixture needed an explicit move for its noncopyable error and could not
format an unsigned executor error; the Rust fixture needed the public dynamic
provider module path. No reference production or test source was edited to
resolve those fixture issues.

The failed original compile's 397,853,713-byte directory and successful original
probe's 413,352,899-byte directory are removed after retaining compact evidence.
Exact source replay, reference/source/input/binary hashes, commands and final
artifact measurements are retained in
`measurements/migration/2026_11_23_rust_8_2_0/stream_capture_decision_checkpoint.json`.
Owned parent/replay material is removed after verification; stable native and
sanitizer preset outputs remain available. No shared cache or other session
is cleaned.

Other metadata/privacy and stream/transaction extension boundaries, broader
request/generated/physical observation corpora, standalone logging, HTTP/storage,
generator and M6/M7 delivery remain required. Leak scanning stays disabled.
