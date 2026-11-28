# Core location ownership checkpoint

This completes step 1 of `m6_json_expression_plan.md`. It is a structural
checkpoint, not structured E diagnostic or full M6/M7 acceptance. The evidence
index is `measurements/migration/2026_11_23_rust_8_2_0/m6_location_move_checkpoint.json`.

`JsonFieldNamingProfile`, `LocationSegment`, `WireLocationSegment`,
`ObjectLocation`, `json_field_name` and `json_field_naming_from_model_value`
now belong to Core. Their public namespaces, signatures and function bodies
remain unchanged. Runtime Checker includes the Core header and retains its
existing exports. Core links only Memory and Async; it does not depend on
Runtime, SQL, DataService or SQLite.

The saved predecessor contains all 484 preceding production hashes and the
eight complete move inputs. A hash-bound extraction recipe derives the exact
ten successor files, including includes, registration, aliases and export
catalog changes. The current gate checks all 486 production files, the exact
Core build registration and the three changed module acceptance files. The
preceding generated-view checkpoint and all historical manifests remain intact.
The active binding gate still protects all 716 acceptance inputs.

Both the header consumer and actual `import teaql_core` consumer compile, link
and execute with only Core/Memory implementation archives and, for imports,
Core/Memory/Async module archives. They verify canonical locations, literal
punctuation, all three naming profiles, JSON pointer escaping, Unicode uppercase
expansion, invalid-profile refusal, wire projection, namespace identity and an
explicit destination copy after source arena close. The PMR default resource
is disabled in both executions.

Six rebuilt native Checker/I18n tests pass, including reentrant Context close.
Ordinary and optimized Python each reject 70 move corruptions through direct
and imported helpers. Existing binding controls each reject 24 corruptions,
including six actual file mutations/missing files/symbolic aliases. Module
catalog verification reports 1,742 exports across seven modules. Module path
verification establishes structure and provenance, not runtime semantics.

The initial consumer receipts are retained as failures. The first module
attempt combined a stale BMI with a compile-time `-pthread` option absent from
the CMake module build. The next attempt correctly rebuilt `teaql_core_module`
but exposed a missing explicit standard `<variant>` include in the consumer.
The final consumer uses the actual module build's compilation configuration,
links pthread without changing BMI macros, includes the standard facilities it
uses, and passes both modes. The earlier `--target teaql_core` module-preset
build proves only the implementation archive; it is not the module export
proof. The initial partial-registration build is likewise not a linking proof.

Disposable consumer executables are removed after each attempt; compact
commands, hashes and failure/success receipts remain. Stable native and module
build directories are retained. No sanitizer, MIPS, physical-router or release
qualification is claimed here. ExpressionPath, structured NotLoaded,
`tryEval()`, generated E adapters and model JSON/naming remain subsequent work.
