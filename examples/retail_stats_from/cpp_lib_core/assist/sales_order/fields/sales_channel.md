# Field Assist: sales_order.sales_channel

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `salesChannelId()`; constant ID assignment is internal; changed `changedSalesChannelId()`; evaluation `evalSalesChannelId()`; expression `getSalesChannelId()`.
- Candidate filters: `withSalesChannelIsOnline()` and `withSalesChannelIsNotOnline()`; exact value `1001`.
- Candidate model update: `updateSalesChannelToOnline()`; model and E check: `salesChannelIsOnline()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withSalesChannelIsCounter()` and `withSalesChannelIsNotCounter()`; exact value `1002`.
- Candidate model update: `updateSalesChannelToCounter()`; model and E check: `salesChannelIsCounter()`. E preserves NotLoaded and never performs SQL.
- Scalar predicates: `withSalesChannelIs`, `withSalesChannelIsNot`, `withSalesChannelGreaterThan`, `withSalesChannelGreaterThanOrEqualTo`, `withSalesChannelLessThan`, `withSalesChannelLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesChannelBetween(lower, upper)`, `withSalesChannelIn(std::span<const std::uint64_t>)`, `withSalesChannelNotIn(std::span<const std::uint64_t>)`, `withSalesChannelIsNull()`, `withSalesChannelIsNotNull()`.
- Projection/order/group: `selectSalesChannelId()`, `orderBySalesChannelIdAsc()`, `orderBySalesChannelIdDesc()`, `groupBySalesChannel()`.
- Group/count: `groupBySalesChannel()`, `groupBySalesChannelAs(alias)`, `groupBySalesChannelWithFunction(alias, function)`, `countSalesChannel()` and `countSalesChannelAs(alias)`.
- Forward relation: `salesChannel()` returns const SalesChannel*; constant assignment uses candidate update methods; query `selectSalesChannel()`, `selectSalesChannelWith(SalesChannelRequest<P>)`, `withSalesChannel(SalesChannelRequest<P>)`; expression `getSalesChannel()`.

Null alias: `withSalesChannelIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withSalesChannelIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalSalesChannel()`. Matching: `withSalesChannelMatching(child)`, `withoutSalesChannelMatching(child)`. Presence: `haveSalesChannel()`, `haveNoSalesChannel()`. Facets: `facetBySalesChannelAs(name, child)`, `facetBySalesChannelAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupBySalesChannelWith(child)`, `groupBySalesChannelWithDetails()`, `groupBySalesChannelWithDetailsFrom(child)`. Roll-up: `rollUpToSalesChannel()`, `rollUpToSalesChannelWith(child)`.

[Model/action index](../../../ASSIST.md)
