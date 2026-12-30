# Field Assist: sales_region.region_code

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `regionCode()` / `updateRegionCode(std::string_view)`; changed `changedRegionCode()`; evaluation `evalRegionCode()`; expression `getRegionCode()`.
- Scalar predicates: `withRegionCodeIs`, `withRegionCodeIsNot`, `withRegionCodeGreaterThan`, `withRegionCodeGreaterThanOrEqualTo`, `withRegionCodeLessThan`, `withRegionCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withRegionCodeBetween(lower, upper)`, `withRegionCodeIn(std::span<const String>)`, `withRegionCodeNotIn(std::span<const String>)`, `withRegionCodeIsNull()`, `withRegionCodeIsNotNull()`.
- Projection/order/group: `selectRegionCode()`, `orderByRegionCodeAsc()`, `orderByRegionCodeDesc()`, `groupByRegionCode()`.
- Group/count: `groupByRegionCode()`, `groupByRegionCodeAs(alias)`, `groupByRegionCodeWithFunction(alias, function)`, `countRegionCode()` and `countRegionCodeAs(alias)`.
- Scalar aggregate: `sumRegionCode()` uses alias `"sum_region_code"`; `sumRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgRegionCode()` uses alias `"avg_region_code"`; `avgRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minRegionCode()` uses alias `"min_region_code"`; `minRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxRegionCode()` uses alias `"max_region_code"`; `maxRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withRegionCodeContaining(text)`, `withRegionCodeStartingWith(text)`, `withRegionCodeEndingWith(text)`.

Null alias: `withRegionCodeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withRegionCodeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withRegionCodeNotContaining(value)`.

Text predicate: `withRegionCodeNotStartingWith(value)`.

Text predicate: `withRegionCodeNotEndingWith(value)`.

Text predicate: `withRegionCodeSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
