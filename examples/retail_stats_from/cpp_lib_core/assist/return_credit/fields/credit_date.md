# Field Assist: return_credit.credit_date

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `creditDate()` / `updateCreditDate(const Date&)`; changed `changedCreditDate()`; evaluation `evalCreditDate()`; expression `getCreditDate()`.
- Scalar predicates: `withCreditDateIs`, `withCreditDateIsNot`, `withCreditDateGreaterThan`, `withCreditDateGreaterThanOrEqualTo`, `withCreditDateLessThan`, `withCreditDateLessThanOrEqualTo`. Arguments: `const Date&`.
- Range/set/null predicates: `withCreditDateBetween(lower, upper)`, `withCreditDateIn(std::span<const Date>)`, `withCreditDateNotIn(std::span<const Date>)`, `withCreditDateIsNull()`, `withCreditDateIsNotNull()`.
- Projection/order/group: `selectCreditDate()`, `orderByCreditDateAsc()`, `orderByCreditDateDesc()`, `groupByCreditDate()`.
- Group/count: `groupByCreditDate()`, `groupByCreditDateAs(alias)`, `groupByCreditDateWithFunction(alias, function)`, `countCreditDate()` and `countCreditDateAs(alias)`.
- Scalar aggregate: `sumCreditDate()` uses alias `"sum_credit_date"`; `sumCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreditDate()` uses alias `"avg_credit_date"`; `avgCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreditDate()` uses alias `"min_credit_date"`; `minCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreditDate()` uses alias `"max_credit_date"`; `maxCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.

Null alias: `withCreditDateIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withCreditDateIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Date predicates: `withCreditDateBefore(value)`, `withCreditDateAfter(value)` and `withCreditDateBetween(from, to)`.

[Model/action index](../../../ASSIST.md)
