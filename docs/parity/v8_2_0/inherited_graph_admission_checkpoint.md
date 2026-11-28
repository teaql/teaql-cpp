# Governed graph differential with existing recovery admission preserved

This is the current continuation of the
[intermediate differential checkpoint](inherited_graph_differential_checkpoint.md).
It restores the stricter recovery admission already required by
[M2](graph_recovery.md#explicit-compatibility-exception-recovery-admission-before-policy)
and the migration plan. Removing that guard to match source Policy ordering was
an implementation mistake; intermediate receipts remain historical and are not
the final migration acceptance. The production guard is restored exactly to the
previous accepted implementation. Audit field mapping remains corrected.

Two explicit compatibility boundaries apply to unchanged Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`:

| Boundary | Common observations | Required difference |
| --- | --- | --- |
| `RECOVERY_NUMERIC_REPRESENTATION_FIX_8_2_0` | Fifteen declared recovery observations | Original business Fix callbacks are exactly `["Academy"]`; C++ callbacks are empty because no business value changed. The user explicitly selected this behavior. |
| `RECOVERY_ADMISSION_BEFORE_POLICY_8_2_0` | Six live-recovery rejections, included in those fifteen observations | Original Policy reviews one exact live-version plan; C++ rejects the invalid recovery version before Policy. This preserves the documented M2 boundary. |

The corpus contains 24 workflows and 108 Save observations: 93 exact matches
and fifteen affected observations. There are 21 exception applications because
six observations involve both boundaries. The comparator checks every case/step,
the exact original Policy entity, ID, version and empty changes, and the absence
of a C++ Policy plan. All other rows, versions, typed views, errors, audit payloads
and governance must agree under the existing named model projection. Unknown
differences remain failures. No behavior is generically excluded.

Invalid ledger versions `0`, `1` and `INT64_MIN` have positive/denying Policy
controls: both reject before Policy review or SQLite statements, retain the exact
version and recovery intent, and emit no audit. Ordinary graph recovery retains
its invalid-version preflight. Valid recovery, Policy denial, rollback/retry and
commit handling retain their tests. Seven admission-corruption controls reject
hidden Policy calls, missing original plans, changed reviewed versions/entities/
values, changed storage and changed rejection findings. Existing Fix, diagnostic
and receipt controls remain.

Final native and ASan/UBSan results, ordinary/optimized shared comparisons,
source transitions and cleanup belong to `inherited_graph_admission_checkpoint.json`
under the migration measurements. The original Rust execution is reused unchanged;
no new original build is claimed. Intermediate reference-compatible Policy order
does not supersede the C++ contract. Leak scanning remains disabled. The selected
corpus does not complete I3/M3, M4 metadata/layout sharing, M6 generated delivery,
historical routing, module/installed consumers or the complete M0–M7 goal.
