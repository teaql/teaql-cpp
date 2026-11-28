# Immutable generated-symbol foundation

This selected M4 foundation follows the [indexed metadata plan](indexed_metadata_plan.md)
under the exact Rust 8.2.0 and Generator 4.3.0 migration locks. It adds the
dictionary primitives before indexed mutation storage, ledger admission,
descriptor sharing or generator changes. The complete migration remains open.

## Public runtime contract

`EntityTypeId`, `FieldSlot` and `RelationSlot` remain distinct, copyable,
ordered, hashable 32-bit types. They have explicit construction and are not
business/database identifiers. `ModelSymbols` retains the model's original
entity order. `EntitySymbols` preserves entity, fixed-field and relation lookup,
exact source validation order/messages and pointer-based layout equality.
Identical text in independent tables or generations does not establish identity.

C++ literal factories require an explicit generation identity and table
definition identity. Their character template arguments own immutable
program-lifetime data. Dictionaries cannot be constructed from runtime views,
copied or moved into an apparently immortal reference. A local `constexpr`
character array is safe because its characters are copied into static template
storage; returning such a dictionary does not retain stack storage. This is a
construction/lifetime adaptation, not a new Context ownership domain.

Validation uses the existing Context-resource `Result` carrier with static
error text and no allocation. Standard hash adapters serve all three ID types.
Complete raw compact/pretty Debug retains every dictionary field and ID wrapper;
these diagnostics are separate from safe audit/log projections. Public header
and module facades expose the same canonical declarations in `teaql` and
`teaql::core`, without duplicating behavior.

## Exact original observations

The original probe compiles the unchanged
`teaql-core/src/symbol.rs` from the locked reference with the standard library
alone. No Cargo workspace, dependency download or source-function transplant is
needed. It retains actual compiler identity/arguments, copied observer inputs,
linked-binary hash, complete raw output and source hashes before/after execution.
Its source-bound receipt is immutable. Consuming a relocated/recreated original
execution requires a separately qualified receipt transition rather than edits
to the current record's paths or expected outputs.

The common corpus has 32 complete dictionary records. Each includes actual
declarations, validation, entity name, ten boundary slot reads, every declared
and unknown name lookup, complete compact/pretty model/entity Debug, five
integer-width cases for all three ID wrappers, copy/order/hash properties and
four layout-identity decisions. Inputs cover empty/duplicate/unsorted models,
invalid fields and validation precedence, reserved relation names, Unicode,
embedded zero/control characters, long names and 256 fixed fields.

The final native, imported-module and ASan/UBSan observers each match all 32
complete records exactly, without normalization. This corpus does not allocate
more than `u32::MAX` fields; that source validation branch remains present but
is not claimed as executed. Maximum slot/ID reads and integer formatting are
executed independently of such an impractical allocation.

The initial candidate matched 22/32: standard `lower_bound` differed from the
source's right-biased search on duplicate/unsorted layouts. The corrected bounded
search preserves the original results and avoids imposing a sorted-range
precondition while inspecting rejected layouts. Initial raw outputs and source
identities remain in `indexed_symbols_initial_candidate/`.

## Executed qualification

Evidence uses the `indexed_symbols_` prefix in
`measurements/migration/2026_11_23_rust_8_2_0/`.

- The selected native closure passes 31/31. Two separately executed retained
  Core regressions pass 2/2, for 33 selected native checks across the two runs.
  The selection retains 2,208 current raw runtime-state Debug observations,
  53 typed-view and 108 governed graph-Save observations under their existing
  explicit recovery exceptions.
- The selected modules_native closure passes 8/8, including complete dictionary
  comparison, a real imported zero-allocation executable and a mixed two-unit
  header/import consumer. The mixed consumer checks the same dictionary address,
  model address and layout identity across both translation units.
- Relevant ASan/UBSan checks pass 3/3, including the 32-record observer and the
  static/literal ownership and zero-allocation contract. Leak scanning is off.
  No MIPS/QEMU or physical-device execution is claimed.
- Both ordinary and optimized Python validate direct and imported predicates:
  13 malformed corpora, 23 malformed observation sets, 36 malformed receipts,
  six corrupted artifacts and three invalid CLI inputs rejected before candidate
  execution. Full Debug strings and original declaration identities stay bound.
- The pinned compiler accepts two positive cases and rejects eleven API misuse
  cases in both Python modes. These cover ID domain mixing, implicit conversion,
  missing construction, dictionary copies/private storage, runtime arrays/views
  and unowned name lists. Seven imported compiler-result corruptions fail closed.
- Dictionary lookup, validation and static lifetime checks run with default PMR
  allocation disabled and global ordinary/aligned `new` interposed. The kernel
  operations make zero allocations; two deliberate controls prove the
  interposition rejects actual allocation attempts. This is not a whole-runtime
  allocation benchmark or a claim that indexed mutation storage is implemented.
- Current routing preserves every preceding unrelated row and now permits
  independent new current checks. Nineteen corrupt registrations reject, including
  additional historical consumers, owners and direct callers without a fixture.
  The separate positive proves independent current checks are admissible. The
  original historical inputs, contracts and completed receipts remain unchanged.
- Both pinned formatting commands pass for 2,017 handwritten C++ files. The export
  catalog and module-path checks retain their inventory/provenance scope; actual
  imports and mixed execution provide separate semantic evidence.

Initial setup diagnostics remain separate: resolving the Rustup launcher instead
of its actual compiler failed before a corrected original run; the first export
check caught namespace-alias catalog spelling; a requested nonexistent lookup
target stopped a build; two module consumers initially lacked the standard headers
for the standard-library names they used. The corrected consumers include those
headers explicitly. Failed build outputs were not executed or relabeled as green.

Original, compiler, source-replay and corruption-control probes register owned
cleanup at creation and wait for their children. Their disposable outputs are
removed after consumption; compact reports/source witnesses and stable committed
profile directories remain. Shared caches and other sessions are untouched. Exact
removed/retained sizes and final source identities belong to
`indexed_symbols_checkpoint.json` and its closing verification.

## Remaining M4 and migration work

`MutationValues` still uses its existing named representation. Optional symbols
are not yet bound through descriptors, entities, ledgers, graph operations or
generated methods. Implement sparse indexed values and the explicit named
compatibility boundary next, then ledger/layout admission, shared descriptor
ownership and finalized borrowed consumers. Requalify each responsibility before
generation. Other historical/shared guards, complete current installed/module
delivery, M6 and every unfinished M0–M7 exit remain required.
