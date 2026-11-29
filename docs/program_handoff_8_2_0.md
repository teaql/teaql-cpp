# TeaQL C++ program integration handoff

Prepared: 2026-11-29. Audience: the receiving program's integration lead,
runtime and generator maintainers, application owners, and release/CI owners.

The agreed SQLite/core migration through M0–M7 is complete. The runtime and
generator changes below have been committed and pushed. This document identifies
the integration inputs, responsibilities, acceptance evidence and remaining
program-level work. It does not claim that the receiving program has already
merged or executed them.

## 1. Integration inputs

| Deliverable | Repository / branch | Exact handoff commit |
| --- | --- | --- |
| C++ runtime, examples, tests and portable evidence | [teaql/teaql-cpp](https://github.com/teaql/teaql-cpp), `main` | [`420ec148a4858c0d2e1e3f97a6919492162fe5ef`](https://github.com/teaql/teaql-cpp/commit/420ec148a4858c0d2e1e3f97a6919492162fe5ef) |
| C++ generation, compiler integration, Assist and editable workspace support | [teaql/teaql-code-gen](https://github.com/teaql/teaql-code-gen), `cpp_support` | [`e424b381c8bc5e8ce387dbb0fed1e26deb0c9454`](https://github.com/teaql/teaql-code-gen/commit/e424b381c8bc5e8ce387dbb0fed1e26deb0c9454) |

These implementation commits are distinct from the immutable semantic references:

| Reference | Version | Locked commit |
| --- | --- | --- |
| Rust runtime | 8.2.0 | `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` |
| Generator reference | 4.3.0 | `2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7` |

Both implementation workspaces mark their `migration_targets.lock.json` as
`qualified`. A newer upstream branch or tag does not replace those references.
The C++ package version is **0.2.0**, currently an **unpublished candidate**.
Published C++ 0.1.0 and its Rust 5.0.6 qualification remain historical.
Generated current libraries require the exact 0.2.0 candidate; 0.1.0 cannot
satisfy that contract.

The generator deliverable includes its necessary `cpp_support` ancestry. Do
not assume that cherry-picking only its final commit onto another generator
branch installs all prior C++ support. Review the merge base and existing C++
history before selecting a merge or a complete commit series. The program
integration record should retain both incoming commits and the resulting
integration commits or dependency pins.

## 2. Delivered scope and architecture

The runtime targets edge applications and access to the C++ ecosystem. It
preserves the in-scope Rust core responsibilities with explicit C++ ownership;
SQLite is the sole database provider. Production dependencies remain standard
C++ facilities and SQLite. Generation and acceptance tooling are development
dependencies, not services required by the deployed C++ application.

| Package | Responsibility to preserve during integration |
| --- | --- |
| `teaql_memory` | Explicit Global/User allocation, growing arenas, checked borrows and resource cleanup |
| `teaql_async` | Operation/stream lifecycles, cancellation and completion before host-memory reclamation |
| `teaql_core` | Values, metadata, queries/expressions, request intent, snapshots and distinct mutation/generated-value types |
| `teaql_data_service` | Independent execution/service protocols, observation and SQL diagnostic contracts |
| `teaql_sql` | SQL planning/lowering, executor/transport boundaries, decoding and transaction protocols |
| `teaql_runtime` | UserContext assembly, Q/E execution, Checker/Fix, Policy, graph/ledger Save, IDs, logging and capability contracts |
| `teaql_provider_sqlite` | SQLite schema, storage, numerical kernels, connection resources and provider behavior |

Generated adapters provide typed models, Q/E and mutation APIs, configured
metadata/Checkers, progressive Assist and an editable console workspace. Keep
their behavior in the shared runtime owners. Application examples must not
reimplement persistence, graph Save or relation loading locally.

Concrete PostgreSQL/MySQL providers, cloud discovery/configuration, Redis,
server frameworks, built-in HTTP/S3 transports and network telemetry exporters
are outside this migration. The retained injected capability interfaces remain
available. GPU/device adapters are future application integrations. GBK
execution remains explicitly unsupported. No physical-router acceptance is
included.

## 3. Integration sequence and ownership

| Order | Receiving owner | Action and completion evidence |
| --- | --- | --- |
| 1 | Program integration lead | Record the two implementation commits, semantic pins and candidate package version. Review incoming history against the target branches. Preserve existing work from other language/runtime streams. |
| 2 | C++ runtime maintainer | Integrate or pin the runtime first. Preserve the seven packages, qualified source locks, explicit exceptions, historical routes and evidence catalog. Build through the supported preset for the selected frontend. |
| 3 | Generator maintainer | Integrate the required `cpp_support` history. Review shared controller/registration changes alongside other language targets. Configure the current locked compiler worker and validate actual generation, source manifests and explicit failures. |
| 4 | Application owner | Consume the exact runtime candidate, generate the domain library, retain editable application code, and verify its business operations through Q/E and governed Save. |
| 5 | CI / integration owner | Run the relevant component and program tests on the merged state. Retain new commands, source/package identities and outcomes separately from the historical receipts. |
| 6 | Release / operations owner | Decide candidate packaging, public service/Agent Kit deployment and rollout as separate deliverables. Preserve the previous program dependency pins for rollback. |

If a conflict changes production behavior, generated APIs, compiler assembly or
ownership, qualify that change with affected tests. Earlier green receipts
establish the delivered component checkpoint; they do not prove a different
merged source state or the receiving application's authorization rules.

## 4. Runtime and application contracts

- Bootstrap owns `GlobalContext`. Application code receives `UserContext` and
  accesses global allocation through its proxy. Managed allocation is explicitly
  Global- or User-scoped; native resources have real destructors.
- A UserContext owns its growing, multi-block arena. Its borrows, results,
  callbacks and streams expire when it closes. Cross-context retention requires
  an explicit destination copy. Wrappers must not extend its lifetime through
  hidden shared ownership, singletons or thread-local data.
- Close or complete asynchronous/native operations before reclaiming their
  referenced memory. SQLite and future system/GPU resources require actual
  cleanup before arena blocks are returned.
- Construct the local uppercase `Q` entry with
  `user_context.queries<query_factory>()`. Individual query factories take no
  Context argument; execution receives exactly one `user_context` and validates
  the binding. Preserve list, one and stream execution.
- Application-facing Q/E/model methods use lowerCamelCase. Runtime protocols,
  variables, parameters, files and module names use their agreed underscore
  style. UserContext variables are named `user_context`, not `user`.
- Keep Value, NULL and NotLoaded distinct. E reads loaded data explicitly.
  Model JSON is presentation/input data, not authority to persist or replace
  trusted Context capabilities.
- Supply non-empty query `comment` and `purpose`, and mutation audit reasons.
  Install application authorization/tenant Policy, Checker/Fix, resolvers,
  providers and sinks through trusted Context assembly.
- A returned `AuditAfterCommit` means the transaction committed. Preserve the
  committed state and report delivery failure; do not blindly retry the
  business mutation as though rollback occurred.

## 5. Generated workspace and compiler service

Generate `cpp-app-console` once for an editable application. Subsequently
regenerate `cpp-lib-core` into `cpp_lib_core/` only. The implementation lives
under `cpp_lib_core/lib/`; application code, models and outside guidance remain
readable/editable. Do not hand-edit generated implementation to resolve an
integration conflict. Update the producer and regenerate instead.

After regeneration, restore/check markers with the generated
`tools/context_markers.py`. Application agents should start with the workspace
`AGENTS.md`, `ASSIST.md` and current model-aware entity/action/field Assist.
Missing operations are reported as `MISSING_ASSIST`, not invented methods.

The generator host must use the current
`scripts/cpp_rust_compiler_job_8_2_0.py`, clean detached semantic references and
capabilities for that exact worker/compiler/protocol. The older
`cpp_rust_compiler_job.py` is retained for historical 5.0.6 work. Configure these
trusted host settings from the generator's compiler-host guide:

Use the incoming revision's
[compiler-host guide](https://github.com/teaql/teaql-code-gen/blob/e424b381c8bc5e8ce387dbb0fed1e26deb0c9454/docs/cpp_compiler_host.md)
and [current C++ compiler notes](https://github.com/teaql/teaql-code-gen/blob/e424b381c8bc5e8ce387dbb0fed1e26deb0c9454/docs/cpp_migration_8_2_0.md).
The host guide also retains historical examples; select the current worker
named above for this handoff.

| Environment setting | Required value supplied by the deployment owner |
| --- | --- |
| `TEAQL_CPP_COMPILER_PYTHON` | Installed worker interpreter |
| `TEAQL_CPP_COMPILER_WORKER` | Absolute path to the current 8.2.0 worker |
| `TEAQL_CPP_COMPILER_CAPABILITIES` | Capability document bound to the installed reference/compiler artifacts |
| `TEAQL_CPP_COMPILER_TEMPORARY_ROOT` | Existing root for invocation-owned jobs and cleanup |
| `TEAQL_CPP_COMPILER_TIMEOUT_SECONDS` | Optional deadline, 1–3600 seconds; default 600 |

Model/request input cannot supply these capabilities. Unconfigured generation
must fail explicitly; original compile/model failures must not publish a
plausible replacement SDK. The shared model keyword handling reserves `option`
and `Option`, while identifiers such as `option_record` remain valid.

Local target registration and generated guidance are delivered. Deployment of
public generation/Assist services and Agent Kit support still belongs to the
receiving program. Absolute paths inside retained receipts describe the original
execution environment; they are not deployment configuration to copy verbatim.

## 6. Build and first integration checks

Use [the locked toolchain guide](development_toolchain.md) and
[`toolchains.lock.json`](../toolchains.lock.json). The native reference profile
uses Clang 23.1.3, GCC/libstdc++ 16.2.0, CMake 4.4.4, Ninja 1.13.2 and SQLite
3.53.2; handwritten formatting uses clang-format 18.1.8. C++20 is the language
baseline, not a promise that arbitrary older build tools support the module
frontend.

For a fresh development checkout, run from the runtime root:

```bash
set -e
python3 scripts/toolchains/setup.py
python3 scripts/toolchains/setup.py --check
source scripts/toolchains/activate.sh
python3 scripts/evidence_catalog.py verify --catalog docs/parity/v8_2_0/evidence_catalog.json
python3 scripts/evidence_catalog.py prepare --catalog docs/parity/v8_2_0/evidence_catalog.json --root .
cmake --preset native
cmake --build --preset native
```

Evidence preparation is for repository development gates. Installed runtime
consumers do not need the evidence archive. Preserve existing evidence and
shared caches; use stable preset directories and task-owned temporary outputs.

Start the application check with
[`examples/graph_save_console`](../examples/graph_save_console/README.md).
Its README provides the exact workspace build/run commands. CTest must discover
and pass `teaql_console_smoke` and `teaql_domain_graph`; the latter checks twelve
complete graph scenarios. A smoke pass alone is insufficient.

Choose the runtime explicitly:

| Consumption mode | Selection contract |
| --- | --- |
| Workspace | `TEAQL_RUNTIME_MODE=workspace` and an absolute `TEAQL_RUNTIME_SOURCE`; generated CMake records the Git identity and dirty state. |
| Installed candidate | `TEAQL_RUNTIME_MODE=release` and the actual `teaql_cpp_DIR`; leave `TEAQL_RUNTIME_SOURCE` unset. Generated CMake requires `find_package(teaql_cpp 0.2.0 EXACT CONFIG REQUIRED)`. |

The SQLite consumer target is `teaql::provider_sqlite`. A release-mode lookup
does not mean 0.2.0 is already published: the integration owner must provide
an exact local/CI-built installation. Retain its actual package origin and
`runtime_selection.json`. Installed module consumers rebuild compiler artifacts
with the supported toolchain rather than borrowing another build's BMI cache.

Use the header `native` frontend first. For module integration use the committed
`modules_native` configure/build/test presets; its build preset uses `jobs: 1`.
Parallel BMI reliability is not qualified. Use ASan/UBSan for affected
ownership/lifetime/async changes and MIPS/QEMU for affected target/toolchain
changes. Routine application edits do not require all profiles. Full suites
belong at relevant broad integration milestones; documentation-only changes
need no runtime execution.

## 7. Existing verification and how to consume it

| Recorded checkpoint | Result | Scope boundary |
| --- | --- | --- |
| Complete native | 1,759/1,759 | 1,071 current/shared and 688 historical checks; later test-only edits have separate affected follow-ups. |
| Complete selected modules | 897/897 | 424 current/shared and 473 historical checks, with installed Graph/JSON consumers. |
| Selected MIPS/QEMU | 755/755 | 742 current direct, ten current host-driven and three historical MIPS checks, plus an affected 1/1 example follow-up. No physical WNDR4300 run. |
| Generated compiler API gate | 57 positive / 144 negative cases | Current compiler contract at the recorded source epoch. |
| Generated domain console | Two tests per runtime mode, twelve graph observations | Source and isolated installed-candidate execution, regeneration preservation and version/configuration refusals. |

These are existing component results, not new test runs performed for this
handoff document or for the receiving program. Preserve their current/historical
classification. The [final acceptance report](parity/v8_2_0/final_baseline_handoff.md)
and [verification receipt](parity/v8_2_0/final_baseline_verification.json) join
the requirement audits, exact source identities and integration results.

Portable evidence is selected by
[`evidence_catalog.json`](parity/v8_2_0/evidence_catalog.json): 27,489 original
files, 9,263,611,024 raw bytes, and 385,933,595 compressed object bytes before
metadata. This is acceptance evidence size, not deployed runtime memory or
binary size. Raw dated evidence stays local/ignored; immutable compressed
snapshots are committed and reconstructable. Do not alter historical hashes,
discard failed observations or rewrite embedded paths during program merging.

## 8. Compatibility decisions to preserve

| Exception | Required C++ behavior |
| --- | --- |
| `STATISTICAL_MEMBERSHIP_NONFILTER_POLICY_8_2_0` | Admit all participating protected statistical populations before I/O. |
| `INHERITED_ID_ONLY_UPDATE_8_2_0` | Skip empty non-root update parts while preserving root version and transaction ownership. |
| `RECOVERY_NUMERIC_REPRESENTATION_FIX_8_2_0` | Representation-only I64/U64 differences do not trigger business Fix. |
| `RECOVERY_ADMISSION_BEFORE_POLICY_8_2_0` | Reject invalid recovery state/version before customer Policy/provider access. |
| `GENERATED_LIST_PANIC_CLEANUP_SCOPE_8_2_0` | Keep cleanup inside the original Context activation; preserve the exact 32 declared observation differences. |
| `GENERATED_INHERITED_SAMPLE_FAMILY_IDS_8_2_0` | Use common inheritance-root ID allocation/floor reservation. Retain the failing default original separately from the configured-original comparison. |
| `PREPARED_GRAPH_AUDIT_COMMITTED_STATE_8_2_0` | Keep committed child intent cleared after audit-delivery failure; preserve genuine pre-commit undo. |

The last two choices were explicitly approved by the user. Upstream reports are
[#348](https://github.com/teaql/teaql-rs/issues/348) and
[#349](https://github.com/teaql/teaql-rs/issues/349). Their
[accepted evidence receipt](parity/v8_2_0/accepted_inherited_exceptions.json)
retains exact boundaries: 132 configured sample inputs / 206 calls, and only
two declared pending-state differences in the 28-case prepared graph corpus.
Do not reintroduce known Rust defects to make an undifferentiated comparison
green. Later upstream fixes need a deliberate new-baseline review.

Original compiler refusals, including inherited Business-ID bindings and
unsupported scalar/configuration cases, remain explicit source boundaries.
Their complete original failures are retained; they are not successful C++
runtime parity claims. See [source reconciliation](parity/v8_2_0/m6_exit_reconciliation.md).

## 9. Program merge exit and rollback record

Before declaring the receiving program integrated, its owner should record:

- Incoming and resulting commits for both repositories, resolved conflicts,
  semantic pins, runtime mode and exact package/source identity.
- A successful fresh generated-library and application workflow through the
  merged generator, including markers, current Assist and editable-code
  preservation. Record source refusals and incompatible-version rejections.
- The two retained application tests and the receiving program's own business,
  authorization, tenant, transaction and lifecycle tests. Select further native,
  module, sanitizer and architecture checks according to the actual changes.
- Confirmation that the seven exceptions, historical evidence/routes and
  package boundaries survive integration without silent normalization.
- Separate decisions for releasing 0.2.0, deploying public generation/Agent Kit
  capabilities, and any future physical-device validation.

For rollback, restore the receiving program's recorded previous runtime and
generator pins as a compatible pair. Database downgrade or schema restoration
requires an application-specific plan and data backup; a source rollback alone
does not establish data compatibility. Audit-delivery failure after commit
must not be handled as a transaction rollback.

The C++ component has no remaining migration blocker. Overall program merging,
application acceptance, deployment and release remain with the receiving owners.
This document is the handoff input for that work, not evidence it has executed.
