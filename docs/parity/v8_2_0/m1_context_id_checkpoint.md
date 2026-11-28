# Complete Context ID and canonical creation checkpoint

This follows the [Context ID plan](m1_context_id_plan.md) during the
[M1 foundation audit](m1_foundation_audit.md). The complete M0–M7 migration
remains active. No generator output, public return type, dependency, allocation
domain, directory layout or module export changes in this checkpoint.

## Runtime correction

The locked Generator 4.3.0 creation method passes the canonical model
`ENTITY_NAME` to `UserContext::next_id` before constructing the entity. Context
looks up that name in trusted metadata and supplies its inheritance-root name
to the configured ID generator. Unknown or unregistered entities retain their
requested canonical name.

The C++ Context already implements that behavior. Its application-facing
`EntityQuery::newEntity` instead preferred the old `ID_SPACE_ENTITY_NAME`.
For example, `legacy_academy` cannot find metadata registered as `Academy` and
therefore skips the shared `School` family ID space. The facade now passes
`T::ENTITY_NAME` and lets Context make the authoritative decision. Old generated
constants remain untouched. The failure diagnostic still names the requested
model rather than the family root or a configured generator's private payload.

The new regressions deliberately keep an incorrect legacy alias. They exercise
canonical allocation without registered metadata, inheritance with only the
child registered, metadata replacement after query construction, zero/error
failure before the constructor and managed allocation, and successful recovery
on the same query. Generated Product retains separate new-ledger coverage;
the handwritten derive-only Academy carrier checks constructor order without
claiming a generated stateful model implementation.

## Independent Context observations

The new Rust observer uses the real complete runtime, trusted metadata and
replaceable generator SPI. Counter tests delegate to the actual original
AtomicCounterIdGenerator. The C++ counterpart uses an application-owned
GlobalContext and Context-owned fixtures with a null default PMR resource.

All 24 sequences / 456 steps match exactly: optional configuration absence,
zero, one, maximum unsigned ID, configured errors, terminal counters, family
counters, no/all/child-only metadata registration, replacement metadata, unknown,
empty, whitespace and Unicode entity names. Every step retains all callback
names and the actual result/error text. A separate unconfigured Context after
each sequence detects accidental fallback consumption. IDs are not normalized.

Only the exact previously accepted original telemetry-disabled startup notice
is excluded from stderr admission. Raw stderr remains retained and hash-bound.
Arbitrary, repeated or candidate stderr still fails. The active receipt gate
requires exact Boolean metadata acknowledgements, so `1` cannot stand in for
`true`; ordinary and optimized imported controls each reject 32 corruptions.

## Current native evidence

`m1_current_native.json` in the migration measurement directory binds the
rebuilt native executables, exact selected CTest fixture closure, actual commands,
JUnit outcomes, source hashes and raw logs. All 137 selected checks pass against
21 linked executables, with no skips. The selection combines IDs, creation, exact
scalars, Context roots, Binary/SQLite, model JSON/traversal, joined-family reads,
request trees/envelopes, full query diagnostics/keys and roll-up navigation.
No skip or missing response is accepted.

The complete retained JSON corpus also replays 732 original results against
the current native executable. Its new receipt-validation controls each reject
33 corruptions in ordinary and optimized Python; existing JSON input/type/CLI
controls remain selected. The original Rust execution receipt and outputs are
not rewritten, and a new original JSON compilation is not claimed.

Formatting apply/check covers 2,056 handwritten C++ files with pinned
clang-format 18.1.8. This identity-routing correction has no new asynchronous
ownership or resource-cleanup behavior; the fresh selection uses native only.
Earlier sanitizer and module receipts keep their own boundaries. No MIPS/QEMU
or physical-router execution is claimed.

## Source and artifact boundaries

The completed original Context execution retains clean exact source identities,
fixture, derived manifest/lock, commands, compressed stdout, stderr and results
under `context_id_original/`. The earlier fixture compile failure remains under
`context_id_original_initial_compile/`; it was a missing direct trait dependency
in the observation helper and was corrected without adding a dependency or
changing runtime source. Those two owned attempts reclaimed 748,213,712 file
bytes after retaining compact evidence.

Stable native/module/sanitizer build directories and shared caches remain in
place for the ongoing migration. One-off control and source-replay directories
are removed after use. The source transition captures the preceding checkpoint,
the exact single production correction, acceptance additions and forward/reverse
reconstruction. M1 historical observer routing, complete stage closure and every
other outstanding migration exit remain separate work.
