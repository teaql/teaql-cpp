# Current generated-library delivery boundary

Qualified on 2026-11-26. The exact new references remain in
`migration_targets.lock.json`; the evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_library_delivery_checkpoint.json`.
This closes a packaging/consumer component, not M6 or the complete migration.

## Output and dependency contract

Current generation places headers, CMake, compiler provenance and the I18n
catalog under `lib/`. AGENTS, ASSIST and progressive action/field guidance
remain readable outside that boundary. `lib/generated_sources.json` binds
every implementation file, including its `.agent-no-read.md` marker. The
outside guidance and `context-markers.json` use an explicit local C++ schema;
they do not claim enforcement by every agent host or compatibility with an
unextended public Agent Kit tool.

The recorded path transition preserves all eight C++ files byte for byte.
It adds packaging rather than changing their function implementations. The
retained historical generator formats keep their original paths and runtime
requirements. Historical generated fixtures have not been hand-edited.

The working source/package candidate is now C++ **0.2.0**. Current generated
CMake requires `find_package(teaql_cpp 0.2.0 EXACT CONFIG REQUIRED)` and also
checks `INTERFACE_TEAQL_CPP_VERSION` on an existing runtime target. Runtime
targets publish that version through the installed CMake export. This avoids
accepting an already loaded incompatible target through the usual package
lookup guard. No release or tag was published; public 0.1.0 is unchanged.

## Executed acceptance

The real configured Java service accepts the current v5 worker report, retains
the original-source package, enforces current native-reference metadata and
checks the complete generated manifest under its new library boundary. An
actual service invocation compiled the unchanged original Rust model and
returned the packaged C++ library. Current and historical host/offline adapter
checks pass **133/133**; stub transport checks are separate from that actual
compiler invocation.

Actual compiled C++ metadata still matches all six entities and 39 fixed fields
from the shared-symbol/inheritance model. Layout controls reject fourteen
changes per direct/imported helper in both ordinary and optimized Python,
including altered source/manifest bytes, an old runtime declaration, missing
guidance/markers and symbolic aliases.

An isolated install from the stable native build supplied 322 installed files.
A separate generated CMake consumer resolved only that installed package,
compiled and linked, then ran the complete maintained inherited business
workflow. Separate configure attempts rejected an existing 0.1.0 target and an
unversioned target before compilation. The first probe already built and ran
successfully but its receipt collector incorrectly required a PATH cache type;
CMake retained the explicit directory as UNINITIALIZED. The corrected collector
compares the actual unique package directory. Its original failed receipt is
retained. Another initial build requested a module target in the header-only
native preset; the corrected target build succeeded. No platform limitation is
inferred from either invocation error.

The successful install/consumer probe removed **397,620,262 bytes** of owned
temporary output after retaining manifests, source identities, commands and
results. The source-package compiler job removed its own 379,479,380 bytes.
Generated source, reports and stable profile libraries remain available.

## Remaining delivery

The editable console target, durable workspace marker restoration and explicit
workspace/release source selection still need implementation and execution.
Current Assist needs the new source-shaped APIs and creation/error guidance.
The complete generator capability ledger, broader generated business acceptance,
M7 installed/module/release-format consumers and final baseline handoff remain
open. These installed checks do not publish a public C++ Agent Kit extension.
