# Field Assist: return_credit.recovered_cost_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `recoveredCostMinor()` / `updateRecoveredCostMinor(const std::int64_t&)`; changed `changedRecoveredCostMinor()`; evaluation `evalRecoveredCostMinor()`; expression `getRecoveredCostMinor()`.
- Scalar predicates: `withRecoveredCostMinorIs`, `withRecoveredCostMinorIsNot`, `withRecoveredCostMinorGreaterThan`, `withRecoveredCostMinorGreaterThanOrEqualTo`, `withRecoveredCostMinorLessThan`, `withRecoveredCostMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withRecoveredCostMinorBetween(lower, upper)`, `withRecoveredCostMinorIn(std::span<const std::int64_t>)`, `withRecoveredCostMinorNotIn(std::span<const std::int64_t>)`, `withRecoveredCostMinorIsNull()`, `withRecoveredCostMinorIsNotNull()`.
- Projection/order/group: `selectRecoveredCostMinor()`, `orderByRecoveredCostMinorAsc()`, `orderByRecoveredCostMinorDesc()`, `groupByRecoveredCostMinor()`.
- Group/count: `groupByRecoveredCostMinor()`, `groupByRecoveredCostMinorAs(alias)`, `groupByRecoveredCostMinorWithFunction(alias, function)`, `countRecoveredCostMinor()` and `countRecoveredCostMinorAs(alias)`.
- Scalar aggregate: `sumRecoveredCostMinor()` uses alias `"sum_recovered_cost_minor"`; `sumRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgRecoveredCostMinor()` uses alias `"avg_recovered_cost_minor"`; `avgRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minRecoveredCostMinor()` uses alias `"min_recovered_cost_minor"`; `minRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxRecoveredCostMinor()` uses alias `"max_recovered_cost_minor"`; `maxRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationRecoveredCostMinor()` and `standardDeviationRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationRecoveredCostMinor()` and `squareRootOfPopulationStandardDeviationRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceRecoveredCostMinor()` and `sampleVarianceRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceRecoveredCostMinor()` and `samplePopulationVarianceRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withRecoveredCostMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withRecoveredCostMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
