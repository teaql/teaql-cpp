# Field Assist: sales_line.unit_price_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `unitPriceMinor()` / `updateUnitPriceMinor(const std::int64_t&)`; changed `changedUnitPriceMinor()`; evaluation `evalUnitPriceMinor()`; expression `getUnitPriceMinor()`.
- Scalar predicates: `withUnitPriceMinorIs`, `withUnitPriceMinorIsNot`, `withUnitPriceMinorGreaterThan`, `withUnitPriceMinorGreaterThanOrEqualTo`, `withUnitPriceMinorLessThan`, `withUnitPriceMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withUnitPriceMinorBetween(lower, upper)`, `withUnitPriceMinorIn(std::span<const std::int64_t>)`, `withUnitPriceMinorNotIn(std::span<const std::int64_t>)`, `withUnitPriceMinorIsNull()`, `withUnitPriceMinorIsNotNull()`.
- Projection/order/group: `selectUnitPriceMinor()`, `orderByUnitPriceMinorAsc()`, `orderByUnitPriceMinorDesc()`, `groupByUnitPriceMinor()`.
- Group/count: `groupByUnitPriceMinor()`, `groupByUnitPriceMinorAs(alias)`, `groupByUnitPriceMinorWithFunction(alias, function)`, `countUnitPriceMinor()` and `countUnitPriceMinorAs(alias)`.
- Scalar aggregate: `sumUnitPriceMinor()` uses alias `"sum_unit_price_minor"`; `sumUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUnitPriceMinor()` uses alias `"avg_unit_price_minor"`; `avgUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUnitPriceMinor()` uses alias `"min_unit_price_minor"`; `minUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUnitPriceMinor()` uses alias `"max_unit_price_minor"`; `maxUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationUnitPriceMinor()` and `standardDeviationUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationUnitPriceMinor()` and `squareRootOfPopulationStandardDeviationUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceUnitPriceMinor()` and `sampleVarianceUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceUnitPriceMinor()` and `samplePopulationVarianceUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withUnitPriceMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withUnitPriceMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
