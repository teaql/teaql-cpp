# Recovery Fix disposition history

Resolved by explicit user instruction: retain C++ business-change semantics and
record `RECOVERY_NUMERIC_REPRESENTATION_FIX_8_2_0`. The
[approved exception](recovery_numeric_representation_fix_exception.md) defines
the exact boundary. The text below records the state before that decision.

This is an unresolved compatibility decision, not accepted parity or an
approved exception. The shared 8.2.0 corpus currently matches 93 of 108 Save
observations. Fifteen observations differ only in whether the Academy business
Fix callback runs during scalar-unchanged recovery or its rejection. All
observed rows, versions, errors, Policy plans and safe audits agree.

The exact original observer retains its loaded snapshots as I64 SQLite values
for unsigned foreign keys, while the materialized entity carries U64 values.
The locked `CheckMutationState::has_effective_change` uses direct equality;
those representations therefore count as a business change. The original
diagnostic witness is `inherited_graph_differential_original_intent/intent.ndjson`
under the migration measurements. The original source and locks are unchanged.

The C++ fixture's loaded unsigned values retain their modeled type and the
runtime skips business Fix when no actual business value changed. An injected
Fix could have business effects; the current fixture only records its invocation
when no repair is necessary. Matching storage alone cannot settle this decision.

The user has been asked whether to keep C++ business-change semantics with an
explicit exception or reproduce the locked reference's callback behavior.
Until answered, retain the mismatch, keep the full differential unqualified and
leave M3/M0-M7 open. Do not discard callback observations or silently treat them
as matches. Independent audit field mapping, Policy ordering and lifetime work
may proceed.
