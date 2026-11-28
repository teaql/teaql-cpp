# Joined inheritance metadata, schema and reads

This is the selected I0/I1 foundation of the
[joined inheritance plan](joined_inheritance_plan.md), at the locked Rust 8.2.0
commit `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Atomic inherited mutations,
typed runtime composition, generated delivery and complete M0-M7 acceptance
remain required. This checkpoint does not qualify inherited graph Save.

## Implemented responsibilities

Core retains complete logical properties, an explicit parent snapshot, direct
subtype storage hints, the family root and a separate physical storage
descriptor. Copying metadata names the destination Context and copies nested
strings, collections and parents. The allocator-aware move transfers data in
the same Context and copies foreign data into its destination; neither operation
extends an old Context's lifetime. Exact capacity reservation avoids abandoned
container-growth allocations when copying deep metadata trees. Shared immutable
descriptors and isolated customization remain separate M4 work.

SQL owns one bounded hierarchy validator, used for physical schemas and joined
read sources. It rejects repeated names/tables, excessive depth, incompatible
inherited properties, ambiguous columns, conflicting mappings and cross-service
ancestry. Physical descriptors include missing ancestors and schema-only parent
foreign keys. Read sources select each logical field from its declaring table.
Readonly next-subtype hints use quoted storage identifiers, escaped text literals
and an explicit ambiguous-subtype marker. Membership subqueries retain exactly
one operand even when readonly metadata is selected. Result aliases dispatch
through the dialect's independent `quote_result_alias` extension point.

SQLite inspects existing child storage before creating the ID table or changing
the schema. An existing inherited non-identity column requires an explicit
migration; repeated rejection leaves schema and rows unchanged. Existing native
connection, transaction and cursor owners continue to execute DDL and queries.
Runtime custom ID allocation and bootstrap floors use the canonical family root.
Inherited field logging policies retain ancestor masks, unknown classification
and credential protection.

Joined writes currently fail explicitly before mutation I/O, including a joined
participant in a batch. This is a temporary implementation boundary and differs
from the reference's supported transactional writes. It is not an approved
permanent compatibility exception. The next step must implement declaring-table
writes, transaction/version guards, authoritative readback, rollback/retry and
complete privacy provenance as specified in the plan.

## Observations and corrections

All 349 public API observations match the unchanged original Rust source:
logical/physical metadata, SQL and bindings, inherited privacy, repeated schema
admission, actual joined typed rows, grouped/Decimal requests, membership,
incremental streams, early cancellation and canonical ID spaces/floors. The
corpus retains valid 64-node and explicitly rejected 65-node hierarchies, quoted
and Unicode columns, invalid mappings and only-leaf schema registration.

Nineteen selected original tests pass: three Core metadata tests, two inherited
privacy tests, one family-ID test, three SQL inheritance tests and ten SQLite
provider tests. The provider selection includes mutation tests and remains
source-only evidence for those writes; it does not qualify the current C++
write path. All 794 original Rust source files and Cargo.lock remain unchanged.
The original observer permits exactly one known telemetry startup notice; C++
stderr and arbitrary or repeated original diagnostics are rejected.

The initial C++ observation run exhausted its default Context budget while
preparing a 64-node physical-descriptor case. An allocator-aware move alone did
not resolve it. Reserving copied collections and constructing runtime services
only for runtime observations removes unnecessary copies without raising limits
or reducing the corpus. An additional native contract constructs and registers
all 64 logical levels in one UserContext under the unchanged default budget.
Its native peak is 27,250,176 arena bytes, about 26 MiB.

The next run matched 343/349. Its six differences were fixture identity: the
original derive-only carrier retains Entity's no-op `mark_as_new`, while the
initial C++ observer used a stateful generated model. The corrected handwritten
counterpart retains the same default hook, yielding 349/349. A separate native
contract still verifies that stateful generated models are marked new after a
successful family-root floor reservation. No generated artifact or production
new-object behavior was changed to manufacture agreement.

## Verification status

The first registered native selection passes 12/12: eight C++ contracts and
ordinary/optimized differential and corruption controls. It covers source-close
copies, schema and native cursor cleanup, family IDs/privacy, temporary write
admission, legacy storage rejection, alias dispatch, deep metadata budgets and
malformed/escaped/ambiguous subtype hints. Imported controls reject 34 corrupted
inputs, three invalid references before candidate execution and a changed typed
result; six subprocess controls qualify the exact stderr boundary under ordinary
and optimized Python.

The expanded native selection passes 98/102, including two automatically required
CTest fixture checks. Its four failures are retained historical gates:
`original_sql_executor_contracts`, `internal_id_contracts`,
`internal_id_rust_parity` and `sql_mutation_rust_parity`. Their expectations cover
the old statistical-order admission, ID overflow/zero acceptance and negative
mutation versions. Source comparisons show the relevant counter/version/compiler
owners and Context zero-ID rejection are unchanged from the parent checkpoint.
The old fixtures remain unchanged from C++ 0.1.0. The prior executor failure has
its isolated parent reproduction; no isolated parent execution is claimed for
the three newly selected historical gates. Route them explicitly under M0/M7;
do not weaken current 8.2.0 validation or relabel them as passing current checks.

All twelve new checks and the nine selected current ID/creation checks pass.
The retained Decimal, numerical and statistical corpora also pass. Selected
ASan/UBSan passes 57/57 with final leak scanning disabled. These are selected
results, not a passing full native suite or completed M3 qualification.

Compact original logs, initial errors/differences, commands and JUnit records
live under `measurements/migration/2026_11_23_rust_8_2_0/joined_inheritance*`.
Disposable Rust build trees are removed after retaining their evidence. No MIPS,
physical-device, new module/installed consumer or complete release acceptance is
claimed. No runtime dependency was added.
