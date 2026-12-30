# Field Assist: retail_store.store_code

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `storeCode()` / `updateStoreCode(std::string_view)`; changed `changedStoreCode()`; evaluation `evalStoreCode()`; expression `getStoreCode()`.
- Scalar predicates: `withStoreCodeIs`, `withStoreCodeIsNot`, `withStoreCodeGreaterThan`, `withStoreCodeGreaterThanOrEqualTo`, `withStoreCodeLessThan`, `withStoreCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withStoreCodeBetween(lower, upper)`, `withStoreCodeIn(std::span<const String>)`, `withStoreCodeNotIn(std::span<const String>)`, `withStoreCodeIsNull()`, `withStoreCodeIsNotNull()`.
- Projection/order/group: `selectStoreCode()`, `orderByStoreCodeAsc()`, `orderByStoreCodeDesc()`, `groupByStoreCode()`.
- Group/count: `groupByStoreCode()`, `groupByStoreCodeAs(alias)`, `groupByStoreCodeWithFunction(alias, function)`, `countStoreCode()` and `countStoreCodeAs(alias)`.
- Scalar aggregate: `sumStoreCode()` uses alias `"sum_store_code"`; `sumStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgStoreCode()` uses alias `"avg_store_code"`; `avgStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minStoreCode()` uses alias `"min_store_code"`; `minStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxStoreCode()` uses alias `"max_store_code"`; `maxStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withStoreCodeContaining(text)`, `withStoreCodeStartingWith(text)`, `withStoreCodeEndingWith(text)`.

Null alias: `withStoreCodeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withStoreCodeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withStoreCodeNotContaining(value)`.

Text predicate: `withStoreCodeNotStartingWith(value)`.

Text predicate: `withStoreCodeNotEndingWith(value)`.

Text predicate: `withStoreCodeSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
