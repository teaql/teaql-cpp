# Statistical membership admission outside filters

## Locked-source finding

Rust 8.2.0 is fixed at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
`teaql-core/src/aggregation_plan.rs::statistical_query_graph` enumerates filter,
HAVING, expression-projection and expression-order memberships.
`teaql-runtime/src/data_service/statistics.rs::prepare_statistical_children`
prepares memberships only from `parent.filter` before processing object groups.
Its module contract says to scope and authorize every statistical population
before the SQL executor sees a combined query.

The shared audit uses the public runtime, a trusted RequestPolicy and actual
SQLite rows. Thirty-two original/C++ baseline observations match. For all three
non-filter locations, a supported MAX(id) membership executes while only the
School root is admitted. Kind denial, a Kind restriction and a Kind target
rewrite are never called; the provider executes one statement with unchanged
results. Filter membership correctly admits Kind and rejects a denial/rewrite
before SQL. The ordinary non-statistical controls remain separate.

The original [audit receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_membership_audit_original/report.json)
and ordered observations retain this exact defect. They are baseline evidence,
not acceptance of omitted authorization. References and historical receipts are
not modified.

## C++ disposition

Compatibility exception `STATISTICAL_MEMBERSHIP_NONFILTER_POLICY_8_2_0` follows
the active migration plan's obligation to govern every supported statistical
membership location. C++ prepares filter, HAVING, expression-projection and
expression-order memberships before protected I/O. It keeps the same target,
route, native-operation, root/child ownership and 64-layer/depth checks. Hooks
introduced by a child Policy receive the same recursive treatment.

A denied child blocks the whole SQL statement. A permitted restriction changes
the statistical population before aggregation. A rewritten target is explicitly
rejected. Default-allow data results stay equal to the reference; the additional
Policy call and ancestry are intentional. Supported expressions are retained.
Ordinary non-statistical controls do not acquire new behavior in this change.

## Acceptance obligations

- Retain the original 32-case audit unchanged.
- Match all 20 unaffected observations exactly and qualify the 12 corrected
  non-filter/statistical cases against independent SQLite dataset expectations.
- Verify denial/rewrite before SQL and actual restricted membership values in
  HAVING, projection and order, not just an invocation counter.
- Re-run the 468 public helper comparisons and affected runtime/privacy/lifetime
  regressions on the corrected source. Use ordinary/optimized Python corruption
  controls and explicit source transitions. Sanitizer leak scanning remains off.

This is a bounded runtime correctness exception, not blanket cross-language
parity or complete M0-M7 migration acceptance.

The [corrected checkpoint](../../../measurements/migration/2026_11_23_rust_8_2_0/helper_membership_qualification.json)
passes 90/90 selected native and 78/78 selected sanitizer tests. Its exact prior
function hash, one production change and retained patch are bound by the
[source transition](../../../measurements/migration/2026_11_23_rust_8_2_0/helper_membership_source_transition.json).
All twenty unaffected cases remain exact, all twelve corrected outcomes match
independent SQLite expectations, and the 468 public helper observations still
match the locked source. Original observations and their receipt are unchanged.
