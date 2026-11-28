# Finalized mutation consumers: implementation and qualification

This continues M4 S5 from the shared descriptor checkpoint. The complete M0–M7
migration remains active. The selected checkpoint is qualified; this document
does not declare a stage or the new baseline complete.

## Canonical values and trusted metadata

`MutationOperation.changed_values` now owns canonical `MutationValues`. Selected
graph fields and frozen ledger projections preserve their dictionary and sparse
NULL/absence state. Runtime scalar admission and governance summaries borrow
values or ordered entries. Retained map-style application calls delegate to the
one compatibility facade; mutable map access remains explicit and can demote to
named storage. No implicit conversion or second writable field store is added.

Typed Checker reconstruction moves the sparse input, removes private hints,
binds the model dictionary and builds a compact row directly. Only actual typed
edits and newly recorded raw Fix intent overlay that original. Query setup and
Checker use the same trusted Context metadata factory/cache. A contextual factory
can use Context capabilities without capturing a process-global Context.

## Borrowed preflight and finalized execution

`LedgerPreflightView` keeps relation discovery separate from mutable checking.
One synchronous view carries recursive hydration; it borrows the current sparse
change set and original values. Target identities and canonical-to-native field
mappings are checked before importing child fields. Shared ledger writes reject
while the view is active, and scope cleanup releases that guard on exceptions.
Customer Fix runs after hydration returns. Context quiescence prevents reclamation
during the synchronous view.

The first sanitizer selection detected a missing lifetime check before the new
original-value borrow inspected its ledger pointer. Reading `memory_resource()`
alone does not validate that lifetime. The borrow now checks the Global-owned
lifetime anchor first. The actual-User-deletion test also scopes its temporary
PMR map before deletion and checks that an expired preflight callback never runs.
Exact failing source, stack/JUnit evidence and preceding successful native/module
receipts are retained separately. Rebuilt native, module/mixed and sanitizer
closures all pass after the fix; the three focused lifetime/borrow/preflight
checks also pass under ASan/UBSan.

Policy, privacy and execution retain the selected const change-set reference.
Dynamic execution borrows that same reference rather than cloning the complete
set again. Mutable SQL preparation owns its explicit working values for allocated
IDs and timestamps. Privacy reads original and reviewed values directly; only
the derived redaction entries are retained. Lifecycle intentions and original
versions keep their existing separate responsibilities.

The real SQLite regression distinguished a registered dynamic owner from foreign
and named-first foreign owners. The initial two foreign cases reached customer
Policy. Model admission now inspects the original frozen scoped keys before
constructing the Policy projection; the lower execution entry uses the same
validator. All three full-path admission cases pass. This closes a gap that
lower-level assignment/lifecycle tests alone did not establish; it is C++
boundary evidence, not a new common dynamic-owner Rust corpus.

## Evidence boundaries

The locked Rust Checker and privacy suites execute 24 unchanged tests. The common
corpus contains 144 typed-checker/policy-value observations. It explicitly reads
the public readonly legacy view before comparing complete diagnostics; allocation
checks cover the runtime before that observation. Preserve the earlier unused-
alias metadata discovery receipt as separate memory-representation evidence.

There are 126 exact common observations and 18 deliberately throwing/panicking
Fix cases covered by the retained C++ exception-restoration guarantee. Each
restored record is checked against the original Rust keep case for the same
input. Failure text, callback counts and findings remain exact. See the
[implementation plan](finalized_consumers_plan.md). This does not change the
user-approved numeric-carrier/Fix exception or the retained graph exceptions.

Selected closures pass 184/184 native checks against 41 linked binaries, 30/30
module/mixed checks against 13 binaries and 83/83 ASan/UBSan checks against 18
binaries. Leak scanning is disabled. Each frontend also reproduces the complete
common corpus with the declared exception-restoration projection. Imported
ordinary and optimized controls reject eight malformed inputs, nineteen changed
observations and four modified original receipts. Source-transition controls
reject five corruptions per mode and reconstruct complete forward/reverse inputs.
The sibling measurement checkpoint binds the final sources, executed commands,
JUnit, binary hashes, failed discovery evidence and scoped cleanup.

The remaining M4 review includes the pending dynamic-Checker path's canonical
versus physical column mapping; a same-named-column admission test does not
qualify that mapping. Historical diagnostic routing, complete M4 acceptance,
generated delivery, installed-package qualification and every other unfinished
M0–M7 exit remain open. No MIPS, router execution, release or generated-artifact
acceptance is claimed.
