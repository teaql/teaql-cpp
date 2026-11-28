# Runtime E integration

This implements step 3 of `m6_json_expression_plan.md` after the sealed Core
diagnostic checkpoint. It does not change generator emission before runtime
qualification or reduce the remaining M6/M7 acceptance scope.

`tryEval()` returns a checked `ExpressionEvaluation<T>` view of the existing
Core `Result<std::optional<T>, NotLoadedDiagnostic>`. The Result and its nested
payloads belong to the expression Context. The ordinary view owns no strings,
containers or Context. It checks Context state before reading reclaimed memory
and validates entity/list source identities before exposing successful borrows.
Scalar result retention requires an explicit destination copy; borrowed entity
and list payloads cannot silently cross domains.

Current expression wrappers bind an optional checked Core ExpressionPath and a
validated naming profile. Binding a foreign path requires an explicit copy.
Typed traversal supplies canonical property/native method, index, first-element
and operation metadata to the runtime. It appends attempted traversal even when
a prior node is missing, without invoking the unavailable callback. The first
missing position remains frozen. Generic map preserves existing metadata without
inventing an operation. Legacy untyped traversal retains its historical display
path behavior; current diagnostics never parse that string to reconstruct paths.

Current terminal resolution distinguishes Value, NULL and NotLoaded. `tryEval()`
returns a structured diagnostic for NotLoaded. Throwing terminals retain the
exact terminal name and the locked human logic-error rendering through a checked
`ExpressionLogicError`; NULL unwrap uses the scalar, entity or list-specific
message. Fallback factories run only for actual NULL, never Value or NotLoaded.
Existing historical `ExpressionNotLoadedError` and its diagnostics remain
identifiable and unchanged for legacy expression factories.

Qualify scalar/entity/list values, NULL, early/late missing nodes, terminal
rendering, callback errors, cross-domain composition, explicit copies, moved or
destroyed sources, list mutation and actual Context deletion. Exercise native
execution and selected ASan/UBSan with leak scanning disabled. Verify unchanged
legacy tests and complete original generated observations before claiming
generated E parity. Retain complete predecessor sources, exact gate transitions,
ordinary/optimized direct/imported controls and compact compiler evidence.
