# Field Assist: order_status.display_order

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `displayOrder()`; Managed by model seed reconciliation. Changed `changedDisplayOrder()`; evaluation `evalDisplayOrder()`; expression `getDisplayOrder()`.
- Candidate filters: `withDisplayOrderIsValue1()` and `withDisplayOrderIsNotValue1()`; exact value `1`.
- Candidate filters: `withDisplayOrderIsValue2()` and `withDisplayOrderIsNotValue2()`; exact value `2`.
- Candidate filters: `withDisplayOrderIsValue3()` and `withDisplayOrderIsNotValue3()`; exact value `3`.
- Candidate filters: `withDisplayOrderIsValue4()` and `withDisplayOrderIsNotValue4()`; exact value `4`.
- Scalar predicates: `withDisplayOrderIs`, `withDisplayOrderIsNot`, `withDisplayOrderGreaterThan`, `withDisplayOrderGreaterThanOrEqualTo`, `withDisplayOrderLessThan`, `withDisplayOrderLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withDisplayOrderBetween(lower, upper)`, `withDisplayOrderIn(std::span<const Decimal>)`, `withDisplayOrderNotIn(std::span<const Decimal>)`, `withDisplayOrderIsNull()`, `withDisplayOrderIsNotNull()`.
- Projection/order/group: `selectDisplayOrder()`, `orderByDisplayOrderAsc()`, `orderByDisplayOrderDesc()`, `groupByDisplayOrder()`.
- Group/count: `groupByDisplayOrder()`, `groupByDisplayOrderAs(alias)`, `groupByDisplayOrderWithFunction(alias, function)`, `countDisplayOrder()` and `countDisplayOrderAs(alias)`.
- Scalar aggregate: `sumDisplayOrder()` uses alias `"sum_display_order"`; `sumDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgDisplayOrder()` uses alias `"avg_display_order"`; `avgDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minDisplayOrder()` uses alias `"min_display_order"`; `minDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxDisplayOrder()` uses alias `"max_display_order"`; `maxDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationDisplayOrder()` and `standardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationDisplayOrder()` and `squareRootOfPopulationStandardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceDisplayOrder()` and `sampleVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceDisplayOrder()` and `samplePopulationVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withDisplayOrderIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withDisplayOrderIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
