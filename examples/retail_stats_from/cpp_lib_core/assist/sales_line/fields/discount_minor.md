# Field Assist: sales_line.discount_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `discountMinor()` / `updateDiscountMinor(const std::int64_t&)`; changed `changedDiscountMinor()`; evaluation `evalDiscountMinor()`; expression `getDiscountMinor()`.
- Scalar predicates: `withDiscountMinorIs`, `withDiscountMinorIsNot`, `withDiscountMinorGreaterThan`, `withDiscountMinorGreaterThanOrEqualTo`, `withDiscountMinorLessThan`, `withDiscountMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withDiscountMinorBetween(lower, upper)`, `withDiscountMinorIn(std::span<const std::int64_t>)`, `withDiscountMinorNotIn(std::span<const std::int64_t>)`, `withDiscountMinorIsNull()`, `withDiscountMinorIsNotNull()`.
- Projection/order/group: `selectDiscountMinor()`, `orderByDiscountMinorAsc()`, `orderByDiscountMinorDesc()`, `groupByDiscountMinor()`.
- Group/count: `groupByDiscountMinor()`, `groupByDiscountMinorAs(alias)`, `groupByDiscountMinorWithFunction(alias, function)`, `countDiscountMinor()` and `countDiscountMinorAs(alias)`.
- Scalar aggregate: `sumDiscountMinor()` uses alias `"sum_discount_minor"`; `sumDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgDiscountMinor()` uses alias `"avg_discount_minor"`; `avgDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minDiscountMinor()` uses alias `"min_discount_minor"`; `minDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxDiscountMinor()` uses alias `"max_discount_minor"`; `maxDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationDiscountMinor()` and `standardDeviationDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationDiscountMinor()` and `squareRootOfPopulationStandardDeviationDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceDiscountMinor()` and `sampleVarianceDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceDiscountMinor()` and `samplePopulationVarianceDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withDiscountMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withDiscountMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
