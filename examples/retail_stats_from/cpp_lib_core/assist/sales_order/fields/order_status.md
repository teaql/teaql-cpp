# Field Assist: sales_order.order_status

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `orderStatusId()`; constant ID assignment is internal; changed `changedOrderStatusId()`; evaluation `evalOrderStatusId()`; expression `getOrderStatusId()`.
- Candidate filters: `withOrderStatusIsDraft()` and `withOrderStatusIsNotDraft()`; exact value `1001`.
- Candidate model update: `updateOrderStatusToDraft()`; model and E check: `orderStatusIsDraft()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withOrderStatusIsConfirmed()` and `withOrderStatusIsNotConfirmed()`; exact value `1002`.
- Candidate model update: `updateOrderStatusToConfirmed()`; model and E check: `orderStatusIsConfirmed()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withOrderStatusIsPaid()` and `withOrderStatusIsNotPaid()`; exact value `1003`.
- Candidate model update: `updateOrderStatusToPaid()`; model and E check: `orderStatusIsPaid()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withOrderStatusIsCancelled()` and `withOrderStatusIsNotCancelled()`; exact value `1004`.
- Candidate model update: `updateOrderStatusToCancelled()`; model and E check: `orderStatusIsCancelled()`. E preserves NotLoaded and never performs SQL.
- Scalar predicates: `withOrderStatusIs`, `withOrderStatusIsNot`, `withOrderStatusGreaterThan`, `withOrderStatusGreaterThanOrEqualTo`, `withOrderStatusLessThan`, `withOrderStatusLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withOrderStatusBetween(lower, upper)`, `withOrderStatusIn(std::span<const std::uint64_t>)`, `withOrderStatusNotIn(std::span<const std::uint64_t>)`, `withOrderStatusIsNull()`, `withOrderStatusIsNotNull()`.
- Projection/order/group: `selectOrderStatusId()`, `orderByOrderStatusIdAsc()`, `orderByOrderStatusIdDesc()`, `groupByOrderStatus()`.
- Group/count: `groupByOrderStatus()`, `groupByOrderStatusAs(alias)`, `groupByOrderStatusWithFunction(alias, function)`, `countOrderStatus()` and `countOrderStatusAs(alias)`.
- Forward relation: `orderStatus()` returns const OrderStatus*; constant assignment uses candidate update methods; query `selectOrderStatus()`, `selectOrderStatusWith(OrderStatusRequest<P>)`, `withOrderStatus(OrderStatusRequest<P>)`; expression `getOrderStatus()`.

Null alias: `withOrderStatusIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withOrderStatusIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalOrderStatus()`. Matching: `withOrderStatusMatching(child)`, `withoutOrderStatusMatching(child)`. Presence: `haveOrderStatus()`, `haveNoOrderStatus()`. Facets: `facetByOrderStatusAs(name, child)`, `facetByOrderStatusAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByOrderStatusWith(child)`, `groupByOrderStatusWithDetails()`, `groupByOrderStatusWithDetailsFrom(child)`. Roll-up: `rollUpToOrderStatus()`, `rollUpToOrderStatusWith(child)`.

[Model/action index](../../../ASSIST.md)
