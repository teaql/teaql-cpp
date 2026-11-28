# Binary values and SQLite storage

This is a focused M1 implementation slice of the locked Rust 8.2.0 migration.
It does not qualify the complete new model-owned JSON codec, generated Binary
model fields, statistical transforms or the full runtime migration.

## Value and ownership contract

`DataType::Binary` and `Value::Binary` are distinct from Text, JSON and List.
The C++ carrier is a Context-allocated `Vector<std::uint8_t>`. Construction
receives an explicit allocation resource, same-domain moves transfer storage,
and destination-scoped copies propagate through nested values and containers.
A borrowed byte span does not extend the Context lifetime.

`try_binary()` borrows only an actual Binary carrier. Typed NULL, ordinary
Base64-looking text and integer lists do not become Binary implicitly. JSON
output is canonical, padded standard Base64. `binary_from_base64()` rejects
invalid padding, nonzero discarded bits, whitespace and URL-safe alphabets.
The existing URL-safe reference-security encoding keeps its separate contract.

## Runtime, SQL and provider boundaries

Declared Binary metadata authorizes Base64 decoding at the existing Context
JSON admission boundary. Empty, NULL and omitted fields retain their separate
meanings; unknown or incorrectly typed input remains an error. This does not
replace or claim completion of Rust 8.2.0's new entity-owned JSON machinery.

SQL schema compilation maps Binary to BLOB. Schema compatibility rejects TEXT
for a Binary property. SQLite bindings make native copies, including a non-null
address for an empty BLOB; a null address would instead bind SQL NULL. BLOB row
decoding copies exact bytes without UTF-8, date or JSON inference. Native row
decoding follows the SQLite storage class, not the spelling of textual content.

Governed dynamic-field storage retains its separate, metadata-checked JSON
payload format. Binary payloads use Base64 inside that format and are decoded
only under a Binary definition. Writes still require a transaction-bound store.
Corrupted noncanonical stored Base64 is rejected with a field-only diagnostic.

List identities, entity keys and relation matching retain the original
`binary:[00, ff, 27]` identity representation. In-memory comparison uses unsigned
lexicographic byte ordering. Diagnostic byte-vector formatting and SQLite
hexadecimal literals preserve exact byte values.

## Privacy

Safe diagnostics redact an entire masked Binary value and mark masked SQL
`MASKED; NOT REPLAYABLE`. Credential values remain protected with plaintext
diagnostics enabled. Intent redaction considers valid UTF-8, hexadecimal,
decimal byte-vector and Base64 representations. Business execution values are
never rewritten by diagnostic projection.

## Verification and historical evidence

Nine candidate contracts cover values, Base64 validation, ownership, real
SQLite binding/decoding, metadata, model-bound JSON admission, identity/order,
privacy and transaction-bound dynamic storage. The privacy fixture supplies
independent literal representations rather than deriving its expectations from
the production collector.

The current checkpoint passed 53/53 selected native tests and 28/28 selected
ASan/UBSan tests, including all nine new Binary cases in each profile. Leak
scanning was disabled as required. Formatting passed for 1,832 handwritten C++
files; the module-path check covered seven packages and 129 production units.
Both reused build configurations were checked again after formatting and
required no recompilation.

The exact unmodified Rust crates pass four additional Binary assertions from
`tests/migration_8_2_0/original_binary.rs`. The original runtime Binary privacy
test also passes. The isolated oracle lock may prune unrelated workspace
members, but every dependency identity is checked against the original lock
before compilation. The successful run explicitly uses the pinned Clang C
compiler and linker. The initial independent-lock and mixed compiler/linker
failures are retained separately.

Candidate results, commands, source hashes and original output are retained in
the [measurement directory](../../../measurements/migration/2026_11_23_rust_8_2_0/).
The active provider decoding regression now expects Binary rather than the old
unsupported-BLOB error. Frozen 5.0.6 comparisons and release evidence retain
their historical meaning; rebinding their changed corpus is an M7 obligation.

No additional runtime dependency, external provider, GBK implementation, MIPS
execution, physical-router execution or new release is established here.
M0/M1 and all later migration stages remain open.
