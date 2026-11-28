# Checked mutation version transitions

This M2 foundation follows the locked Rust 8.2.0 commit
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`, specifically
`teaql-core/src/mutation_version.rs`, `teaql-sql/src/dialect.rs` and the SQL
error definitions. It does not complete runtime lifecycle admission or graph
recovery.

## Shared responsibility

`teaql::mutation_version` owns deterministic signed 64-bit transitions. Its
results contain either the successor or a distinct `MutationVersionError` with
the original input and normalized operation. Arithmetic allocates no memory;
display strings use the explicitly selected resource. There is no process-wide
state and no implicit Context lifetime extension.

| Operation | Admitted original versions | Successor |
| --- | --- | --- |
| Update | `1` through `INT64_MAX - 1` | `version + 1` |
| Soft delete | `1` through `INT64_MAX` | `-version - 1` |
| Recover | `INT64_MIN + 2` through `-1` | `-version + 1` |

Invalid lifecycle states and exhaustion are separate error categories. Deleting
the last live version succeeds at `INT64_MIN`. The two most negative tombstones
cannot recover within the signed range. These boundaries do not depend on
`NDEBUG`, saturation, signed-overflow behavior or release wrapping.

SQL UPDATE, batch UPDATE, soft DELETE and RECOVER use this shared owner.
`SqlCompileError` preserves invalid update/delete/recovery and exhaustion as
distinct variants. Exhaustion retains the operation. Existing error discriminants
remain stable; the new variants are appended. Explicit hard DELETE can still
target a tombstone. Soft deletion without an expected version retains the source
compiler's `-1` behavior.

## Acceptance scope

The candidate checks arithmetic domains, typed errors, display/debug identity,
copying and scalar payload retention, single/batch/guarded compilation, and real
SQLite execution at the integer boundaries. Invalid compilation is exercised
through `SqlDataServiceExecutor` and observed with `SQLITE_TRACE_STMT`, so a
typed compile failure is distinguished from a statement reaching the driver.

The release component compiles the canonical production arithmetic source with
`-O2 -DNDEBUG` and links only the memory package. It does not merely define
`NDEBUG` in a test linked against a Debug arithmetic implementation. Its resource
rejects allocation, proving that successful and failed numeric transitions need
no Context storage. The module consumer imports `teaql_core` and calls all three
public operations through the exported namespace.

The unmodified original Core and SQL version-lifecycle selections pass 3 and 6
tests respectively. Commands, source hashes, cleanup and logs are retained in
`measurements/migration/2026_11_23_rust_8_2_0/mutation_version_original.json`.
Candidate profile receipts are recorded separately:

| Candidate selection | Result | Evidence |
| --- | --- | --- |
| New version contracts, existing SQL mutations and SQL model API | 10/10 | [Native receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/mutation_version_native.json) |
| Version contracts and existing SQL mutations under ASan/UBSan | 9/9 | [Sanitizer receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/mutation_version_sanitize.json) |
| Independent `import teaql_core` consumer | 1/1 | [Module receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/mutation_version_modules.json) |

The receipts retain the actual commands compiling the canonical production
arithmetic with `-DNDEBUG -O2`. Full sanitizer leak scanning remains disabled;
this slice does not run MIPS/QEMU.

The [artifact lifecycle receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/mutation_version_artifact_lifecycle.json)
records removal of 154,349,960 bytes of disposable Rust outputs. Existing native,
sanitizer and module preset directories remain available for reuse. Shared Cargo
caches, source, databases and compact evidence were preserved.

This source transition supersedes the old SQL compiler's panic/wrapping boundary,
while the retained 5.0.6 source and historical receipts remain unchanged. No old
oracle is relabeled as Rust 8.2.0 acceptance.

## Remaining M2 work

Runtime admission must adopt the shared transitions before behavior callbacks,
customer Policy and provider activity, and after callbacks that may rewrite
versions. Final graph/ledger plans and audits need the same checked results.
Current SQL rejection alone does not prove those earlier runtime boundaries.

The subsequent [runtime admission checkpoint](runtime_version_admission.md)
qualifies selected command/callback, graph/ledger Policy and audit boundaries
separately. Its receipts do not relabel this earlier foundation checkpoint or
complete the remaining recovery contracts.

Recover commands still need model-admitted scalar edits, complete recovery
audits and a single recovery successor. Graph and ledger recovery must remain
distinct from ordinary UPDATE, preserve pending changes and outer transaction
ownership, and retain explicit cancellation/retry semantics. The generator must
delegate qualified runtime mechanics in M6; it is not changed by this foundation.
