# Field Assist: retail_group.update_time

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Candidate filters: `withUpdateTimeIsUpdateTime()` and `withUpdateTimeIsNotUpdateTime()`; exact value `updateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.

Null alias: `withUpdateTimeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withUpdateTimeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

[Model/action index](../../../ASSIST.md)
