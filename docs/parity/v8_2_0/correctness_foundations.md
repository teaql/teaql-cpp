# Correctness foundation migration

This is partial M1 implementation evidence for the exact Rust 8.2.0 and
Generator 4.3.0 sources in `migration_targets.lock.json`. It does not close M1
or establish complete runtime or generator parity.

## Identity reservation and entity creation

The atomic ID counter returns an ID-generation error at exhaustion and keeps
the terminal counter unchanged. Its final nonzero `u64` value remains usable;
concurrent callers cannot allocate duplicate or wrapped IDs. Context admission
rejects a configured zero and propagates configured errors without consuming a
fallback ID. The optional lower-level generator result remains distinct from
`next_id` admission.

Generator 4.3.0's `request/index.stg` reserves the identity before constructing
the entity. Its Rust facade returns an entity directly and panics with the safe
`ENTITY_ID_RESERVATION_FAILED` marker if reservation fails. The C++ `newEntity`
facade retains its reference return type and throws `std::runtime_error` with
the same marker and canonical model identity before allocating the entity.
The exception owns its message, which contains no configured generator payload
and remains readable after Context destruction.

The existing C++ `ID_SPACE_ENTITY_NAME` convention remains in use. Resolving
joined descendants through registered inheritance-root metadata still needs
separate implementation and qualification. Fresh Context runtime handles share
the loaded graph while retaining independent mutation ledgers; this migration
does not merge those ledgers.

The active ordinary entity-query regression now expects failed creation to
reject. The unchanged C++ 0.1.0 checkpoint retains its 5.0.6 permissive-creation
test, historical SDK, and original qualification. Updating the active test does
not relabel that older behavior as 8.2.0 acceptance.

## Exact scalars and Context admission

`Value::try_i64` and `try_u64` accept Decimal values only when they are integral
and representable. `try_i32` additionally enforces signed 32-bit endpoints.
The lower-level Decimal conversion API retains its own Rust-compatible
truncation behavior; changing Value admission does not redefine Decimal.

`PropertyDescriptor::is_int32` distinguishes modeled Integer width from a wider
native/storage carrier. Copies preserve it. The `integer32` metadata builder
rejects incompatible types and identity/version roles. The existing Context
JSON path validates that width before producing a row, including physical
column aliases, without inventing zero for omitted or null input.

Boolean and numeric validation use the bound UserContext's metadata after
custom Fix. The same intrinsic rules validate the final CREATE payload without
repeating Fix. Final mutation-plan review validates every operation before
looking up or invoking customer Policy; it does not repeat full-object
requiredness on sparse changes. Typed SQL nulls are interpreted as null at this
final-plan boundary while borrowing the existing map rather than copying it.

Intrinsic findings retain canonical field locations and declaring model names.
They contain the expected type and omit rejected input/system values. A custom
finding at the same invalid-type location is not duplicated.

## Evidence and limitations

The [measurement directory](../../../measurements/migration/2026_11_23_rust_8_2_0/)
retains commands, source hashes, native outcomes and original-source results.
The preceding foundation checkpoint passed 25 native tests and 18 targeted
ASan/UBSan tests, with leak scanning disabled. Formatting passed for 1,824
handwritten C++ files. The module-path check passed for the seven packages; it
checks structure and retained 5.0.6 provenance, not 8.2.0 semantic parity.
The original unmodified Rust scalar runs passed 51 tests: 16 core Value tests,
16 numeric-validation tests, one Boolean CREATE-payload test, and 18 final-plan
tests. The original ID component harness separately passed four tests; its
minimal error carrier does not qualify the complete Rust Context or error SPI.

Pre-implementation failures and corrected fixture failures remain recorded.
The first concurrency harness used a Context from the wrong thread; the first
creation harness assumed a shared Context mutation ledger; the first Fix
fixture omitted a required CREATE field. Those fixture failures are not
evidence of additional runtime defects. Their corrections preserve Context
thread confinement, independent ledgers and requiredness checks.

The [Context-root implementation slice](context_root_admission.md) adds
model-owned pre-Fix admission and selected graph diagnostics. Context-root
recovery integration, complete post-Fix graph/version validation,
canonical member/storage vocabulary bridging, new model-owned JSON codecs,
Binary values and generated-library delivery remain open. Passing the focused
foundation checks cannot qualify these wider responsibilities or later stages.
