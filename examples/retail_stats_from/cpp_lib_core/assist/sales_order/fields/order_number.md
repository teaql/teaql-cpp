# Field Assist: sales_order.order_number

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `orderNumber()` / `updateOrderNumber(std::string_view)`; changed `changedOrderNumber()`; evaluation `evalOrderNumber()`; expression `getOrderNumber()`.
- Scalar predicates: `withOrderNumberIs`, `withOrderNumberIsNot`, `withOrderNumberGreaterThan`, `withOrderNumberGreaterThanOrEqualTo`, `withOrderNumberLessThan`, `withOrderNumberLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withOrderNumberBetween(lower, upper)`, `withOrderNumberIn(std::span<const String>)`, `withOrderNumberNotIn(std::span<const String>)`, `withOrderNumberIsNull()`, `withOrderNumberIsNotNull()`.
- Projection/order/group: `selectOrderNumber()`, `orderByOrderNumberAsc()`, `orderByOrderNumberDesc()`, `groupByOrderNumber()`.
- Group/count: `groupByOrderNumber()`, `groupByOrderNumberAs(alias)`, `groupByOrderNumberWithFunction(alias, function)`, `countOrderNumber()` and `countOrderNumberAs(alias)`.
- Scalar aggregate: `sumOrderNumber()` uses alias `"sum_order_number"`; `sumOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgOrderNumber()` uses alias `"avg_order_number"`; `avgOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minOrderNumber()` uses alias `"min_order_number"`; `minOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxOrderNumber()` uses alias `"max_order_number"`; `maxOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withOrderNumberContaining(text)`, `withOrderNumberStartingWith(text)`, `withOrderNumberEndingWith(text)`.

Null alias: `withOrderNumberIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withOrderNumberIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withOrderNumberNotContaining(value)`.

Text predicate: `withOrderNumberNotStartingWith(value)`.

Text predicate: `withOrderNumberNotEndingWith(value)`.

Text predicate: `withOrderNumberSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
