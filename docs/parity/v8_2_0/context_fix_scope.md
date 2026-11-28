# Context Fix migration review

This M2 work uses Rust 8.2.0 at the exact migration lock. Clock/collector and
Resolver mechanics have selected native, sanitizer and named-module acceptance.
The subsequent [mutation-aware Checker checkpoint](checker_mutation.md) qualifies
selected split hooks, final values, local restoration and storage bridges.
Complete Save/graph restoration remains open. The JSON evidence is separate.

## Responsibilities retained from the reference

`entity_save.rs` binds Fix time and evidence to one UserContext. Graph execution
captures business time when first polled. Nested standalone checks in that
Context reuse the snapshot; another Context and a newly nested graph capture
independent snapshots and evidence. Pending polls, cancellation, failure and
scope restoration retain these boundaries.

`context_fix.rs` retains distinct ContextFixInput, opaque ContextFixError and an
injectable ContextFixResolver. Default `now` uses business time. Default
`uniStr` uses cryptographic randomness and an optional prefix. Provider failure,
unsupported functions, incompatible typed results and nested non-finite values
produce field findings without exposing provider diagnostics. External async
preparation belongs before Save; this synchronous SPI cannot await it.

`checker.rs` adds managed/custom Context field metadata and a mutation-aware
Checker entry. Split typed Fix runs for creates or effective business changes.
Validation still runs for unchanged objects. Sparse values, loaded/dirty sets,
canonical/storage vocabulary, new raw setter intent and isolated checker ledger
views survive typed materialization without inventing mutation defaults. The
final merged values, rather than only a typed view, receive model validation.

The wider M2 Save/restoration work must also preserve no-op/cancelled children,
recovery as distinct intent, finalized scalar/version checks before Policy,
actual SQLite changes, outer transaction ownership, rollback and retry state.
Fix clock qualification alone will not establish that wider behavior.

## Implemented clock and collector mechanics

UserContext::fix_time reads the installed BusinessClock outside an activation.
A graph captures that clock when first polled, independently of an enclosing
graph. Its later polls and cancellation reuse the snapshot. GraphFixActivation
checks the state arena against the requesting Context. Returning from a nested
Context restores the previous activation.

A standalone Context Checker call owns a stack activation whose evidence uses
its User arena. It reuses an enclosing activation only when that Context owns
it. Normal return publishes a copied evidence vector; an exception restores the
activation and leaves the preceding completed evidence. A returned Checker
finding still follows normal Fix completion, matching the original runtime.
Closing a Context waits for its asynchronous cancellation under the active
snapshot before object destruction and arena reclamation.

The earlier graph_fix_tests.cpp expectation that a sibling inherits the current
application's Fix time/evidence is updated to the locked 8.2.0 behavior. The
5.0.6 receipts retain their historical source hashes and results.

## Implemented Resolver service

ContextFixInput borrows entity, field, function, argument strings, status and the
captured time for one synchronous resolve call. ContextFixError has no payload
or nested cause. ContextFixResolver remains an independent application-owned
interface; ContextFixDecoder is the C++ JSON conversion customization point.

Install a registered User or Global resolver through set_context_fix_resolver
or with_context_fix_resolver, using an explicit owner or checked Ref. Borrow
validation rejects unrelated User ownership and expired resources before virtual
dispatch. Synchronous guards protect the requesting Context and a distinct
provider owner against callback-time reclamation. Successful values use User
memory; explicit destination copies support longer retention.

The default now result is a signed millisecond value from business time. uniStr
combines an optional prefix with 16 OS-random bytes rendered as 32 lowercase hex
digits. References and unique strings share the existing entropy implementation;
no additional dependency is introduced. Linux EINTR, partial reads and the
ENOSYS device fallback have controlled tests. Other entropy failures report a
field finding instead of using a clock/counter fallback.

An installed resolver takes precedence over the defaults. Opaque provider
failures, C++ provider exceptions, unsupported defaults, non-finite value trees
and incompatible target types produce InvalidType with declaring entity and
field location. Input/system values and raw provider diagnostics are absent.
Expired checked-reference errors retain their explicit C++ lifecycle behavior.

Strict conversion preserves successful nullable results and rejects NULL-to-
required defaults, numeric strings as integers, numeric booleans and invalid
integer widths. Scalar, JSON, nullable, Context vector/map and application-owned
custom targets share the conversion entry. Nested strings/containers retain the
User allocator. Caller-owned Checker eligibility and governed persistence remain
separate responsibilities.

## Evidence and remaining qualification

Eight clock/collector cases failed on the preceding C++ implementation and
passed after the common runtime fix. Nine Resolver cases then passed, including
actual entropy failures and Context/provider close guards. These initial native
17/17 results precede final formatting/profile receipts and are retained in
context_fix_scope_before.json and the initial test logs.

original_context_fix.json records 3 Resolver tests and 4 scope tests against the
unmodified exact Rust runtime. Both filtered runs passed with the original Cargo
lock; no reference source changed. The isolated target was removed after use.

The explicit pause interrupted the final builds. The resume audit records
missing process handles, terminal process inspection and incomplete build logs;
no interrupted build is treated as acceptance. Resumed builds reused the same
stable native, sanitizer and named-module directories.

The final native selection passed 53/53, including the 17 new cases, preceding
model JSON checks, Checker/clock, graph preparation, Policy and reference
regressions. The focused ASan/UBSan selection passed 29/29 with leak scanning
disabled. One independent import teaql_runtime consumer passed both the default
and custom Resolver paths. Formatting apply/check passed for 1,852 handwritten
C++ files; module-path verification reports seven packages and 134 active
source units, as structure/provenance evidence only.

context_fix_native.json, context_fix_sanitize.json and
context_fix_modules_native.json bind source hashes, commands and case outcomes.
The [section-level contract ledger](context_fix_contracts.json) distinguishes
qualified clock/Resolver mechanics from the open Checker and Save sections.
These selected checks do not close M2 or the full migration.

## Remaining Checker and Save work

The first three responsibilities below now have selected qualification in the
[Checker checkpoint](checker_mutation.md); its detailed boundaries and receipts
supersede their earlier pending status. This clock/Resolver receipt remains
historical and does not independently qualify those later changes.

- Retain managed/custom Context field metadata and the mutation-aware Checker
  entry. Split typed Fix must run for creates or effective business changes,
  while standalone validation also runs for unchanged objects. Save can skip
  Checker only through its separate proven-restoration/reference path.
- Isolate typed Checker ledger views. Preserve sparse loaded/dirty fields,
  canonical/storage vocabulary and new raw setter intent without reapplying
  stale caller intent over a direct repair. Validate the actual merged values.
- Restore automatic fields after rejected Fix and when final business repairs
  cancel the initial effective change. Missing original snapshots and dynamic
  changes retain their distinct eligibility semantics.
- Qualify no-op/cancelled children, distinct recovery intent, version transitions,
  Policy ordering, real SQLite rows, rollback, outer transaction ownership and
  retry restoration. Clock and Resolver success do not establish these paths.
- Deliver generated split hooks and function adapters through M6 only after
  their shared runtime owners pass. Existing generated artifacts remain intact.

Commands, hashes, failures and profile results belong to the
[measurement directory](../../../measurements/migration/2026_11_23_rust_8_2_0/).
