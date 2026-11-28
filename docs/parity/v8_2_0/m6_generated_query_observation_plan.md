# Current generated executor query observation correction

The complete operand matrix demonstrates that the current C++ service adapter
still applies the historical producer's default query observation behavior.
It drops the per-request failure observer. All six original/native executions
finish, but each C++ profile omits eight retained SQL entries when the root table
is absent. The locked 4.3.0 service executor explicitly delegates query observers
and query-log intent to its inner SQL executor.

1. Preserve the six complete raw comparisons and exact source preimages. Keep
   the historical adapter's default behavior for retained 5.0.6 consumers.
2. Add an explicit current query-observation policy to the runtime adapter.
   Its current branch delegates query-log intent and the per-request query
   observer to the existing inner executor. Query execution, provider errors,
   statement lifetime and mutation defaults continue through their existing
   owners. Do not synthesize missing SQL entries in a probe or logger wrapper.
3. Qualify the runtime first with actual SQL pipeline failure, unwind,
   cancellation, disabled observation, copy/lifetime and field-intent checks.
   Run the relevant native and focused sanitizer contracts; leak scanning stays
   disabled. Preserve the historical default branch and its existing tests.
4. Select the current policy from actual admitted current native compiler
   configuration in the generator. Keep historical emitted implementation
   bytes unchanged. The generator emits a thin policy selection; do not edit
   retained SDKs or duplicate SQL logging algorithms in generated source.
5. Replay all six complete operand profiles against newly sealed publications
   and the exact unchanged original runtime outcomes. Qualify the admitted
   native lowerCamelCase spellings only in diagnostic code expressions, keeping
   the original records and every business value, location, error and SQL field.
   Requalify ordinary/optimized direct/imported corruption controls, source
   transitions, formatting, structural checks and relevant module consumers.

The raw matrix's expression differences reflect the agreed C++ API naming.
Only diagnostic expression labels may use the explicit method-spelling map;
no missing statement, failure or business data may be filtered or normalized.
Additional generated callback/configuration inventory and complete source/
Assist/installed/module/M6/M7 delivery retain their existing obligations. This
correction does not establish full ServiceRuntimeExecutor or generator parity.
