# Generated current E adapters

This implements the E portion of step 4 in `m6_json_expression_plan.md` after
the qualified shared runtime checkpoint. Model JSON installation and the full
remaining M6/M7 acceptance retain their original scope.

1. Add the runtime constructor adapter for a default Core path only when a
   wrapper has no path binding. Preserve an existing path and profile. This
   matches public generated Rust expression construction without duplicating
   Context ownership in generated code. Qualify this bounded runtime extension
   before using it in emission.
2. For current native metadata only, emit the validated model naming profile,
   bind each E root to its real native factory spelling and placeholder root,
   and delegate scalar/candidate/relation traversal to the typed runtime methods.
   List first, index and size keep distinct metadata. Preserve historical output.
3. Public generated expression constructors adopt the default path through the
   runtime adapter. Accessor aliases retain canonical identity and their actual
   native spelling. All dynamic allocation remains in the bound Context.
4. Regenerate actual artifacts and compare complete public original/generated
   scalar/entity/list terminal records. Extend real root, nested relation,
   projection, NULL, list and naming-profile workflows; retain complete outputs
   and declared native spellings. Verify lifetimes and selected sanitizers where
   changed generated paths exercise them. Update current Assist to the emitted
   surface, retaining historical guidance separately.

The generator stays a development step. Application methods use lowerCamelCase;
runtime protocols and project paths use their agreed underscore names. Do not
edit generated artifacts or add expression allocation/ownership algorithms to
the emitter. No new semantic compatibility exception is assumed.
