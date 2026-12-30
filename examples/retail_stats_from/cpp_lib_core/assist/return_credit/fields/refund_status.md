# Field Assist: return_credit.refund_status

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `refundStatusId()`; constant ID assignment is internal; changed `changedRefundStatusId()`; evaluation `evalRefundStatusId()`; expression `getRefundStatusId()`.
- Candidate filters: `withRefundStatusIsRequested()` and `withRefundStatusIsNotRequested()`; exact value `1001`.
- Candidate model update: `updateRefundStatusToRequested()`; model and E check: `refundStatusIsRequested()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withRefundStatusIsSettled()` and `withRefundStatusIsNotSettled()`; exact value `1002`.
- Candidate model update: `updateRefundStatusToSettled()`; model and E check: `refundStatusIsSettled()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withRefundStatusIsRejected()` and `withRefundStatusIsNotRejected()`; exact value `1003`.
- Candidate model update: `updateRefundStatusToRejected()`; model and E check: `refundStatusIsRejected()`. E preserves NotLoaded and never performs SQL.
- Scalar predicates: `withRefundStatusIs`, `withRefundStatusIsNot`, `withRefundStatusGreaterThan`, `withRefundStatusGreaterThanOrEqualTo`, `withRefundStatusLessThan`, `withRefundStatusLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRefundStatusBetween(lower, upper)`, `withRefundStatusIn(std::span<const std::uint64_t>)`, `withRefundStatusNotIn(std::span<const std::uint64_t>)`, `withRefundStatusIsNull()`, `withRefundStatusIsNotNull()`.
- Projection/order/group: `selectRefundStatusId()`, `orderByRefundStatusIdAsc()`, `orderByRefundStatusIdDesc()`, `groupByRefundStatus()`.
- Group/count: `groupByRefundStatus()`, `groupByRefundStatusAs(alias)`, `groupByRefundStatusWithFunction(alias, function)`, `countRefundStatus()` and `countRefundStatusAs(alias)`.
- Forward relation: `refundStatus()` returns const RefundStatus*; constant assignment uses candidate update methods; query `selectRefundStatus()`, `selectRefundStatusWith(RefundStatusRequest<P>)`, `withRefundStatus(RefundStatusRequest<P>)`; expression `getRefundStatus()`.

Null alias: `withRefundStatusIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withRefundStatusIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalRefundStatus()`. Matching: `withRefundStatusMatching(child)`, `withoutRefundStatusMatching(child)`. Presence: `haveRefundStatus()`, `haveNoRefundStatus()`. Facets: `facetByRefundStatusAs(name, child)`, `facetByRefundStatusAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByRefundStatusWith(child)`, `groupByRefundStatusWithDetails()`, `groupByRefundStatusWithDetailsFrom(child)`. Roll-up: `rollUpToRefundStatus()`, `rollUpToRefundStatusWith(child)`.

[Model/action index](../../../ASSIST.md)
