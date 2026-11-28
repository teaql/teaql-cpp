# Generated model JSON integration

This implements the remaining JSON portion of step 4 in
`m6_json_expression_plan.md`. The qualified runtime codec, traversal, Context
ownership and hydration contracts remain the implementation owners.

1. Preserve the qualified generated E checkpoint and the producer source
   preimages. Inspect the locked Generator 4.3.0 schema, mapping and module
   templates together with the Rust 8.2.0 public codec operations.
2. Emit complete predefined fields, scalar/reference kinds, nullability and
   reverse one/many definitions. Install the resulting Context-owned immutable
   model through all four generated module assembly variants. Expose the
   generated naming profile without introducing static storage for Context data.
3. Emit the raw-value projection adapter required by the strict runtime codec.
   Both strict and presentation serialization delegate to the existing
   `GeneratedEntityJson` traversal; generated code supplies field and relation
   mappings only. Preserve scalar carriers, omitted fields, NULL, empty lists,
   dynamic values and typed relations. Historical generation keeps its branch.
4. Qualify actual generated artifacts against unchanged public original
   generation. Cover codec installation, all module variants, inherited fields,
   three naming profiles, scalar/reference/one/many graphs, partial loading,
   rejected inputs and Context-local allocation. Extend SQLite integration where
   it establishes real loading behavior. Keep exact outputs and any unresolved
   reference differences explicit.
5. Update generated Assist and the capability ledger with verified behavior.
   Run relevant native checks and selected sanitizer workflows for the new
   projection adapters. Keep generated module/installed delivery, broader graph
   and governance checks and final M6/M7 acceptance in the full migration scope.

Generation remains a development step. Do not edit generated artifacts or add a
second codec to the emitter. Reuse compatible build outputs and remove owned
disposable compiler products after saving compact results and source hashes.
