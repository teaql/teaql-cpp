# Field Assist: return_credit.refund_minor

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `refundMinor()` / `updateRefundMinor(const std::int64_t&)`; changed `changedRefundMinor()`; evaluation `evalRefundMinor()`; expression `getRefundMinor()`.
- Scalar predicates: `withRefundMinorIs`, `withRefundMinorIsNot`, `withRefundMinorGreaterThan`, `withRefundMinorGreaterThanOrEqualTo`, `withRefundMinorLessThan`, `withRefundMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withRefundMinorBetween(lower, upper)`, `withRefundMinorIn(std::span<const std::int64_t>)`, `withRefundMinorNotIn(std::span<const std::int64_t>)`, `withRefundMinorIsNull()`, `withRefundMinorIsNotNull()`.
- Projection/order/group: `selectRefundMinor()`, `orderByRefundMinorAsc()`, `orderByRefundMinorDesc()`, `groupByRefundMinor()`.
- Group/count: `groupByRefundMinor()`, `groupByRefundMinorAs(alias)`, `groupByRefundMinorWithFunction(alias, function)`, `countRefundMinor()` and `countRefundMinorAs(alias)`.
- Scalar aggregate: `sumRefundMinor()` uses alias `"sum_refund_minor"`; `sumRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgRefundMinor()` uses alias `"avg_refund_minor"`; `avgRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minRefundMinor()` uses alias `"min_refund_minor"`; `minRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxRefundMinor()` uses alias `"max_refund_minor"`; `maxRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationRefundMinor()` and `standardDeviationRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationRefundMinor()` and `squareRootOfPopulationStandardDeviationRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceRefundMinor()` and `sampleVarianceRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceRefundMinor()` and `samplePopulationVarianceRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.

Null alias: `withRefundMinorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withRefundMinorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
