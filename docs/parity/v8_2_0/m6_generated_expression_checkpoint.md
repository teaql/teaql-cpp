# Generated E adapters checkpoint

This qualifies the generated E adapter portion of step 4 in
`m6_json_expression_plan.md`, following `m6_generated_expression_plan.md`.
The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_generated_expression_checkpoint.json`.
Model JSON installation, complete generated E coverage and the remaining M6/M7
acceptance are still pending.

## Implementation

Current native-metadata emission delegates to the qualified runtime expression
implementation. Entity roots bind their real native factory name and canonical
path. Scalar, candidate and relation getters supply canonical member identity
and their actual lowerCamelCase spelling. List `first`, `get` and `size` retain
their distinct paths. Accessor aliases retain the spelling used by the caller.

Public generated constructors use the runtime `with_default_path` adapter. It
creates a default path only for an expression without a path; existing paths
and naming profiles remain unchanged. A separate native runtime probe qualifies
this prerequisite before emission uses it. Context-owned results and diagnostics
continue to use the shared runtime; the generator adds no ownership mechanism.

Generated models carry the validated CamelCase, SnakeCase or PascalCase model
profile. `generatedJsonFieldNamingProfile()` exposes that static configuration.
Current Assist describes `tryEval`, its success/error accessors, structured
NotLoaded diagnostics and throwing terminals. Historical emission and guidance
keep their existing branch. Generated source is never edited by the observer.

## Executed comparisons

- Twenty-four complete terminal records compare actual generated E adapters
  with public constructors and accessors from the unchanged locked Rust
  8.2.0 / Generator 4.3.0 pair. These retain 28 structured evaluations and
  99 throwing terminal calls, including returned values and fallback counts.
  Three raw scalar records exercise the shared runtime constructor adapter;
  model and list navigation use the generated public adapters.
- Three separately compiled naming configurations each compare six complete
  records: omitted, NULL and loaded scalar fields, omitted and NULL forward
  relations, and omitted-list traversal. All 18 match the original generated
  results after the declared native method spellings are adapted.
- A real SQLite workflow compares three projection/relation queries, all five
  physical SQL statements, loaded values, NULL and NotLoaded diagnostics.
  Reading each result with generated E adds zero SQL statements.
- Native runs cover all three groups. Selected ASan/UBSan runs cover the
  24-record generated terminal workflow and the real SQLite workflow. Leak
  scanning is disabled. Thirty-three related producer Java tests pass.

Original records remain retained in full. Spelling adaptation is restricted to
declared native call text; canonical locations, first-missing nodes, guidance,
values, JSON types and SQL remain exact. No new semantic compatibility exception
is introduced. The earlier runtime callback-lifetime repair is described in
`m6_expression_runtime_checkpoint.md`; it does not add an application security
feature or change the migration scope.

## Verification and limits

All successful generated workflows record the same 489 production inputs. The
successor source gate admits only the measured default-path insertion after the
qualified runtime checkpoint. Ordinary and optimized Python each run direct and
imported checks: 20 source refusals, 160 original-record validation refusals and
24 existing binding refusals. The binding gate retains 716 acceptance inputs.

Pinned clang-format applies and checks 2,105 handwritten C++ files. Module path
and export checks pass, with 1,752 catalog exports. This component does not claim
a newly compiled generated module consumer, installed-package acceptance,
complete alias/candidate coverage, model JSON schema installation, full M6/M7
completion, MIPS execution or physical-router execution. The prior runtime
module checkpoint remains separate evidence for its recorded source state.

Successful disposable original jobs and the seven principal C++ observer
binaries account for 1,946,858,717 bytes removed after their receipts were saved.
Eight generated source fixture directories, totaling 15,489,598 bytes, remain
as inputs and evidence. Stable native and sanitizer build directories remain;
shared caches and other sessions' artifacts are untouched.
