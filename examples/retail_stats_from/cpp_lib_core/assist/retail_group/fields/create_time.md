# Field Assist: retail_group.create_time

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Candidate filters: `withCreateTimeIsCreateTime()` and `withCreateTimeIsNotCreateTime()`; exact value `createTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.

Null alias: `withCreateTimeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withCreateTimeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
