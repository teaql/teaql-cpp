# HTTP and object-storage module delivery checkpoint

This M5/M7 delivery work follows the qualified
[HTTP](http_capability_checkpoint.md) and
[object-storage](object_storage_checkpoint.md) function checkpoints and the
[delivery plan](optional_module_delivery_plan.md). Rust 8.2.0 and Generator 4.3.0
stay locked at their existing commits. Complete M5, M7 and M0-M7 remain open.

## Export and structural boundaries

The catalog for the seven facades now contains 1,701 reviewed exports. Core publishes its
storage values, streams, errors and namespace aliases. Runtime publishes HTTP
values/services/cancellation, storage provider/observer/invocation/facade types
and the already-qualified logging assembly types used by the consumers. Core's
module graph includes its existing teaql_async protocol dependency. Catalog and
isolated-import lookups retain canonical global declaration identity.

The graph audit found a preexisting Context/JSON adapter include cycle. Public
context.hpp remains an aggregate. Its original declarations and inline function
bodies move into detail/context/declarations.hpp; the JSON adapter includes
those declarations directly. Both public entry points retain template bodies.
The exact move proof permits only the removed aggregate include and trailing-EOF
separator normalization. Physical definition locations move; no declaration
attaches to a named module and no ownership/ABI redesign is performed.

The other 458 production files retain their qualified hashes. All original
non-template implementations stay in their canonical archives. All seven native
facade archives have only their distinct module initializers as strong external
definitions. No function implementation is copied into an interface or fixture.

## Producer acceptance

The import-only views preserve both original capability probe bodies and their
helpers, changing only declaration prologues and test-fixture include locators.
All 180 HTTP and 236 storage original/candidate observations match through the
imported frontend. The ten capability families and the existing import/ABI
contract pass 11/11. The complete consumer-body verifier checks 1,169 retained
canonical consumer/fixture bodies.

The header/module graph contains 301 production headers, 873 literal include
edges and seven primary modules, all acyclic and confined to supported layers.
Ordinary and optimized Python exercise both valid imported gates and rejection
of three bad topologies, six header/import graphs, five export/lookup catalogs,
five prepared-consumer inputs and an invalid installation CLI before CMake can
execute. Checks use unconditional acceptance decisions.

## Installation qualification

The independent consumer fixture exercises both header and import entry points,
canonical capability bodies, namespace/type and out-of-line function identity,
and actual SQLite execution. Core-only negative targets must reject runtime HTTP
and storage facades for the expected missing types. The SDK is relocated, contains
no producer BMIs and must not borrow producer declaration/build paths. Its
consumers build their own matching module interfaces and reach no-work builds.

The first installed-header build found a missing Core umbrella include in the
new ABI test. The fixture now includes its declared Core frontend. Initial
diagnostics remain under optional_module_installed_initial; its owned SDK and
build outputs were removed, reclaiming 222,232,300 bytes. The second run passed
all eleven header checks and 416 observations, then found that the new imported
ABI fixture needed its explicit standard optional header for operator lookup.
That fixture prologue is corrected; optional_module_installed_second retains the
diagnostics and successful header evidence. Its owned SDK/build outputs were
removed, reclaiming 792,259,447 bytes. These preparation failures did not change
canonical probe bodies or production function implementations.

The final relocated SDK passes all eleven checks and 416 original/candidate
observations separately through headers and imports. Header/import RTTI and
canonical factory addresses agree; the ABI consumer executes real SQLite through
the provider/async/Core/runtime layers. Core-only HTTP and storage consumers fail
for the expected missing runtime types. Both successful consumers reach no-work
builds. The imported consumer compiles all seven installed facades locally;
neither frontend uses producer declarations or prebuilt BMIs. The successful owned SDK/build directory was
removed, reclaiming 899,186,494 bytes. All three runs together reclaim
1,913,678,241 bytes, retaining compact reports and diagnostics.

The pinned formatter checks all 1,974 handwritten C++ files. Exact source freezes
and replayable transitions bind this delivery checkpoint, including two previously
unfrozen structural inputs whose preimages match the retained C++ Git HEAD.

Evidence uses the optional_module_ prefix in
measurements/migration/2026_11_23_rust_8_2_0. Keep the prior function-level
ASan/UBSan evidence: this step changes export/build structure and preserves
function bodies. No MIPS/physical execution, network provider, new release or
full migration completion is claimed. Broader observation, standalone logging,
generation and all other open stage exits remain required.
