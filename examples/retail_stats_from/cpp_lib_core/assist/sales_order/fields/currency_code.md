# Field Assist: sales_order.currency_code

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `currencyCode()` / `updateCurrencyCode(std::string_view)`; changed `changedCurrencyCode()`; evaluation `evalCurrencyCode()`; expression `getCurrencyCode()`.
- Scalar predicates: `withCurrencyCodeIs`, `withCurrencyCodeIsNot`, `withCurrencyCodeGreaterThan`, `withCurrencyCodeGreaterThanOrEqualTo`, `withCurrencyCodeLessThan`, `withCurrencyCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCurrencyCodeBetween(lower, upper)`, `withCurrencyCodeIn(std::span<const String>)`, `withCurrencyCodeNotIn(std::span<const String>)`, `withCurrencyCodeIsNull()`, `withCurrencyCodeIsNotNull()`.
- Projection/order/group: `selectCurrencyCode()`, `orderByCurrencyCodeAsc()`, `orderByCurrencyCodeDesc()`, `groupByCurrencyCode()`.
- Group/count: `groupByCurrencyCode()`, `groupByCurrencyCodeAs(alias)`, `groupByCurrencyCodeWithFunction(alias, function)`, `countCurrencyCode()` and `countCurrencyCodeAs(alias)`.
- Scalar aggregate: `sumCurrencyCode()` uses alias `"sum_currency_code"`; `sumCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCurrencyCode()` uses alias `"avg_currency_code"`; `avgCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCurrencyCode()` uses alias `"min_currency_code"`; `minCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCurrencyCode()` uses alias `"max_currency_code"`; `maxCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCurrencyCodeContaining(text)`, `withCurrencyCodeStartingWith(text)`, `withCurrencyCodeEndingWith(text)`.

Null alias: `withCurrencyCodeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withCurrencyCodeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withCurrencyCodeNotContaining(value)`.

Text predicate: `withCurrencyCodeNotStartingWith(value)`.

Text predicate: `withCurrencyCodeNotEndingWith(value)`.

Text predicate: `withCurrencyCodeSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
