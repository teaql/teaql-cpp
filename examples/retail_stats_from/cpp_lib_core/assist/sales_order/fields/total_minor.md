# Field Assist: sales_order.total_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `totalMinor()` / `updateTotalMinor(const std::int64_t&)`; changed `changedTotalMinor()`; evaluation `evalTotalMinor()`; expression `getTotalMinor()`.
- Scalar predicates: `withTotalMinorIs`, `withTotalMinorIsNot`, `withTotalMinorGreaterThan`, `withTotalMinorGreaterThanOrEqualTo`, `withTotalMinorLessThan`, `withTotalMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withTotalMinorBetween(lower, upper)`, `withTotalMinorIn(std::span<const std::int64_t>)`, `withTotalMinorNotIn(std::span<const std::int64_t>)`, `withTotalMinorIsNull()`, `withTotalMinorIsNotNull()`.
- Projection/order/group: `selectTotalMinor()`, `orderByTotalMinorAsc()`, `orderByTotalMinorDesc()`, `groupByTotalMinor()`.
- Group/count: `groupByTotalMinor()`, `groupByTotalMinorAs(alias)`, `groupByTotalMinorWithFunction(alias, function)`, `countTotalMinor()` and `countTotalMinorAs(alias)`.
- Scalar aggregate: `sumTotalMinor()` uses alias `"sum_total_minor"`; `sumTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgTotalMinor()` uses alias `"avg_total_minor"`; `avgTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minTotalMinor()` uses alias `"min_total_minor"`; `minTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxTotalMinor()` uses alias `"max_total_minor"`; `maxTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationTotalMinor()` and `standardDeviationTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationTotalMinor()` and `squareRootOfPopulationStandardDeviationTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceTotalMinor()` and `sampleVarianceTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceTotalMinor()` and `samplePopulationVarianceTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withTotalMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withTotalMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
