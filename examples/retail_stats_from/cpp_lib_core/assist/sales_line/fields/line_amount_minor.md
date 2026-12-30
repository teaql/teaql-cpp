# Field Assist: sales_line.line_amount_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `lineAmountMinor()` / `updateLineAmountMinor(const std::int64_t&)`; changed `changedLineAmountMinor()`; evaluation `evalLineAmountMinor()`; expression `getLineAmountMinor()`.
- Scalar predicates: `withLineAmountMinorIs`, `withLineAmountMinorIsNot`, `withLineAmountMinorGreaterThan`, `withLineAmountMinorGreaterThanOrEqualTo`, `withLineAmountMinorLessThan`, `withLineAmountMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withLineAmountMinorBetween(lower, upper)`, `withLineAmountMinorIn(std::span<const std::int64_t>)`, `withLineAmountMinorNotIn(std::span<const std::int64_t>)`, `withLineAmountMinorIsNull()`, `withLineAmountMinorIsNotNull()`.
- Projection/order/group: `selectLineAmountMinor()`, `orderByLineAmountMinorAsc()`, `orderByLineAmountMinorDesc()`, `groupByLineAmountMinor()`.
- Group/count: `groupByLineAmountMinor()`, `groupByLineAmountMinorAs(alias)`, `groupByLineAmountMinorWithFunction(alias, function)`, `countLineAmountMinor()` and `countLineAmountMinorAs(alias)`.
- Scalar aggregate: `sumLineAmountMinor()` uses alias `"sum_line_amount_minor"`; `sumLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgLineAmountMinor()` uses alias `"avg_line_amount_minor"`; `avgLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minLineAmountMinor()` uses alias `"min_line_amount_minor"`; `minLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxLineAmountMinor()` uses alias `"max_line_amount_minor"`; `maxLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationLineAmountMinor()` and `standardDeviationLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationLineAmountMinor()` and `squareRootOfPopulationStandardDeviationLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceLineAmountMinor()` and `sampleVarianceLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceLineAmountMinor()` and `samplePopulationVarianceLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withLineAmountMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withLineAmountMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
