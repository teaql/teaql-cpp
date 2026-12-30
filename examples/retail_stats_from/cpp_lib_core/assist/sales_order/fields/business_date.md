# Field Assist: sales_order.business_date

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `businessDate()` / `updateBusinessDate(const Date&)`; changed `changedBusinessDate()`; evaluation `evalBusinessDate()`; expression `getBusinessDate()`.
- Scalar predicates: `withBusinessDateIs`, `withBusinessDateIsNot`, `withBusinessDateGreaterThan`, `withBusinessDateGreaterThanOrEqualTo`, `withBusinessDateLessThan`, `withBusinessDateLessThanOrEqualTo`. Arguments: `const Date&`.
- Range/set/null predicates: `withBusinessDateBetween(lower, upper)`, `withBusinessDateIn(std::span<const Date>)`, `withBusinessDateNotIn(std::span<const Date>)`, `withBusinessDateIsNull()`, `withBusinessDateIsNotNull()`.
- Projection/order/group: `selectBusinessDate()`, `orderByBusinessDateAsc()`, `orderByBusinessDateDesc()`, `groupByBusinessDate()`.
- Group/count: `groupByBusinessDate()`, `groupByBusinessDateAs(alias)`, `groupByBusinessDateWithFunction(alias, function)`, `countBusinessDate()` and `countBusinessDateAs(alias)`.
- Scalar aggregate: `sumBusinessDate()` uses alias `"sum_business_date"`; `sumBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgBusinessDate()` uses alias `"avg_business_date"`; `avgBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minBusinessDate()` uses alias `"min_business_date"`; `minBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxBusinessDate()` uses alias `"max_business_date"`; `maxBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.

Null alias: `withBusinessDateIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withBusinessDateIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Date predicates: `withBusinessDateBefore(value)`, `withBusinessDateAfter(value)` and `withBusinessDateBetween(from, to)`.

[Model/action index](../../../ASSIST.md)
