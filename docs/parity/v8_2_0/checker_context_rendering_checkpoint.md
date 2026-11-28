# Checker Context rendering component

Status: the Context rendering component passes native, selected sanitizer and
actual importing-consumer qualification. M5, M6, M7 and the migration goal remain open.

## Implemented responsibilities

The runtime now installs managed catalog, passive-model and renderer resources
through `UserContext`. Independent validation and graph preflight establish finite
presentation origins. Nested findings retain that origin, while loaded selection
positions override sparse graph traversal positions before customer Checker/Fix.
An independent later operation does not inherit a completed graph's origin.

The renderer contract receives a projected rule catalog, a captured presentation,
the selected template and safe typed arguments. Replaceable renderers preserve
success, empty/error fallback and exception propagation. Retained findings keep
safe plans or literals, original character lengths, message/input digests and
non-owning resource identities. Changing locale, location, model, rule or catalog
preserves the locked source's refresh behavior. Private retained state is excluded
from public equality and exposes only original length through Debug.

Credential and modeled-field projection reuses the existing audit privacy owner.
Field mapping reuses `canonical_field_from_storage`: a physical SQL column alias
does not become a Ledger property. Typed bounds and positions survive projection;
custom literal nodes are scrubbed before interpolation. Retained projected plans
cannot reopen raw catalogs or values during later translations. Application legacy
I18n overrides preserve their source-defined precedence; direct `I18nCatalog`
translation keeps its historical API behavior.

Parsed resources, nested strings, plans and retained state belong to explicit
Global/User arenas. Presentation/request retention requires destination copies.
Checked resource borrows expire on explicit destruction or Context close. No Arc,
singleton, default allocator, TLS origin or query-private arena owns Context data.

## Verification scope

Evidence is retained under
`measurements/migration/2026_11_23_rust_8_2_0/`:

- `checker_rendering_public_original_worker.json`: 541 scenes and 583 isolated
  executions from unchanged locked Rust 8.2.0. All fifteen locales, eleven rules,
  three location shapes, renderer callbacks, resource replacement, explicit
  messages and repeated rendering retain complete observations.
- `checker_projection_public_original_worker.json`: 33 additional scenes and 99
  isolated executions with active property, relation-alias and dynamic masks.
  Default, invalid and explicit plaintext acknowledgements use fresh processes.
- `checker_rendering_native_final.json` and `checker_projection_native_final.json`:
  all 682 complete observations match, including human output, Debug, three wire
  profiles, original cached findings, warning order and safe renderer requests.
- `checker_rendering_sanitize.json` and `checker_projection_sanitize.json`: the
  same 682 observations match with ASan/UBSan; leak scanning is disabled.
- `checker_rendering_modules.json` and `checker_projection_modules.json`: all
  682 observations match through an actual `import teaql_runtime` consumer, with
  no project declaration headers included by that consumer.
- `checker_rendering_lifetimes_native_corrected.json`,
  `checker_rendering_lifetimes_sanitize_corrected.json` and
  `checker_graph_messages_sanitize.json`: actual source Context deletion, Global
  and sibling retention, request copies, rejected unmanaged resources, destroyed
  renderer detection, exception unwinding and selected graph positions pass.
- `checker_graph_original_tests/report.json`: both unchanged original graph
  message unit tests execute and pass. The selected-position C++ contract also
  passes natively in `checker_graph_messages_native.json`.
- `checker_rendering_legacy_ctest_final.log`: the four rebuilt Checker/I18n
  compatibility consumers pass. The current Context expectation changes have
  retained preimages and correction records; historical qualification is unchanged.
- Rendering and projection oracle controls reject 40 corruptions each in ordinary
  and optimized Python, including imported validators. Source-transition controls
  reject 46 corruptions per mode across all 497 production owners.
- Twelve active consumers change only their source-guard import through retained
  preimages. Existing binding controls reject 24 corruptions per mode across 716
  inputs. The original 253-case foundation comparison also passes against the
  current native runtime in `checker_rendering_foundation_regression_native.json`.

The first candidate's 30 mismatches came from confusion between physical SQL
columns and Ledger names.
Reusing the canonical mapping owner and adding active mask fixtures
closes that difference. No compatibility exception is added.

The first sanitizer lifetime fixture kept arena-backed parse results, a template
selection and an unmanaged catalog on the stack beyond source Context deletion.
Their destructors accessed released storage. The corrected fixture destroys those
temporaries before close and still exercises all destination copies afterward.
The failed sanitizer report and exact fixture predecessor remain retained.
Applications must likewise end ordinary owning PMR values' scopes before manually
closing their arena; managed objects are destroyed by the Context before its
blocks are returned. Explicit destination copies preserve their own lifetime.

Two parallel modules builds crashed in the locked Clang AST serializer. A serial
lower-dependency rebuild and full serial runtime-module build complete. The exact
cause is unconfirmed. Logs and compressed compiler reproducers remain in
`checker_rendering_module_crash_reproducers.json`; the owned raw reproducer files
(8,097,354 bytes) were removed after retaining the compact report (1,396,182 bytes).
This does not establish parallel-build reliability or change the locked compiler.

The component's disposable C++ executables were removed after their results were
retained: 606,948,752 bytes across successful and failed attempts. The two
generated source fixtures remain as reproducible reference evidence (61 files
and 839,089 bytes each). The committed profile directories are reused, with
measured sizes of 28,269,793,280 bytes for native, 18,521,419,776 for sanitizer and
20,835,201,024 for modules. No shared cache or another session's outputs were
removed. The final component manifest verifies 497 production inputs, 31 support
inputs and 66 evidence files with zero hash mismatches.

## Source and remaining work

`checker_rendering_predecessor.json` retains all preceding production hashes and
21 relevant preimages. `checker_rendering_candidate.json` freezes the bounded
transition: 497 production owners, three additions and fifteen modified owners.
The public facade, eight new module aliases, lookup, source registration and
existing original data remain independently checked. Source provenance is
separate from semantic qualification.

Carry the passive model through `RuntimeModule` in the source-defined
installation/replacement order. Qualify that
owner before generator emission. Generated model/vocabulary installation and the
complete twelve-case generated graph Save replay remain required. This component
does not establish full generated graph, M5/M6/M7 or baseline acceptance.
