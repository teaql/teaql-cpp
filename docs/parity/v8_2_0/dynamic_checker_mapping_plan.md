# Pending dynamic Checker mapping

Continue M4 after the finalized-consumer checkpoint, with its 479 production and
1,245 acceptance inputs. Preserve the locked Rust 8.2.0 reference and all existing
exceptions. This continuation does not change the generator or release scope.

## Source responsibility and implementation order

The locked `teaql-runtime/src/entity_save.rs` function
`preflight_pending_dynamic_entities` reconstructs an unrepresented dynamic owner
from its original snapshot, maps its scalar ledger assignments through
`storage_values_from_ledger`, maps dirty fields through
`storage_fields_from_ledger`, and only then invokes graph preflight. Customer
Checker sees canonical model names through the existing Checker adapter.

The C++ path still directly merges canonical assignments and dirty names into
the storage-shaped graph input. With a forward relation `parent` backed by the
logical property `parent_id`, this can introduce both names before the Checker
adapter. The SQL column for `parent_id` is a third, separate identifier; quoted
database names must not become keys in either graph or Checker values.

1. Add a focused failing regression with an unrepresented dynamic owner, an
   authoritative native snapshot and a changed or NULL forward relation. Check
   named and indexed ledger inputs, sparse dirty hints and the final canonical
   Fix merge. Retain invalid/duplicate/non-writable controls.
2. Reuse the existing mapping helpers and trusted Context metadata. Preserve
   current delete/recover/create decisions, sequential callback status rechecks,
   callback ordering, error propagation and separate original snapshots.
3. Compare relevant observations against the actual locked Rust Save path, and
   retain raw source/build/command/output identities. Do not substitute a copied
   approximation of the Rust function or change historical expected outputs.
4. Run the affected native runtime/SQLite checks. Additional profile work must be
   justified by the changed contract; this mapping fix introduces no ownership
   domain or public module declaration. Record exact source transitions and
   consumed temporary artifact cleanup before updating the checkpoint.

## Remaining scope

Qualification of this mapping does not itself close M4. Complete the M4 exit
audit, historical diagnostic routing, generated delivery and installed-consumer
qualification under their existing M0–M7 owners. Keep the user-approved rule:
numeric carrier representation alone is insufficient to trigger Fix.
