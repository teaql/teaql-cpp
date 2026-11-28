# Current generated Checker/Fix integration

This implements step 6 of `m6_runtime_adapter_plan.md`. Runtime M2-M5 already
provide separate Fix/read-only Check dispatch, mutation eligibility, Context
resolvers and finalized-value checks. Current generated Checkers still use the
historical combined entry, clock-only defaults and no model bounds.

1. Preserve complete runtime/producer preimages and the preceding qualified
   source state. Keep historical generation and its evidence unchanged.
2. Add and qualify compact shared finalized-value bound helpers in the runtime
   before emission uses them. Match the locked typed Value conversions, finite
   floating-point checks, Float widening, exact Decimal bounds and Unicode
   string length findings. Do not move mutation eligibility or dispatch into
   generated code.
3. Emit current separate Fix and read-only Check hooks, managed/custom Context
   field declarations and the source-compatible direct combined entry. Preserve
   the old custom combined callback as the default Fix delegate. Use the shared
   runtime adapter for erased mutation dispatch and keep its eligibility rules.
4. Replace current clock-only emission with the qualified Context resolver,
   actual function arguments and exact Fix provenance. Keep Business-ID and
   Context-root responsibilities distinct. Emit model bounds as thin calls on
   canonical finalized values; retain inherited field ownership and load checks.
5. Compare actual unchanged original/generated Checkers through public typed
   and erased calls. Exercise callback order/eligibility, direct versus mutation
   entry, no-op and actual changes, Context metadata/arguments, failed resolution,
   complete findings, bounds and indexed/canonical identities. Extend real
   SQLite Save, Policy/audit and mixed graph changes after the basic adapters are
   qualified. Preserve the exact approved recovery Fix exception.
6. Update current Assist and capability status with executed behavior. Use
   native and affected CTests by default; use selected sanitizer/module checks
   for new lifetime/export paths. Ordinary/optimized Python must validate both
   valid and altered source/original evidence. Keep compact receipts and remove
   owned disposable compiler products.

This work does not reduce mixed graph Save to CRUD or no-op Save. Complete
mutation/graph/governance integration, remaining generated configuration and
E cases, current module/installed delivery and all final M6/M7 obligations
retain their original scope.
