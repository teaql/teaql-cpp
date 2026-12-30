# Field Assist: retail_store.floor_sqm

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `floorSqm()` / `updateFloorSqm(const std::int64_t&)`; changed `changedFloorSqm()`; evaluation `evalFloorSqm()`; expression `getFloorSqm()`.
- Scalar predicates: `withFloorSqmIs`, `withFloorSqmIsNot`, `withFloorSqmGreaterThan`, `withFloorSqmGreaterThanOrEqualTo`, `withFloorSqmLessThan`, `withFloorSqmLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withFloorSqmBetween(lower, upper)`, `withFloorSqmIn(std::span<const std::int64_t>)`, `withFloorSqmNotIn(std::span<const std::int64_t>)`, `withFloorSqmIsNull()`, `withFloorSqmIsNotNull()`.
- Projection/order/group: `selectFloorSqm()`, `orderByFloorSqmAsc()`, `orderByFloorSqmDesc()`, `groupByFloorSqm()`.
- Group/count: `groupByFloorSqm()`, `groupByFloorSqmAs(alias)`, `groupByFloorSqmWithFunction(alias, function)`, `countFloorSqm()` and `countFloorSqmAs(alias)`.
- Scalar aggregate: `sumFloorSqm()` uses alias `"sum_floor_sqm"`; `sumFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgFloorSqm()` uses alias `"avg_floor_sqm"`; `avgFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minFloorSqm()` uses alias `"min_floor_sqm"`; `minFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxFloorSqm()` uses alias `"max_floor_sqm"`; `maxFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationFloorSqm()` and `standardDeviationFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationFloorSqm()` and `squareRootOfPopulationStandardDeviationFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceFloorSqm()` and `sampleVarianceFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceFloorSqm()` and `samplePopulationVarianceFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withFloorSqmIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withFloorSqmIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
