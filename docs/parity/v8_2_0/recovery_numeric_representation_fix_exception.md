# Recovery Fix numeric representation exception

Exception: `RECOVERY_NUMERIC_REPRESENTATION_FIX_8_2_0`.

The user explicitly selected the C++ behavior: run business Fix only for actual
business field changes and retain this compatibility exception. This resolves
the [previously pending disposition](recovery_fix_disposition_pending.md).

The unchanged Rust 8.2.0 reference at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51` stores SQLite snapshots with I64
foreign keys while its generated entity carries U64 values for those keys.
`CheckMutationState::has_effective_change` uses strict Value equality and calls
the Academy business Fix during otherwise scalar-unchanged recovery. The C++
typed snapshot preserves the modeled unsigned representation and skips that
callback. This decision does not disable Fix when business values actually change.

The shared corpus records exactly fifteen affected observations: for each of
its three business names, lifecycle recovery without edits, stale-recovery
rejection, live-recovery rejection, and the recovery-rejection workflow's
unchanged recovery and live rejection. The original callback list is exactly
`["Academy"]`; the C++ list is empty. Every other observed value must agree
under the independently documented model projection. The comparator checks
the complete case set and each exception identity. It rejects missing, extra
or changed callbacks. The [existing stricter recovery-admission boundary](inherited_graph_admission_checkpoint.md)
is checked separately for six live rejections; any other row, Policy, audit or
error difference is rejected.

The original diagnostic witness is
`measurements/migration/2026_11_23_rust_8_2_0/inherited_graph_differential_original_intent/intent.ndjson`.
Raw original observations remain unchanged. Earlier 93/108 partial evidence and
its strict-gate failures are retained as pre-disposition history; the new result
must report 93 exact matches plus fifteen accepted exception observations,
never 108 exact matches. Application Fix callbacks can have effects; this is
an intentional behavior boundary rather than an assertion that the source
difference is harmless for every application.

No other numeric conversion, recovery, Checker/Fix, Policy or generated API
behavior is exempted. This selected corpus does not complete I3, M3, generated
delivery or the complete migration.
