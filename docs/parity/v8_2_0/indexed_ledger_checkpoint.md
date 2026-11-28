# Generated identities in metadata and mutation ledgers

This is the M4 S3 continuation of the [sparse mutation values checkpoint](indexed_mutation_values_checkpoint.md).
The [stage contract](indexed_ledger_plan.md) preserves the complete M0–M7 objective.
Rust 8.2.0 and Generator 4.3.0 retain their exact locked commits; the generator
workspace and generated artifacts are unchanged by this slice.

## Runtime contracts

Typed `EntityKey::for_type<T>` retains the type's immortal dictionary. Key
comparison still uses the canonical entity name and business ID. Signed and
unsigned representations of a positive integral ID remain the same identity;
dictionary ownership is checked separately. The optional binding appears in
actual compact and pretty diagnostics.

Descriptors admit validated symbols for their canonical name. The metadata
registry indexes each model independently by entity ordinal and verifies the
exact dictionary owner. Its named compatibility path, unbinding/replacement
behavior and custom `MetadataStore` fallback preserve the locked source's
boundaries. Direct assignment to public descriptor metadata retains the source's
raw alias behavior; the validated builder imposes the canonical-name check.
Explicit destination copies rebuild references to their own descriptor nodes and
preserve actual slot order, including holes and aliases. No index retains a User.

Change sets admit direct field slots before inserting an entry. Owner-name,
dictionary and slot failures preserve the source's error precedence. Named-first
entries retain their original key representative while their values retain the
later dictionary binding. Composition checks owners across entity IDs before
importing values or lifecycle intentions. The locked composition operation omits
recovery-only keys from this check; save preflight admits recovery keys separately.

`EntityValues` remains distinct and delegates to the authoritative mutation-value
storage. Graph conversion and canonical-to-storage mapping retain indexed values.
Canonical relation names, native properties and quoted SQL column names remain
separate identities. Duplicate canonical/native aliases reject rather than
overwrite. Writable legacy map access remains an explicit named-storage boundary.

Context lookup and ledger execution admit generated models independently of
business-key equality. Foreign assignment, named-first binding, new, deletion
and recovery paths reject before customer Policy or provider calls and leave
source intent intact. The implementation also visits dynamic keys; complete
finalized dynamic/Policy consumer qualification remains part of S5.

## C++ ownership and regression evidence

An initial native lifecycle test found that some ledger readers inspected raw
arena pointers before checking the Context. The retained failed JUnit and
pre-fix observations identify that failure. Checks now consult Global-owned
scope metadata before ledger/graph access. Twenty-three deletion checks cover
escaped values, ledger reads/writes, lifecycle and trace reads, frame operations
and both composition directions. Explicit copies into Global remain usable after
actual User destruction. Raw references continue to obey their borrow contract.

The unchanged locked Rust runtime executed all ten generated-symbol tests.
The complete original core/runtime crates also executed 176 literal operation
sequences containing 728 steps. Shared observations include raw compact/pretty
change diagnostics, exact errors, key/value ownership, lifecycle sets, registry
replacement and independent cloned indexes. Candidate observations are compared
without normalizing errors or diagnostics. Original source hashes, lock derivation,
commands and disposable-output cleanup are retained in the original receipt.

The literal corpus remains byte-identical after tightening its Python validator
to distinguish Boolean and integer IDs. Preserve the executed validator preimage;
the active gate accepts only the exact declared source replacement. Imported
ordinary/optimized controls reject seven malformed corpora/JSON values, nine
observation corruptions and two changed receipts.

The warmed 1,000-iteration scalar update/read and metadata lookup case reports
zero C++ heap allocations and no additional managed objects or arena blocks.
This is a bounded short-name/scalar test, not a claim that all key construction,
long names, text reads or compatibility-map operations allocate nothing.

Selected native, module, mixed-consumer and ASan/UBSan results are recorded in
`measurements/migration/2026_11_23_rust_8_2_0/indexed_ledger_checkpoint.json`.
Sanitizer leak scanning stays disabled. The checkpoint retains the 876 sparse-value,
2,208 named-state, 53 subtype and 108 governed graph observations under their
existing recovery/Fix exceptions. Historical corpora and receipt owners are unchanged.

## Remaining scope

Shared immutable descriptor contents, their complete 8.2.0 diagnostics and
allocation-free descriptor clones are S4. Finalized borrowed Policy/privacy/Checker
consumers are S5. The public row engine, broader historical routing, generated
delivery, installed consumers and every other unfinished M0–M7 exit remain open.
No full-baseline acceptance, release, GPU adapter, MIPS run or physical-router
execution follows from this checkpoint.
