# Finalized indexed mutation consumers

Continue M4 S5 from the shared descriptor checkpoint: 479 production and
1,177 acceptance inputs. Preserve the complete M0–M7 migration, the locked Rust
8.2.0 source and every approved compatibility exception. In particular, numeric
carrier differences alone must not trigger customer Fix.

## Implementation order

1. Carry canonical `MutationValues` through `MutationOperation.changed_values`.
   Graph selection and ledger construction preserve optional model symbols and
   sparse fields, including explicit NULL and dynamic `#code` changes. Keep
   ordinary snapshots, mutable Checker values and finalized plans distinct.
2. Scalar admission, governance summaries and privacy classification borrow
   ordered entries or individual values. These runtime consumers must not
   materialize the legacy map. Preserve the single frozen change-set reference
   shared by Policy, privacy and execution, and preserve lifecycle/version roles.
3. Typed Checker reconstruction moves the sparse original, removes private
   hints, binds the entity's symbols and creates the compact row directly.
   Merge only actual typed edits and new raw Fix intent. Preserve NULL, absent
   fields, alias validation, rollback, exception restoration and automatic-field
   rules. Metadata comes from the trusted Context capability.
4. Retain explicit named compatibility operations for application policies.
   Mutable map references remain a deliberate compatibility boundary. No
   implicit `MutationValues`-to-map conversion or second writable value store
   is introduced; exact source transitions qualify handwritten adapters.
5. Preserve `LedgerPreflightView` as a separate synchronous responsibility.
   Relation hydration borrows one view through recursion, maps canonical ledger
   names to native storage and admits target identities before importing fields.
   Reentrant writes through shared ledger handles reject while the view is live;
   Context teardown cannot reclaim its storage. Customer Checker/Fix runs outside
   this view. Warmed reads and original-snapshot access are measured independently.
6. Admit every frozen scalar/dynamic owner and separate lifecycle intention
   before constructing a customer Policy plan. Reuse the same admission rule at
   execution rather than allowing a named key to hide its bound generated model.
   Qualify this at an actual SQLite audited-Save entry, with a trusted-owner
   control and zero writes for rejected owners.

## Reference observations and C++ ownership adaptations

The common corpus contains 144 typed-Checker and public policy-value observations.
It performs an explicit readonly legacy view before rendering full diagnostics;
allocation measurements separately verify that the runtime's borrowed reads do
not create that compatibility map. Do not infer allocation behavior from a Debug
observation that explicitly requests the legacy view.

Eighteen reference cases deliberately panic inside eligible customer Fix. Rust
leaves its taken input empty during panic unwinding. The existing C++ kernel
restores sparse input before propagating a C++ exception; retain that guarantee.
Expected restored diagnostics come from the corresponding unchanged Rust `keep`
operation, while exception text, callback counts and findings remain exact.
Record 126 direct matches and 18 explicit exception-restoration adaptations
separately. Never describe all 144 as unqualified byte-for-byte parity.

An earlier retained discovery uses a model with an otherwise unused forward
alias. Locked Rust's mutable alias compatibility access demotes its values to a
named map; C++ keeps the same fields indexed. Retain the original raw receipt and
qualify alias/NULL/hint behavior separately from this allocation representation.
The final canonical-model corpus preserves every business input and callback
operation; it does not establish identical alias-cache internals in both runtimes.

## Acceptance

The selected common corpus contains 144 operations. It explicitly requests a
readonly named compatibility view before rendering Checker diagnostics; this
keeps diagnostic cache state an intentional public operation. Independent C++
allocation checks measure the runtime's borrowed path before that observation.
An earlier discovery run retains the locked source's incidental named-map
demotion when unused forward-alias metadata is present. Canonical Checker cases
and explicit alias-mapping tests have separate fixtures; the discovery receipt
is retained and is not rewritten as canonical parity evidence.

Eighteen common inputs deliberately panic/throw inside customer Fix. The existing
C++ guarantee restores the sparse input before propagating an exception, whereas
Rust panic unwinding leaves the temporarily taken record empty. Keep this C++
exception guarantee. Its expected restored record comes from the locked Rust
`keep` observation for the same input, not candidate output or diagnostic
normalization. All callback counts, failure text and findings remain exact.
Report 126 exact observations and 18 explicit exception-restoration adaptations,
rather than claiming 144 identical observations. This is separate from the
approved numeric-carrier/Fix exception, which remains unchanged.

Execute unchanged locked-source tests for affected Checker/Policy contracts and
shared literal operation sequences against the actual reference crates. Compare
complete operation fields, symbol identity, ordering, NULL/absence, diagnostics
and errors. Exercise graph/ledger selection, typed and dynamic owners, actual
SQLite writes, pre-Policy rejection and unchanged frozen data after live-ledger
edits. Retain the approved recovery/Fix exceptions in graph regressions.

Use native affected targets first. Imported and mixed consumers qualify changed
public types; ASan/UBSan qualifies Context lifetime and suspended work, with leak
scanning disabled. Measure borrowed reads separately from construction and legacy
map access. Test actual User deletion and explicit destination retention.

Capture existing-source preimages before editing. Keep historical corpora,
expected results and receipts immutable. Python validation must work under
ordinary and optimized execution, including imported corruption controls. Format
with both pinned commands, verify paths/exports, and reconstruct the complete
source transition before sealing this selected checkpoint. Retain compact
evidence and remove only verified task-owned disposable outputs.

Full M4, historical diagnostic routing, generated delivery, installed-package
qualification and every unfinished M0–M7 exit remain open until their own evidence
is complete. This plan does not authorize a release, tag or push.
