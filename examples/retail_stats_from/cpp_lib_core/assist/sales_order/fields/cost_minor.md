# Field Assist: sales_order.cost_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `costMinor()` / `updateCostMinor(const std::int64_t&)`; changed `changedCostMinor()`; evaluation `evalCostMinor()`; expression `getCostMinor()`.
- Scalar predicates: `withCostMinorIs`, `withCostMinorIsNot`, `withCostMinorGreaterThan`, `withCostMinorGreaterThanOrEqualTo`, `withCostMinorLessThan`, `withCostMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withCostMinorBetween(lower, upper)`, `withCostMinorIn(std::span<const std::int64_t>)`, `withCostMinorNotIn(std::span<const std::int64_t>)`, `withCostMinorIsNull()`, `withCostMinorIsNotNull()`.
- Projection/order/group: `selectCostMinor()`, `orderByCostMinorAsc()`, `orderByCostMinorDesc()`, `groupByCostMinor()`.
- Group/count: `groupByCostMinor()`, `groupByCostMinorAs(alias)`, `groupByCostMinorWithFunction(alias, function)`, `countCostMinor()` and `countCostMinorAs(alias)`.
- Scalar aggregate: `sumCostMinor()` uses alias `"sum_cost_minor"`; `sumCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCostMinor()` uses alias `"avg_cost_minor"`; `avgCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCostMinor()` uses alias `"min_cost_minor"`; `minCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCostMinor()` uses alias `"max_cost_minor"`; `maxCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationCostMinor()` and `standardDeviationCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationCostMinor()` and `squareRootOfPopulationStandardDeviationCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceCostMinor()` and `sampleVarianceCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceCostMinor()` and `samplePopulationVarianceCostMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withCostMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withCostMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
