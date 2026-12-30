# Field Assist: product_category.category_code

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `categoryCode()` / `updateCategoryCode(std::string_view)`; changed `changedCategoryCode()`; evaluation `evalCategoryCode()`; expression `getCategoryCode()`.
- Scalar predicates: `withCategoryCodeIs`, `withCategoryCodeIsNot`, `withCategoryCodeGreaterThan`, `withCategoryCodeGreaterThanOrEqualTo`, `withCategoryCodeLessThan`, `withCategoryCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCategoryCodeBetween(lower, upper)`, `withCategoryCodeIn(std::span<const String>)`, `withCategoryCodeNotIn(std::span<const String>)`, `withCategoryCodeIsNull()`, `withCategoryCodeIsNotNull()`.
- Projection/order/group: `selectCategoryCode()`, `orderByCategoryCodeAsc()`, `orderByCategoryCodeDesc()`, `groupByCategoryCode()`.
- Group/count: `groupByCategoryCode()`, `groupByCategoryCodeAs(alias)`, `groupByCategoryCodeWithFunction(alias, function)`, `countCategoryCode()` and `countCategoryCodeAs(alias)`.
- Scalar aggregate: `sumCategoryCode()` uses alias `"sum_category_code"`; `sumCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCategoryCode()` uses alias `"avg_category_code"`; `avgCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCategoryCode()` uses alias `"min_category_code"`; `minCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCategoryCode()` uses alias `"max_category_code"`; `maxCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCategoryCodeContaining(text)`, `withCategoryCodeStartingWith(text)`, `withCategoryCodeEndingWith(text)`.

Null alias: `withCategoryCodeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withCategoryCodeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withCategoryCodeNotContaining(value)`.

Text predicate: `withCategoryCodeNotStartingWith(value)`.

Text predicate: `withCategoryCodeNotEndingWith(value)`.

Text predicate: `withCategoryCodeSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
