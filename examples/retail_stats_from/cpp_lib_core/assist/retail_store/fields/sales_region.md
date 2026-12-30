# Field Assist: retail_store.sales_region

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `salesRegionId()` / `updateSalesRegionId(const std::uint64_t&)`; changed `changedSalesRegionId()`; evaluation `evalSalesRegionId()`; expression `getSalesRegionId()`.
- Scalar predicates: `withSalesRegionIs`, `withSalesRegionIsNot`, `withSalesRegionGreaterThan`, `withSalesRegionGreaterThanOrEqualTo`, `withSalesRegionLessThan`, `withSalesRegionLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesRegionBetween(lower, upper)`, `withSalesRegionIn(std::span<const std::uint64_t>)`, `withSalesRegionNotIn(std::span<const std::uint64_t>)`, `withSalesRegionIsNull()`, `withSalesRegionIsNotNull()`.
- Projection/order/group: `selectSalesRegionId()`, `orderBySalesRegionIdAsc()`, `orderBySalesRegionIdDesc()`, `groupBySalesRegion()`.
- Group/count: `groupBySalesRegion()`, `groupBySalesRegionAs(alias)`, `groupBySalesRegionWithFunction(alias, function)`, `countSalesRegion()` and `countSalesRegionAs(alias)`.
- Forward relation: `salesRegion()` returns const SalesRegion*, `updateSalesRegion(const SalesRegion&)`; query `selectSalesRegion()`, `selectSalesRegionWith(SalesRegionRequest<P>)`, `withSalesRegion(SalesRegionRequest<P>)`; expression `getSalesRegion()`.

Null alias: `withSalesRegionIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withSalesRegionIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalSalesRegion()`. Matching: `withSalesRegionMatching(child)`, `withoutSalesRegionMatching(child)`. Presence: `haveSalesRegion()`, `haveNoSalesRegion()`. Facets: `facetBySalesRegionAs(name, child)`, `facetBySalesRegionAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupBySalesRegionWith(child)`, `groupBySalesRegionWithDetails()`, `groupBySalesRegionWithDetailsFrom(child)`. Roll-up: `rollUpToSalesRegion()`, `rollUpToSalesRegionWith(child)`.

[Model/action index](../../../ASSIST.md)
