# Remaining builtin scalar and field-configuration qualification

The [source/configuration inventory](m6_source_configuration_inventory.md)
declares eighteen builtin Rust scalar mappings. Existing current execution
covers ordinary strings, numeric/temporal/JSON fields, clocks and candidates,
but retained migration models do not explicitly declare `text()`, `password()`
or `uniStr()`. Static producer checks do not establish their compiled metadata,
typed codec, Checker or Q/E behavior. The configured unsigned recipe history
also does not prove a non-ID `u64` carrier: several earlier spellings actually
compile to String or i64.

## Declared continuation

1. Add two source-identical field models except for the shared-symbol opt-in.
   Retain every builtin spelling through explicit or synthesized ID/version
   fields. Include required/optional String variants, numeric/temporal/JSON
   fields, automatic creation/update clocks and a proper type-level `rustType`
   override for an unsigned numeric field. Add explicit audit masks and a
   bounded audit-value length; do not infer sensitive behavior from field names.
2. Compile the unchanged locked original and observe its complete metadata,
   native field/layout identities and actual scalar carriers. Record any
   original compiler refusal as a source boundary rather than publishing a
   guessed C++ library. Compile generated C++ against the same facts.
3. Qualify focused complete JSON/E/Checker records for the admitted models:
   Value/NULL/NotLoaded, Unicode lengths, exact numeric boundaries and invalid
   scalar shapes. Preserve required/optional and String/LargeText/Password/
   unique-string distinctions. Reuse qualified runtime owners; generator changes,
   if needed, stay thin and current-only.
4. Observe actual default/self/all/children/any request state for both the
   forward-reference and reverse-collection models. Check source-dependent
   predicate availability and typed calls. Execute admitted SQLite projections
   using actual provider representations; preserve any authentic Date refusal
   rather than broadening or normalizing it silently.
5. Update field/action Assist for any newly exposed contract and record the
   source branches covered. Carry complete examples through current native,
   importing and installed consumers where this adds coverage to the preceding
   four-model delivery matrix. Run focused sanitizers only for an ownership
   change, not because a new scalar fixture exists.

Use the pinned toolchain and exact source references. New Python gates use
unconditional decisions and ordinary/optimized direct/imported controls.
Preserve existing fixtures, proofs and historical scripts. Own and clean every
compiler/probe output while retaining compact source/outcome evidence. This
continuation is part of the existing M6/M7 scope, not a new external integration
or an exhaustive Cartesian product of unrelated configuration options.

## Current checkpoint

The two initial models, `scalar_configuration.xml` and
`scalar_configuration_entity_symbols.xml`, reached the locked original Rust
compiler and each produced seven `E0308` type errors. Their type-level
`rustType="u64"` override selects an unsigned carrier while generated defaults
and accessors still use String. This is an upstream generated-code compilation
failure. No C++ SDK was published for either rejected configuration. Preserve
the models and diagnostics instead of editing the reference to admit them.

The separate `scalar_configuration_builtin.xml` and
`scalar_configuration_builtin_entity_symbols.xml` models omit only that custom
type and its two fields. Both completed original compilation and C++ generation.
The derivation record preserves this exact input difference. Both models now
match 140 complete JSON results and ten complete projection-helper states in
native, importing, installed-header and installed-module execution. Native
metadata also matches both entities under both symbol modes. The shared-symbol
E/finalized-Checker continuation matches all 140 original outcomes in those four
profiles. See the [bounded checkpoint](m6_scalar_configuration_checkpoint.md)
for twelve workflow/profile executions, two metadata consumers and the retained
first observer compilation failure. The
[SQLite continuation](m6_scalar_sqlite_checkpoint.md) now matches all 61 admitted
requests and preserves six original API boundaries, including a current-only
String predicate/Assist correction. Remaining source/configuration/Assist
obligations still keep this continuation and M6/M7 open.

Evidence is retained under
`measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_scalar_configuration_shared_generation_worker.json` and
  `m6_scalar_configuration_entity_generation_worker.json`: the original
  compiler refusals and diagnostics.
- `m6_scalar_configuration_builtin_derivation.json`: the separate admitted
  input derivation.
- `m6_scalar_configuration_builtin_shared_generation_worker.json` and
  `m6_scalar_configuration_builtin_entity_generation_worker.json`: successful
  original compilation and generation for the builtin-only models.
