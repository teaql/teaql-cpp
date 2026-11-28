# Agent Kit generated-library and application layout review

Reviewed on 2026-11-23 against these independent versions:

| Component | Review snapshot |
| --- | --- |
| TeaQL Agent Kit, public `main` | `77093b5fb9113ef869a129ffc6e67c4765000864` |
| TeaQL C++ runtime, release 0.1.0 | `77652acb641c07a42546b4d90240b38bafd92e61` |
| Independent C++ generator, `cpp_support` | `df0c496d04a9fe738f49fc387be729804a46c0de` |
| Rust semantic reference | 5.0.6, exact source in `upstream.lock.json` |

The local Agent Kit checkout is on an older feature branch. This review uses
the public `main` snapshot above. Agent Kit workflow conventions, C++ release
versions and the Rust semantic reference have separate responsibilities.

This review concerns model-specific generated libraries and editable application
delivery. The seven existing `teaql_*` runtime packages retain their independent
kernel responsibilities.

## Source contracts

The current Agent Kit establishes the following application workflow:

| Contract | Source |
| --- | --- |
| Place model inputs and generated library/application directories under a common project root; resolve relative output paths once against the CLI working directory. | [Skill: CLI path semantics](https://github.com/teaql/teaql-agent-kit/blob/77093b5fb9113ef869a129ffc6e67c4765000864/skills/build-teaql-app/SKILL.md#cli-path-semantics) |
| Separate regenerable domain implementation from editable business code. Agents use application guides and progressive entity/action/field Assist to discover APIs. | [Skill: Generate and Implement](https://github.com/teaql/teaql-agent-kit/blob/77093b5fb9113ef869a129ffc6e67c4765000864/skills/build-teaql-app/SKILL.md#generate-and-implement) |
| Mark generated implementation directories with `.agent-no-read.md`, keeping model inputs, guidance and application source readable. The Rust example places this boundary at `rust-lib-core/lib/`. | [Generated implementation boundary](https://github.com/teaql/teaql-agent-kit/blob/77093b5fb9113ef869a129ffc6e67c4765000864/README.md#keep-generated-implementation-out-of-context) |
| Keep the marker manifest and its guidance sources outside regenerated output directories; restore and check markers after regeneration. | [Marker maintenance](https://github.com/teaql/teaql-agent-kit/blob/77093b5fb9113ef869a129ffc6e67c4765000864/packages/agent-context-kit/docs/context-marker-maintenance.md) |
| Generated manifests declare published runtime dependencies. The consumer workspace selects local source or released packages separately. | [Skill: Runtime source selection](https://github.com/teaql/teaql-agent-kit/blob/77093b5fb9113ef869a129ffc6e67c4765000864/skills/build-teaql-app/SKILL.md#runtime-source-selection) |
| Use actual advertised generation targets. The current published language catalog covers seven families and explicitly excludes C++. | [Toolchains and target catalog](https://github.com/teaql/teaql-agent-kit/blob/77093b5fb9113ef869a129ffc6e67c4765000864/skills/build-teaql-app/references/toolchains.md#supported-language-targets) |

Marker enforcement depends on the configured agent host. A marker and guidance
files express the boundary; their presence alone does not establish enforcement
by every host. Application API discovery follows Assist. Generator/runtime
maintenance remains responsible for controlled source-level qualification.

The common requirements define responsibilities and boundaries. The referenced
Kit has no canonical C++ directory template yet; the mapping below is a proposed
C++ extension of those requirements.

## Current C++ delivery

| Area | Observed state | Alignment work |
| --- | --- | --- |
| Library producer | The independent generator implements the authentic service scope `cpp-lib-core`. | Retain that external identifier and verify deployed target discovery separately. |
| Generated package | `examples/generated/` contains CMake, eight headers under `include/`, AGENTS, ASSIST, action/field guidance and an I18n catalog. | Package generated implementation under an explicit `lib/` boundary, with guidance outside it. |
| Application workspace | The runtime repository contains five runnable examples. Business code is maintained as runtime examples; the producer has no C++ console-workspace target. | Add a generated editable workspace and a complete model-to-application example. Preserve the existing semantic baselines. |
| Read boundary | The tracked repository has no generated-implementation markers or durable context-marker manifest. | Generate or maintain the markers and verify their restoration across regeneration. |
| Runtime dependency | Generated CMake uses `find_package(teaql_cpp CONFIG REQUIRED)` without a version. It contains no maintainer-local runtime path. | Declare the C++ runtime package and required version; keep source overrides in the consumer workspace. |
| Source selection | There is no C++ `teaql-workspace.yaml` integration. | Define and verify explicit workspace/release resolution for the CMake dependency. |
| Agent Kit integration | Its published catalog and toolchain guide do not include C++. | Add accurate C++ target, toolchain, Assist and verification guidance alongside the generator changes. |

The [current source-selection helper](https://github.com/teaql/teaql-agent-kit/blob/77093b5fb9113ef869a129ffc6e67c4765000864/tools/teaql_workspace.py)
requires exactly the seven existing runtime keys. It rejects an added `cpp` key
and a configuration containing only C++. Extending this requires a compatible
tool/configuration change, rather than simply appending an example entry. A C++
edge workspace should be able to select its own runtime independently; retain
compatibility for existing seven-language configurations.

The deployed Generation Service catalog was not queried during this review.
Local C++ implementation and published runtime availability establish different
facts from deployment of a C++ generation/application workflow.

## Proposed C++ workspace mapping

This is a target layout for follow-up implementation, not current generator
output:

```text
project/
  AGENTS.md
  models/
  cpp_lib_core/
    AGENTS.md
    ASSIST.md
    assist/
    lib/
      .agent-no-read.md
      CMakeLists.txt
      include/
      teaql-i18n.json
  cpp_app_console/
    AGENTS.md
    CMakeLists.txt
    src/
    tests/
  docs/
    generated_library_guidance.md
  context-markers.json
  teaql-workspace.yaml
```

Use underscore names for C++ project-owned directories and files. Preserve
external protocol names such as `cpp-lib-core`, `.agent-no-read.md`,
`context-markers.json` and `teaql-workspace.yaml`. The proposed
`cpp_app_console/` directory does not imply an already implemented or advertised
application-generation target.

Generated Q/E/model APIs keep lowerCamelCase and explicit UserContext binding;
runtime APIs keep snake_case. Packaging changes preserve those functions,
lifetimes and all runtime layer boundaries.

## Implementation sequence

1. **Library packaging:** change the producer's output layout and dependency
   declaration; regenerate fixtures and qualify file/provenance transitions.
   Keep AGENTS and Assist readable outside `lib/`. Use C++ release versions such
   as `0.1.0` independently of the Rust `5.0.6` reference.
2. **Editable application generation:** implement and register a C++ console
   workspace with CMake, application AGENTS, business source and tests. Compose
   the generated library from the same evaluated model. Regenerating the library
   must preserve application edits. Add a canonical example alongside the
   retained runtime examples.
3. **Agent Kit and source selection:** extend the supported target/toolchain
   guidance and runtime resolver for C++ without forcing other runtimes into an
   edge application. Select local runtime source through trusted workspace
   configuration. Release mode resolves the declared published version and
   verifies the actual CMake dependency origin.
4. **End-to-end acceptance:** verify layout, readable guidance, marker restoration,
   exact target discovery, reproducible generation and preserved application
   edits. Build and run typed Q/E and audited graph Save in both a local-source
   workspace and an isolated released-runtime consumer. Retain each mode's
   source identities, commands and actual results.

The earlier P0-P7 SQLite/core acceptance and the 0.1.0 source-package checks
remain evidence for their recorded scopes. This additional Agent Kit integration
requires its own acceptance. Keep the published 0.1.0 release immutable while
implementing the follow-up changes.

## Review validation

This review inspected the pinned Agent Kit instructions, source-selection tool,
marker contract, generator output-path declarations, generated manifests and
application file layout. It did not execute modeling, generation or runtime
tests. The only repository change is this English review document.
