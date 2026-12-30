# Field Assist: order_status.progress

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `progress()`; Managed by model seed reconciliation. Changed `changedProgress()`; evaluation `evalProgress()`; expression `getProgress()`.
- Candidate filters: `withProgressIsValue0()` and `withProgressIsNotValue0()`; exact value `0`.
- Candidate filters: `withProgressIsValue50()` and `withProgressIsNotValue50()`; exact value `50`.
- Candidate filters: `withProgressIsValue100()` and `withProgressIsNotValue100()`; exact value `100`.
- Scalar predicates: `withProgressIs`, `withProgressIsNot`, `withProgressGreaterThan`, `withProgressGreaterThanOrEqualTo`, `withProgressLessThan`, `withProgressLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withProgressBetween(lower, upper)`, `withProgressIn(std::span<const Decimal>)`, `withProgressNotIn(std::span<const Decimal>)`, `withProgressIsNull()`, `withProgressIsNotNull()`.
- Projection/order/group: `selectProgress()`, `orderByProgressAsc()`, `orderByProgressDesc()`, `groupByProgress()`.
- Group/count: `groupByProgress()`, `groupByProgressAs(alias)`, `groupByProgressWithFunction(alias, function)`, `countProgress()` and `countProgressAs(alias)`.
- Scalar aggregate: `sumProgress()` uses alias `"sum_progress"`; `sumProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgProgress()` uses alias `"avg_progress"`; `avgProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minProgress()` uses alias `"min_progress"`; `minProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxProgress()` uses alias `"max_progress"`; `maxProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationProgress()` and `standardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationProgress()` and `squareRootOfPopulationStandardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceProgress()` and `sampleVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceProgress()` and `samplePopulationVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withProgressIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withProgressIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
