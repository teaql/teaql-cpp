# Generated inherited graph and configured validation

Current disposition (2026-11-29): the user explicitly chose correct C++ behavior. D1 and D2 are accepted as the two bounded exceptions in [the decision receipt](accepted_inherited_exceptions.json). The [final handoff](final_baseline_handoff.md) completes D7. Earlier pending statements below retain their pre-decision checkpoint meaning; original observations remain unchanged.

The raw inherited graph corpus matches all 28 complete original observations
in native C++. Explicit Context Checker execution also matches all 16 original
observations. Eight integrated projection/root-bound observations match,
including two that reach the complete-scalar guard with the Context root loaded.
The prepared graph path has 26 exact records and two scenes awaiting one
compatibility decision concerning committed audit failure. This component,
M6, M7 and the overall migration are not complete.

## Model and actual execution

The locked Generator 4.3.0 / Rust 8.2.0 model has a three-class Document root
hierarchy, a two-class Entry hierarchy, a trusted Tenant root, PascalCase model
JSON and English/French messages. Independent observations retain every column
in all six physical tables. Complete Q/E reads, configured JSON text and
values, SQL, pending changes and versions, Fix/Check order, Context resolution,
Policy plans and audit payloads remain in the receipts. E and codec reads add
no SQL.

The original descendant APIs expose inherited scalar fields, but do not emit
ancestor-owned reverse-collection Q/E accessors. Collection observations use
their actual declaring Document API. This is a source capability boundary;
the fixture does not invent a descendant accessor.

## Pending-only joined composition

The raw corpus demonstrates that a new joined child with unset inherited
required Context fields terminates the intended mixed-write scenario with a
required-field error. All 28 complete C++ records match this source behavior.
That equality does not qualify the commit, validation or concurrency cases
that the early error prevents from executing.

Separate observers invoke the generated Checker's public typed Fix hook on
the actual new child before composing pending intent. Preparation performs no
SQL or Save. The enclosing parent Save still owns persistence, whole-plan
Policy, optimistic versions, rollback and audits. This path exercises mixed
writes across declaring tables, creation, deletion, provider rollback, stale
child rejection and committed audit failure.

The locked pending-only joined path does not automatically invoke those child
Checkers. Its quantity-bound, code-bound and custom-Check scenarios therefore
commit, and its child repair scenario retains the unrepaired note. C++ matches
these outcomes. They are recorded limitations, not successful child validation
evidence. The separate public Context Checker corpus establishes that the
generated inherited Checkers themselves support the constraints and hooks.

## Explicit inherited Checker execution

Sixteen English/French cases call `UserContext::check_and_fix_values` with
complete model values. Root and child Context fixes, inherited and own-field
bounds, custom repair/rejection, complete findings and managed-field rollback
match the original. This proves the explicit entry point; it does not imply
automatic child validation in pending-only joined Save.

## Pending committed-state difference

Both prepared audit-failure scenes commit identical rows, attempt the same four
audits and return the same AuditAfterCommit error. Rust retains one new
PriorityEntry change containing `created_by=CREATED` and `stamp=initial`, with
no original version. C++ clears that already committed intent. Every other
field in all 28 records matches. The compatibility disposition is awaiting
the user's choice; no normalization or runtime change has been applied.

The first clarification mistakenly identified the residual object as the root.
The actual receipt identifies the new child; the corrected clarification and
this report use that exact scope.

The prepared-path defect is now reported upstream as
[teaql-rs#349](https://github.com/teaql/teaql-rs/issues/349). Source analysis
identifies the armed `ContextUndo` guard: audit delivery returns
`AuditAfterCommit` after commit and `clear_committed`, so the outer `await?`
skips `context_undo.accept()` and its destructor restores the child's captured
Context fields into the cleared ledger. The observed database rows are correct.
The [English report](../../issues/rust_8_2_0_committed_audit_context_undo.md)
includes the exact prepared observer/model and both selected inputs; the
[submission receipt](../../issues/rust_8_2_0_submission.json) verifies the
published body. D2 remains a separate semantic choice; see the
[current tracking record](upstream_bug_tracking.md).

## Evidence and remaining work

Receipts are under `measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_generated_inherited_graph_identifiable_original.json` and its worker
  retain the fresh raw original execution. `m6_generated_inherited_graph_native.json`
  retains the complete exact native comparison.
- `m6_generated_inherited_graph_prepared_original.json` and its worker retain
  explicit preparation. `m6_generated_inherited_graph_prepared_native.json`
  retains successful compilation/execution and the failed strict comparison;
  its only differences are the two committed pending states above.
- `m6_generated_inherited_checker_original.json` and its worker,
  `m6_generated_inherited_checker_emission.json` and
  `m6_generated_inherited_checker_native.json` qualify the explicit Checker path.
- Raw/prepared admission controls reject 128 corruptions per Python mode;
  explicit Checker controls reject 56. All exercise direct and imported helpers
  in ordinary and optimized Python, preserving complete original evidence.
- Earlier observer compiler failures and exact preimages remain retained. The
  corrections use source-declared collection APIs and the public generic
  identity contract; no original SDK source was patched.

Six integrated partial-projection and root-bound Save checks match in native
C++. Every attempt is rejected, no audit is delivered and all physical rows
remain unchanged. The partial case reaches the missing modeled Context-root-field
guard even after a prior full read. Integrated inherited-name and own-code
bounds reject through parent Save.

A separate two-language continuation selects the Tenant relation along with
the descendant code. It passes Context-root admission, then rejects the missing
name, created-by and region scalars through the subsequent complete-scalar
guard. Both complete records match in native C++, including findings, pending
intent, Fix evidence, SQL and unchanged rows; Policy and audit remain absent.
The original generated request has `select_tenant`, rather than the initially
attempted `select_tenant_id`. The compiler failure and exact observer preimage
remain in `m6_generated_inherited_scoped_projection_selector_diagnostic.json`.
The continuation's complete evidence and removed artifact sizes are indexed
by `m6_generated_inherited_scoped_projection_checkpoint.json`. Its admission
controls reject 56 corruptions in each Python mode through direct and imported
helpers. This extends the earlier checkpoint without relabeling its evidence.

Fresh scoped Assist emission preserves the runtime `fix_typed` and
`check_and_fix_values` spellings and explains the source boundaries above.
Nineteen focused Java tests pass. Only Assist prose changes; the context marker
JSON has equivalent contents with a different key order, and all generated
implementation files remain byte-identical to their native-tested versions.

No runtime production owner,
dependency or approved exception has changed in this component. No sanitizer,
module, installed-consumer or physical-device qualification is claimed here.
