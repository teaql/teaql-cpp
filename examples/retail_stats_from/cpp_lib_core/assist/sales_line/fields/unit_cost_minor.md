# Field Assist: sales_line.unit_cost_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `unitCostMinor()` / `updateUnitCostMinor(const std::int64_t&)`; changed `changedUnitCostMinor()`; evaluation `evalUnitCostMinor()`; expression `getUnitCostMinor()`.
- Scalar predicates: `withUnitCostMinorIs`, `withUnitCostMinorIsNot`, `withUnitCostMinorGreaterThan`, `withUnitCostMinorGreaterThanOrEqualTo`, `withUnitCostMinorLessThan`, `withUnitCostMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withUnitCostMinorBetween(lower, upper)`, `withUnitCostMinorIn(std::span<const std::int64_t>)`, `withUnitCostMinorNotIn(std::span<const std::int64_t>)`, `withUnitCostMinorIsNull()`, `withUnitCostMinorIsNotNull()`.
- Projection/order/group: `selectUnitCostMinor()`, `orderByUnitCostMinorAsc()`, `orderByUnitCostMinorDesc()`, `groupByUnitCostMinor()`.
- Group/count: `groupByUnitCostMinor()`, `groupByUnitCostMinorAs(alias)`, `groupByUnitCostMinorWithFunction(alias, function)`, `countUnitCostMinor()` and `countUnitCostMinorAs(alias)`.
- Scalar aggregate: `sumUnitCostMinor()` uses alias `"sum_unit_cost_minor"`; `sumUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUnitCostMinor()` uses alias `"avg_unit_cost_minor"`; `avgUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUnitCostMinor()` uses alias `"min_unit_cost_minor"`; `minUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUnitCostMinor()` uses alias `"max_unit_cost_minor"`; `maxUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationUnitCostMinor()` and `standardDeviationUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationUnitCostMinor()` and `squareRootOfPopulationStandardDeviationUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceUnitCostMinor()` and `sampleVarianceUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceUnitCostMinor()` and `samplePopulationVarianceUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withUnitCostMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withUnitCostMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
