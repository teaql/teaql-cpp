# Joined inheritance SQL mutation differential

This selected checkpoint follows the
[atomic-write implementation](joined_mutation_progress.md) and retains the
[inheritance implementation plan](joined_inheritance_plan.md). Rust is fixed at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. M3 and the complete M0-M7 migration
remain in progress.

## Qualified responsibilities

The SQL executor splits a logical mutation across its declaring tables inside
an application-owned transaction. The shared observer exercises one, two and
three inheritance edges, default/legacy/Unicode physical columns and complete
or leaf-only metadata registration. Both observers invoke public Context schema
setup and the public SQL data-service executor, use real in-memory SQLite and
finish every transaction before independently reading physical tables.

All **306** observations match the locked original. There are 29 operation forms
across nine depth/column combinations and 45 additional inherited privacy cases.
They cover inserts, root/middle/leaf/mixed edits, Decimal values, soft/hard
deletion, recovery and invalid recovery assignments, denied/allowed/changing
guards, stale or missing versions, missing rows/children, duplicate insertion,
explicit rollback/retry, and refusal without transaction ownership. An unowned
batch retains an earlier ordinary sibling's write before refusing its joined
participant; atomicity still requires an owning transaction.

The compared projection preserves all physical table rows before and after
each attempt, commit/autocommit state, logical affected counts, distinct
generated values and persisted snapshots, and public error text. Diagnostics
include SQL and typed bindings, per-binding privacy, operation and outcome,
typed trace nodes, inherited intent redactions under both plaintext settings,
and ordered nested physical statement metadata. This projection does not compare
clock values, backend/request identifiers, rendered debug SQL or external SDK
export. It does not establish typed error-variant parity beyond the existing
independent contracts.

The initial comparison matched 273/306. The other 33 observations exposed one
SQL-owner defect: readback manually constructed an AND containing two equal ID
predicates. It now uses the existing allocator-aware `Expr::all_of` combination
owner, preserving source deduplication and the exact SQL/binding projection.
The correction changes no transaction, allocation-domain or authorization owner.
The initial candidate, original observations and exact parent transition remain
retained rather than replaced by the passing result.

## Evidence and gates

The canonical Rust observer is composed from the unchanged metadata/read
observer and a separate write fixture. Only the retained observer entry point
is renamed in the disposable example; none of the original implementation or
tests are edited. The runner verifies all 794 Rust sources, Cargo.lock and the
clean locked reference, runs the ten original SQLite inheritance tests and
removes its owned build tree after recording hashes and results. Earlier
observer-construction failures and the initial all-model-registration run stay
separate from the final leaf-only-aware receipt. Correcting that fixture input
preserves all 306 result projections.

The ordinary and optimized Python gates use unconditional validation. Controls
reject malformed corpora, broken source bindings and typed result/diagnostic
shapes, duplicate JSON keys and non-finite JSON constants. Three invalid
references are rejected before a sentinel candidate can execute. Six actual
changed row/snapshot/SQL/privacy/trace projections fail comparison. Six stderr
controls admit only the exact optional original telemetry startup notice and
reject it for C++, duplicates and unknown diagnostics. The first controls
incorrectly indexed a failure journal after a successful operation; their
source and failures are retained, and the corrected controls inspect retained
successful diagnostic metadata.

Selected native inheritance checks pass **19/19**, including both Python modes
for the 306 writes and retained 349 metadata/read observations. Five separately
rebuilt existing native mutation, query, transaction, transaction-scope and
commit-audit regression checks pass **5/5**. The same selected inheritance
ASan/UBSan checks pass **19/19** with leak scanning disabled. These are selected
results; the wider historical four-failure native run remains a separate M0/M7
obligation and was not rerun or relabeled here.

Use the compact [checkpoint record](../../../measurements/migration/2026_11_23_rust_8_2_0/joined_mutation_checkpoint.json)
for commands, binary/artifact hashes, source freeze and replay. The active
reference is `joined_mutation_original_canonical/observations.json`. Routine
reproduction, after activating the pinned toolchain and building the probe and
three inheritance test targets, is:

```bash
ctest --preset native -R '^migration_8_2_0_joined_(inheritance|mutation)_' --output-on-failure
```

## Remaining acceptance

Pending child writes/readbacks, cancellation propagation and Context-close
cleanup still require dedicated controls. Typed readonly subtype views,
governed inherited graph Save and its Policy/audit/rollback behavior remain I3
work. M4 metadata sharing/indexed ledgers, M6 generated delivery, M0/M7 historical
routing and every other unfinished stage exit retain their original scope.
No new module, installed-consumer, MIPS, physical-router, release or publication
qualification is claimed by this checkpoint.
