# Field Assist: return_credit.returned_units

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `returnedUnits()` / `updateReturnedUnits(const std::int64_t&)`; changed `changedReturnedUnits()`; evaluation `evalReturnedUnits()`; expression `getReturnedUnits()`.
- Scalar predicates: `withReturnedUnitsIs`, `withReturnedUnitsIsNot`, `withReturnedUnitsGreaterThan`, `withReturnedUnitsGreaterThanOrEqualTo`, `withReturnedUnitsLessThan`, `withReturnedUnitsLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withReturnedUnitsBetween(lower, upper)`, `withReturnedUnitsIn(std::span<const std::int64_t>)`, `withReturnedUnitsNotIn(std::span<const std::int64_t>)`, `withReturnedUnitsIsNull()`, `withReturnedUnitsIsNotNull()`.
- Projection/order/group: `selectReturnedUnits()`, `orderByReturnedUnitsAsc()`, `orderByReturnedUnitsDesc()`, `groupByReturnedUnits()`.
- Group/count: `groupByReturnedUnits()`, `groupByReturnedUnitsAs(alias)`, `groupByReturnedUnitsWithFunction(alias, function)`, `countReturnedUnits()` and `countReturnedUnitsAs(alias)`.
- Scalar aggregate: `sumReturnedUnits()` uses alias `"sum_returned_units"`; `sumReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgReturnedUnits()` uses alias `"avg_returned_units"`; `avgReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minReturnedUnits()` uses alias `"min_returned_units"`; `minReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxReturnedUnits()` uses alias `"max_returned_units"`; `maxReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationReturnedUnits()` and `standardDeviationReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationReturnedUnits()` and `squareRootOfPopulationStandardDeviationReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceReturnedUnits()` and `sampleVarianceReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceReturnedUnits()` and `samplePopulationVarianceReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withReturnedUnitsIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withReturnedUnitsIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
