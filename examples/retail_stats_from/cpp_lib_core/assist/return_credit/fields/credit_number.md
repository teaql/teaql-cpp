# Field Assist: return_credit.credit_number

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `creditNumber()` / `updateCreditNumber(std::string_view)`; changed `changedCreditNumber()`; evaluation `evalCreditNumber()`; expression `getCreditNumber()`.
- Scalar predicates: `withCreditNumberIs`, `withCreditNumberIsNot`, `withCreditNumberGreaterThan`, `withCreditNumberGreaterThanOrEqualTo`, `withCreditNumberLessThan`, `withCreditNumberLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCreditNumberBetween(lower, upper)`, `withCreditNumberIn(std::span<const String>)`, `withCreditNumberNotIn(std::span<const String>)`, `withCreditNumberIsNull()`, `withCreditNumberIsNotNull()`.
- Projection/order/group: `selectCreditNumber()`, `orderByCreditNumberAsc()`, `orderByCreditNumberDesc()`, `groupByCreditNumber()`.
- Group/count: `groupByCreditNumber()`, `groupByCreditNumberAs(alias)`, `groupByCreditNumberWithFunction(alias, function)`, `countCreditNumber()` and `countCreditNumberAs(alias)`.
- Scalar aggregate: `sumCreditNumber()` uses alias `"sum_credit_number"`; `sumCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreditNumber()` uses alias `"avg_credit_number"`; `avgCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreditNumber()` uses alias `"min_credit_number"`; `minCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreditNumber()` uses alias `"max_credit_number"`; `maxCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCreditNumberContaining(text)`, `withCreditNumberStartingWith(text)`, `withCreditNumberEndingWith(text)`.

Null alias: `withCreditNumberIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withCreditNumberIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withCreditNumberNotContaining(value)`.

Text predicate: `withCreditNumberNotStartingWith(value)`.

Text predicate: `withCreditNumberNotEndingWith(value)`.

Text predicate: `withCreditNumberSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
