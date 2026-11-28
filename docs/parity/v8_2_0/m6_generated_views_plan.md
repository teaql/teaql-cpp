# Current generated readonly view integration

This continuation implements step 4 of `m6_runtime_adapter_plan.md`. It follows
the separately qualified generated roll-up component; that component's receipts
remain bound to their original producer source and generated fixtures.

## Locked contracts

Generator 4.3.0 emits each entity's native identity and its direct children's
subtype metadata. Rust 8.2.0's derive validates `_type_` before native field or
dynamic-property decoding. Missing/ordinary NULL means no retained hint; text
must name the static view or one declared direct subtype. A deeper descendant,
ancestor, unrelated type, TypedNull or non-text value is rejected with the
original EntityError. This is a shallow readonly presentation identity, not
dynamic dispatch to another repository, Checker or mutation owner.

Runtime-generated carriers keep the admitted identity in EntityRuntimeState and
omit `_type_` from ordinary dynamic properties and mutation values. Public
`runtime_type` falls back to the static view when no hint is installed. JSON
presentation carries an installed hint without granting mutation authority.
Same-domain copies and shared-graph attachment retain their loaded-view identity;
explicit destination copies retain it without extending the original Context.
Fresh mutation roots do not acquire another view's hint implicitly.

## Implementation and acceptance

1. Reuse the qualified `RuntimeSubtypeIdentity`, `decode_runtime_subtype` and
   EntityRuntimeState owners. Emit literal identities from complete compiled
   metadata, including direct children, rather than reconstructing a recursive
   descriptor graph or accepting arbitrary model strings.
2. Add current generated decoding/installation and the application-facing
   `runtimeType()` adapter. Preserve the runtime protocol's `runtime_type()`
   spelling and historical 5.0.6 generation. Keep reserved `_type_` out of the
   ordinary dynamic carrier while retaining the original compact snapshot.
3. Compile a maintained public probe against unchanged original generated Rust.
   Compare native/child/deep/ancestor/unrelated/malformed hints, error order,
   runtime identity, dynamic presence, JSON and mutation values. Do not derive
   expected observations from C++ behavior or normalize mismatches.
4. Exercise real generated joined SQLite queries, partial selection, type
   grouping and child enhancement. Verify that a parent result retains its
   parent C++ type while reporting only the admitted next subtype. Use audited
   persistence to verify that readonly hints do not change the mutation owner.
5. Check actual Context deletion, explicit destination retention and relevant
   selected ASan/UBSan paths. Update current Assist and the capability ledger
   only for demonstrated behavior. Current module/installed delivery and the
   complete inherited graph/JSON/expression/governance matrix remain separate
   M6/M7 requirements.

Runtime production changes are not presumed necessary: if existing qualified
owners prove insufficient, record and qualify an explicit bounded source
transition before using a new mechanic from generated adapters.

The actual SQLite comparison now identifies two integration defects. Generated
inherited identity projections omit the inherited version, changing selected
column order; current identities must follow the locked template's complete
predefined fields. Separately, C++ Core `apply_list_limit` still recursively
bounds relations and child enhancements. Rust 8.2.0 bounds only the outer
materialized result. Preserve the existing source/preimages and qualify that
single Core function transition with complete public preparation observations,
real physical SQL and relevant generated regressions. The old query-model tests
remain historical 5.0.6 receipts under the explicit dispatcher; they must not be
rewritten as new-reference tests.
