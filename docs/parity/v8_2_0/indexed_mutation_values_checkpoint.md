# Sparse mutation values checkpoint

This continues M4 S2 from the immutable symbol foundation. The complete M0–M7
goal remains open. Follow the [implementation contract](indexed_mutation_values_plan.md)
and the [remaining metadata sequence](indexed_metadata_plan.md).

## Runtime behavior

`MutationValues` retains separate named and indexed representations. Indexed
values store ordered fixed slots and named extras, carry their exact immortal
`EntitySymbols` owner, reject foreign layout writes and return absence for foreign
slot reads. `MutationField` retains fixed identities or owned names; its equality
and ordering compare names independently of layout admission.

`named_entries()` and callable `fields()` merge sparse slots and extras without
building the legacy map. Consuming `into_fields()` keeps fixed entries first.
Clones reset the named cache; read-only legacy access builds that cache lazily.
Every mutation invalidates it. Writable `.fields` access demotes to named storage.
Insert, Update and Recover builders use direct insertion and retain a binding.
Snapshots and provider-generated values remain distinct types.

The existing C++ `.fields` map facade preserves common map operations, allocator
construction, mutable ranges and same-resource node transfer. C++20 needs a
dedicated lvalue conversion to avoid ambiguous const-map/moving-map overloads.
Const rvalue wrappers require a named const borrow or explicit destination copy.
Template deduction and map-pointer boundaries use explicit runtime adapters;
generated sources are not hand-edited.

## Ownership

Every payload, nested value, name and cache uses the explicit resource. Context
arenas register private payload cleanup without issuing extra managed object IDs.
Private boxes borrow those registrations and never extend Context life. Scope
checks consult Global-owned Context metadata before touching a deleted User
arena. Ordinary wrappers can be destroyed after User deletion without destroying
freed payloads again. Raw map/value references still obey their borrow contract;
arbitrary standalone resources retain their ordinary owner lifetime.

Binding transfers fixed payloads and unknown-name nodes. Same-resource map
consumption preserves nodes; foreign retention copies before clearing the
source. Mutable compatibility conversion reserves its throwing allocations
before moving values. No query-private arena or shared ownership is introduced.

## Evidence and remaining work

The unchanged locked Rust crate executed 81 shared sequences with 876 complete
operation states. Observations include raw compact/pretty Debug, cache state,
ordered names/identities, replacements, NULL, nested values, NaN, invalid-slot
precedence, same-content foreign layouts, map/row conversion and merge.

The historical C++ 0.1.0 replay executed seven native and eight module checks,
including complete original source fixtures. Each frontend matched 2,048
observations: 120 mutation diagnostics, 1,688 mutation model calls and 240
additional mutation boundaries. The initial runner printed a copied summary
count; its immutable execution report and raw results have the correct counts.
The exact initial runner is archived and the active CLI derives its summary from
validated evidence. This presentation correction changes no original operation.

Selected current profiles passed 90/90 native, 28/28 modules and 16/16
ASan/UBSan checks with leak scanning disabled. The public compile boundary passed
three positive and six negative cases. Ordinary/optimized controls reject eight
corrupt corpora, 13 changed observation sets, 19 changed receipts and two invalid
CLI paths before candidate execution. Dedicated registration controls reject 14
corrupt routes per frontend; prior entity-runtime controls retain their 19
corruptions and actual fixture-failure blocking checks.

Final profile results and source replay are recorded in the sibling measurement
checkpoint. The failed initial broad selection retains its old NUMERIC assertion
and registration timeouts. The dialect and old test are unchanged from their
respective 8.2.0 and 0.1.0 sources. Current DECIMAL_TEXT integration passes; broader
historical SQLite routing remains open. Historical results do not establish current runtime
acceptance. Registry/ledger symbol binding, immutable descriptor sharing,
finalized borrowed consumers, M6 generation and complete current installed/module
delivery remain separate requirements. The existing recovery/Fix compatibility
exceptions remain unchanged. No MIPS or physical-device execution is claimed.
