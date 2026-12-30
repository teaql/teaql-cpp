# Field Assist: return_credit.sales_line

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `salesLineId()` / `updateSalesLineId(const std::uint64_t&)`; changed `changedSalesLineId()`; evaluation `evalSalesLineId()`; expression `getSalesLineId()`.
- Scalar predicates: `withSalesLineIs`, `withSalesLineIsNot`, `withSalesLineGreaterThan`, `withSalesLineGreaterThanOrEqualTo`, `withSalesLineLessThan`, `withSalesLineLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesLineBetween(lower, upper)`, `withSalesLineIn(std::span<const std::uint64_t>)`, `withSalesLineNotIn(std::span<const std::uint64_t>)`, `withSalesLineIsNull()`, `withSalesLineIsNotNull()`.
- Projection/order/group: `selectSalesLineId()`, `orderBySalesLineIdAsc()`, `orderBySalesLineIdDesc()`, `groupBySalesLine()`.
- Group/count: `groupBySalesLine()`, `groupBySalesLineAs(alias)`, `groupBySalesLineWithFunction(alias, function)`, `countSalesLine()` and `countSalesLineAs(alias)`.
- Forward relation: `salesLine()` returns const SalesLine*, `updateSalesLine(const SalesLine&)`; query `selectSalesLine()`, `selectSalesLineWith(SalesLineRequest<P>)`, `withSalesLine(SalesLineRequest<P>)`; expression `getSalesLine()`.

Null alias: `withSalesLineIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withSalesLineIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalSalesLine()`. Matching: `withSalesLineMatching(child)`, `withoutSalesLineMatching(child)`. Presence: `haveSalesLine()`, `haveNoSalesLine()`. Facets: `facetBySalesLineAs(name, child)`, `facetBySalesLineAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupBySalesLineWith(child)`, `groupBySalesLineWithDetails()`, `groupBySalesLineWithDetailsFrom(child)`. Roll-up: `rollUpToSalesLine()`, `rollUpToSalesLineWith(child)`.

[Model/action index](../../../ASSIST.md)
