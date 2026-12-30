# Field Assist: sales_line.sales_order

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `salesOrderId()` / `updateSalesOrderId(const std::uint64_t&)`; changed `changedSalesOrderId()`; evaluation `evalSalesOrderId()`; expression `getSalesOrderId()`.
- Scalar predicates: `withSalesOrderIs`, `withSalesOrderIsNot`, `withSalesOrderGreaterThan`, `withSalesOrderGreaterThanOrEqualTo`, `withSalesOrderLessThan`, `withSalesOrderLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesOrderBetween(lower, upper)`, `withSalesOrderIn(std::span<const std::uint64_t>)`, `withSalesOrderNotIn(std::span<const std::uint64_t>)`, `withSalesOrderIsNull()`, `withSalesOrderIsNotNull()`.
- Projection/order/group: `selectSalesOrderId()`, `orderBySalesOrderIdAsc()`, `orderBySalesOrderIdDesc()`, `groupBySalesOrder()`.
- Group/count: `groupBySalesOrder()`, `groupBySalesOrderAs(alias)`, `groupBySalesOrderWithFunction(alias, function)`, `countSalesOrder()` and `countSalesOrderAs(alias)`.
- Forward relation: `salesOrder()` returns const SalesOrder*, `updateSalesOrder(const SalesOrder&)`; query `selectSalesOrder()`, `selectSalesOrderWith(SalesOrderRequest<P>)`, `withSalesOrder(SalesOrderRequest<P>)`; expression `getSalesOrder()`.

Null alias: `withSalesOrderIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withSalesOrderIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalSalesOrder()`. Matching: `withSalesOrderMatching(child)`, `withoutSalesOrderMatching(child)`. Presence: `haveSalesOrder()`, `haveNoSalesOrder()`. Facets: `facetBySalesOrderAs(name, child)`, `facetBySalesOrderAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupBySalesOrderWith(child)`, `groupBySalesOrderWithDetails()`, `groupBySalesOrderWithDetailsFrom(child)`. Roll-up: `rollUpToSalesOrder()`, `rollUpToSalesOrderWith(child)`.

[Model/action index](../../../ASSIST.md)
