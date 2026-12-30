# Field Assist: stock_item.sku_code

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `skuCode()` / `updateSkuCode(std::string_view)`; changed `changedSkuCode()`; evaluation `evalSkuCode()`; expression `getSkuCode()`.
- Scalar predicates: `withSkuCodeIs`, `withSkuCodeIsNot`, `withSkuCodeGreaterThan`, `withSkuCodeGreaterThanOrEqualTo`, `withSkuCodeLessThan`, `withSkuCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withSkuCodeBetween(lower, upper)`, `withSkuCodeIn(std::span<const String>)`, `withSkuCodeNotIn(std::span<const String>)`, `withSkuCodeIsNull()`, `withSkuCodeIsNotNull()`.
- Projection/order/group: `selectSkuCode()`, `orderBySkuCodeAsc()`, `orderBySkuCodeDesc()`, `groupBySkuCode()`.
- Group/count: `groupBySkuCode()`, `groupBySkuCodeAs(alias)`, `groupBySkuCodeWithFunction(alias, function)`, `countSkuCode()` and `countSkuCodeAs(alias)`.
- Scalar aggregate: `sumSkuCode()` uses alias `"sum_sku_code"`; `sumSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgSkuCode()` uses alias `"avg_sku_code"`; `avgSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minSkuCode()` uses alias `"min_sku_code"`; `minSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxSkuCode()` uses alias `"max_sku_code"`; `maxSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withSkuCodeContaining(text)`, `withSkuCodeStartingWith(text)`, `withSkuCodeEndingWith(text)`.

Null alias: `withSkuCodeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withSkuCodeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withSkuCodeNotContaining(value)`.

Text predicate: `withSkuCodeNotStartingWith(value)`.

Text predicate: `withSkuCodeNotEndingWith(value)`.

Text predicate: `withSkuCodeSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
