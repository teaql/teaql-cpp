# Core structured E diagnostics checkpoint

This completes step 2 of `m6_json_expression_plan.md`, after the separately
qualified unchanged-body Core location move. The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_expression_core_checkpoint.json`.
Runtime `tryEval()`, generated E adapters, current model JSON/naming hooks and
complete M6/M7 acceptance remain open. No generator source changes are part of
this component.

## Shared Core responsibilities

`ExpressionPath` stores canonical properties, explicit native accessor names,
indices, first-element access and operations as distinct segments. Marking a
missing node freezes its first position; subsequent traversal extends the
attempted path. Operations affect the native expression, not ObjectLocation.
The default root and terminal rendering match the locked Core contract.

`NotLoadedDiagnostic` retains the failure location, canonical break point,
attempted location, naming profile, original expression and expression with one
broken marker. `WireNotLoadedDiagnostic` and `PreloadGuidance` preserve the
original abstractions and complete JSON schema, including explicit JSON NULL
for absent expressions. Wire guidance identifies the preload location without
guessing Q methods. Human rendering uses the same structured failure and
contains no entity IDs or fallback values.

All dynamic storage uses the explicit memory resource, including nested vectors,
locations, strings and optional strings. Path labels use `StaticString`, matching
Rust's requirement for program-lifetime metadata. C++ uses its existing PMR
vector rather than adding a SmallVec dependency; this is an allocation strategy,
not a reduced path or diagnostic contract. No performance equivalence is claimed.
Explicit allocator copies and cross-domain move assignment retain destination
ownership. Core remains independent of Runtime, SQL, DataService and SQLite.

## Complete original/current observations

An owned archive of Rust 8.2.0 commit
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51` runs the public observer against
unchanged production sources and all nine original `eval_location` unit tests.
Only an example registration is appended to the disposable Cargo manifest;
the original lock and tracked Rust sources remain unchanged. Its 216 complete
records cross eighteen paths, original/marked state, three naming profiles and
path/direct construction. Each contains canonical/failure paths, missing member,
native/broken rendering, unchanged sibling rendering, human text, full wire
output and an explicit naming-profile override.

The matrix covers root and empty paths, empty property names, Unicode uppercase
expansion, literal punctuation, JSON pointer escaping, twelve nested indices,
the maximum 32-bit index, first versus get, repeated members, missing indices,
missing operations and a frozen early failure followed by further traversal.
All 216 records match exactly in native, actual named-module and selected
ASan/UBSan execution. No fields are dropped, no strings normalized and no new
compatibility exception is introduced. Boolean/integer/float distinctions remain
significant in the comparator.

The lifetime workflow disables the default PMR allocator, creates growing source
and destination arenas, explicitly copies paths, diagnostics, wire values and
preload guidance, and then closes the source arena. The destination copies still
render the same complete values. Cross-domain move assignment retains the source
and uses the destination allocator. A failing resource injects an exception at
every allocation position of a long diagnostic copy; each failed assignment
preserves the prior target and releases partial allocations. Native and selected
sanitizers run this workflow; leak scanning stays disabled.

## Source and harness qualification

The exact 486-input predecessor and six registration preimages remain sealed.
The successor adds only the two Core owners and their precise header aliases,
module exports, lookups and build registration. Its gate hashes all 488 current
production files. Existing source/fixture bindings still protect 716 acceptance
inputs through the declared registration transitions.

Direct and imported helpers each run under ordinary and optimized Python.
Each Python mode rejects 98 corruptions of complete results and actual source
files. Existing binding controls retain their 24 refusals, including six actual
file/missing-file/symbolic-alias refusals. The original/current raw records and
all failed and successful compiler receipts remain available.

The first C++ observer compile failed because one wrapped call still used an
internal JSON helper after the consumer switched to a local record builder.
The observer now uses that local builder throughout, including the module mode.
An initial negative control changed an already-NULL direct diagnostic expression
to NULL, so it correctly remained accepted; the control now selects a path
diagnostic with a real broken marker before removing that marker. Neither
correction changes production behavior or weakens the full-record comparison.

Disposable Rust and C++ compiler products are removed after execution. Stable
native, sanitizer and module build directories remain for compatible reuse.
There is no MIPS, physical-router, external-provider or release claim here.
