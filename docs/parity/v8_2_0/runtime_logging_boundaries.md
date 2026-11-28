# Additional RuntimeLogger destination and presentation boundaries

This extends the [first component checkpoint](runtime_logging_checkpoint.md)
without rewriting its 266 inputs, original observations or source freeze.
Rust 8.2.0 remains locked to
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Complete M5 and M0-M7 remain open.

## Public original-source observations

The separate `runtime_logging_boundary_corpus.json` adds 149 observations:
file-URL host and path forms, percent-decoding and dot segments, ordinary-path
terminal components, RFC3339 header dates/offsets/fractions/leap seconds,
human-header structure/control characters and JSON first-line validation.
Every presentation failure also checks that the active file and an out-of-limit
archive remain unchanged. Success checks actual rotation and retained content.

The first complete original/candidate run matched 148/149. Chrono accepts the
Unicode minus sign in the zero RFC3339 offset `−00:00`; C++'s logging header
filter rejected it even though the shared Timestamp parser already supported
that spelling. The C++ filter now accepts it and the public replay matches
149/149. Other nonzero offsets and invalid dates remain rejected exactly as
observed. No reference source or original expected result was changed.

The previously accepted 266 inputs remain an independent regression corpus.
Together the two corpora describe 415 public observations, not every possible
file-URL, native-path encoding or logger integration. Additional encoding and
platform boundaries remain separate from this finite corpus.

## Acceptance hardening

The first attempt exposed an observer bug for an existing JSON object whose
`runtime` member was itself an object. The normalizer used set membership before
checking the member's type. It now requires a string before normalizing event
metadata. Foreign JSON field types, duplicate keys and nested business values
remain observable. Its exact source transition is retained against the first
component freeze; ordinary and optimized Python requalify both valid and invalid
inputs. This changes acceptance tooling, not the runtime's JSON semantics.

The additional boundary gate also requires both the active path and its sibling
lock to remain inside each owned temporary directory. In particular it rejects
a file URL resolving to the temporary directory itself, before executing the
provider. It does not reinterpret that unsafe test setup as runtime acceptance.
Public production URL handling is unchanged by this gate constraint.

New controls cover nine malformed original receipts, ten unsafe destination
forms, thirteen normalization cases and two CLI failures before probe execution
or oracle compilation. The earlier corruption controls remain active. Every
decision uses unconditional checks under ordinary and optimized Python.

## Evidence and remaining integration

Evidence lives in
`measurements/migration/2026_11_23_rust_8_2_0/` under the
`runtime_logging_boundary_` prefix. Original-source receipts retain the failed
normalization run and the 148/149 pre-fix comparison. The independent candidate
replay records 149/149. Both original runs execute all 31 parent logger tests
and their 14 nested process-worker tests without modifying production source.

Candidate qualification includes both public corpora, both sets of ordinary/
optimized corruption controls and the existing native logger/lifetime and
logging regressions. Use its qualification JSON and JUnit records for actual
profile results: native 26/26 and ASan/UBSan 26/26, with final leak scanning
disabled. Format and structural checks are not semantic acceptance.
Consumed one-off source and Cargo target directories are removed; source
fixtures, original observations, hashes and compact failures are retained.

One public API responsibility is still open: Rust's RuntimeLogger configuration
fields are directly mutable, while the current C++ fields are read-only.
Preserve that reconfiguration responsibility with allocator-safe C++ updates
before claiming complete component acceptance. Retargeting and changes to
presentation, name, size and retention need original/native comparisons and
explicit exclusion of concurrent mutation, matching Rust's exclusive borrow.

Next implement trusted Context assembly, application-owned default caching,
SQL/audit sink routing and classified local operation telemetry. Generated
list/request/stream ownership, physical SQL correlation/export and cancellation
cleanup still require shared implementation and executed acceptance. Umbrella/
module exports and installed consumers remain separate work. No new module,
MIPS/QEMU, external adapter or physical-router result is claimed here.
