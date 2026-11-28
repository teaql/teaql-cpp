# Editable C++ console and explicit runtime selection

Qualified on 2026-11-26. Evidence is indexed by
`measurements/migration/2026_11_23_rust_8_2_0/m6_console_delivery_checkpoint.json`.
This is a local delivery component. M6 remains in progress, especially the
[remaining generated-runtime adapters](m6_runtime_adapter_plan.md); M7 and
the full migration are incomplete.

## Delivered workspace

The independent producer now explicitly registers `cpp-app-console` in its
trusted configured service and local target catalog. Unconfigured use reports
the required locked compiler. The target compiles the original model through
the same current worker as `cpp-lib-core`, then composes an editable application
around the compiled library. An actual source-package service invocation
returned 121 files for the current inheritance/shared-symbol fixture.

`cpp_lib_core/lib/` holds regenerated implementation. Application CMake,
`cpp_app_console/src/`, tests, model inputs, guidance, runtime selection and
the durable workspace marker manifest remain outside it. The starter is
generated once; subsequent library generation targets only `cpp_lib_core/`.
Central naming/pluralization supplies the model-specific Q/E names, including
human predicates and irregular plurals. Business functions receive only
`user_context`; the trusted executable entry owns Context assembly.

The starter demonstrates a bounded list, typed E identity reads and an
application callback for audited updates after complete scalar loading. Its
smoke test performs an unchanged Save. That test is not evidence of mixed
graph changes or application-specific business/authorization rules; the
separate inherited workflow checkpoint has its own declared scope.

## Runtime and marker contracts

The consumer's `teaql-workspace.yaml` uses a documented JSON subset of YAML.
CMake reads that local C++ schema without another dependency. Workspace mode
requires an explicit runtime checkout and records its actual path, Git commit,
dirty flag and status digest. Release mode resolves exact installed C++ 0.2.0
and records its package directory. Missing workspace source, an unknown mode
and a source override in release mode fail explicitly before business build.

The source acceptance correctly records current HEAD as the retained 0.1.0
commit with a dirty working tree; it does not call the migration a new clean
commit. Source/file hashes and actual compilation bind the changed working tree.
The release-mode check uses a locally installed 0.2.0 candidate, not a newly
published release.

The outside `context-markers.json` retains the exact generated marker content
and readable guidance path. The generated Python tool checks/restores only
`cpp_lib_core/lib/.agent-no-read.md`; it rejects attempts to mark application
source, traverse paths, replace another file or follow a symbolic alias.
Its imported helper rejects fourteen corruptions under ordinary and optimized
Python. Actual CLI valid and missing-marker inputs are also exercised in both
modes. Marker declarations still depend on host enforcement.

## Executed delivery and ownership checks

Producer checks pass **135/135**, including historical host/offline transport,
current compiler metadata and the new console structure/naming checks. The
actual compiler/service invocation is separate from stub transport tests.

An owned copy of the actual workspace receives an application edit, then its
library directory is replaced with the separately, genuinely generated
`cpp-lib-core` output. All outside application/model/guidance bytes retain
their hashes. A deliberately removed marker fails checking, is restored from
the durable manifest and then passes optimized checking.

The source-mode consumer compiles the actual runtime and both application
executables, discovers exactly its one smoke test, passes it and runs the
console. A separate installed-package build also passes the smoke test and
console execution. Both consoles read the root identity and report one entity.
Runtime vendor test suites are not registered in application verification.

All 479 runtime production inputs remain unchanged. The successful probe
removed **953,197,210 bytes** of owned source builds, installation and consumer
outputs after retaining compact source identities, manifests, commands and
results. No retained source fixture, stable profile or shared cache was removed.

The public Agent Kit catalog/resolver and deployed generation service are
separate products. This local target does not establish their C++ support or
deployment. Complete progressive Assist, new runtime facade adapters, broader
generated acceptance and the final installed/module/baseline handoff remain
required.
