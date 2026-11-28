# Generated typed roll-up and modifier publication

This component connects the qualified runtime publication owner to the current
C++ generator. References remain Rust 8.2.0 and Generator 4.3.0 at the exact
commits in `migration_targets.lock.json`. It does not close M6 or M7.

## API and ownership

For each forward relationship, `rollUpTo...()` returns the declared parent
request. `rollUpTo...With(parent)` accepts that model's unpurposed generated
request and preserves its result marker. Both lvalue and rvalue sources work;
a purposed source, purposed parent, another model or raw QuerySelection/SelectQuery
is rejected during compilation. Definitions follow all Request declarations,
so the parent need not precede its child in the model.

For the retained acceptance model, application code uses:

```cpp
auto Q = user_context.queries<query_factory>();
auto source = Q.enrollments().aggregateCount("rows");
auto parent = source.rollUpToSchool();
parent.withRankIs(std::int32_t(2));
auto request = std::move(source)
                   .comment("Read the eligible enrollment population")
                   .purpose("Summarize enrollments by school");
const auto& rows = require_value(request.executeForRows(user_context).wait());
```

The generated adapter supplies relationship, storage and native method metadata
to the runtime's `rollUpTo` operation. It moves the returned parent without
copying away its publication identity. Passing `std::move(parent)` transfers
that identity; passing an lvalue makes an ordinary independent snapshot. Later
modifiers on the returned parent remain visible to linked sources. Execution
uses the runtime's existing first-poll target resolution.

A default parent inherits the source allocation domain, including Global.
Bindings still belong to UserContext: closed bindings fail, User/Global capture
requires an explicit destination copy, and Global rebinding is explicit. No
shared ownership, private arena, hidden default allocator or new resolver is
introduced. Result markers remain unconstrained until an operation requires an
entity; no marker object is allocated.

## Complete modifier publication

Current generated fluent modifiers enter the runtime publication scope before
their first change. Nested runtime calls and final model-specific operation
metadata therefore publish once after successful completion. Recursive
`enhanceChildrenIfNeeded` also has one outer scope. A throwing modifier retains
the last successful published target; this guarantee does not promise rollback
of the builder's unpublished local state. A later successful modifier may
publish that local state. Historical 5.0.6 output does not acquire the new hook.

Current Assist describes parent returns, value/move behavior, allocation domains,
first-poll resolution and rich compact-row enhancements. Historical Assist keeps
its original version's contract. Generated files are produced by the emitter;
none is edited by hand.

## Qualification

The maintained generated-API peers compare complete observations against the
sealed original public probes:

- Ten live publication snapshots cover nested links, copy freezing, statistical
  parents, navigation replacement, independent business filters and repeated
  targets. One is raw-exact; nine carry declared native method spellings.
- Twelve parent-execution phases cover intent staging, unpolled creation/drop,
  seven execution entries and comment refusal. All use declared native spellings.
- Two actual SQLite cases retain the complete populations and all three physical
  parameterized statements. Changing the parent before first poll changes the
  population exactly as in the original runtime.
- Twenty earlier request-state observations pass with the new emitter: seventeen
  raw-exact and the same three previously declared native spelling adaptations.

The four roll-up spelling correspondences are `roll_up_to_school` /
`rollUpToSchool`, `roll_up_to_school_with` / `rollUpToSchoolWith`,
`roll_up_to_platform` / `rollUpToPlatform` and
`roll_up_to_alternate_school_with` / `rollUpToAlternateSchoolWith`. Each declared
occurrence is checked before adaptation. Receipts retain the raw original,
adapted expectation and complete actual record; every other byte remains
authoritative. This follows the agreed language naming rule and adds no
correctness exception.

Native and selected ASan/UBSan workflows verify typed markers, copy/move identity,
domain refusals, actual Context deletion and explicit Global rebinding. A real
upstream allocator refuses each allocation reached by one generated relation
modifier, checking last-publication preservation and subsequent recovery. Every
owned arena block is returned. Leak scanning remains disabled.

Selected Java checks pass 98/98. Ordinary and optimized Python exercise both
direct and imported helpers: each roll-up oracle family rejects 21 shared
corruptions and 12 native-spelling corruptions per module. The unchanged
484-input runtime source gate rejects 26 corruptions per Python mode. Acceptance
uses unconditional checks.

The original compiler receipts and artifacts are reused as sealed metadata
fixtures. Four fresh C++ emitter runs are explicit replays, not fresh formal
Rust compiler jobs. Runtime production sources remain exactly those of the
[parent execution checkpoint](m6_parent_execution_publication_checkpoint.md).
Compiler/linker processes finish before execution; disposable outputs are
removed while source fixtures and compact evidence remain.

The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_generated_rollup_checkpoint.json`.
It retains two invalid initial attempts: a formatter changed the first probe
during verification, and the first domain test expected invalid_argument where
the established foreign-Context contract raises ReferenceError. Neither attempt
is relabeled as successful semantic acceptance.

Current module/installed delivery, complete option/configuration branches,
inherited views, model JSON, expression diagnostics, full generated governance
and graph workflows, remaining Assist and final M6/M7 acceptance remain open.
