# Field Assist: document.created_by

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `createdBy()` / `updateCreatedBy(std::string_view)`; changed `changedCreatedBy()`; evaluation `evalCreatedBy()`; expression `getCreatedBy()`.
- Scalar predicates: `withCreatedByIs`, `withCreatedByIsNot`, `withCreatedByGreaterThan`, `withCreatedByGreaterThanOrEqualTo`, `withCreatedByLessThan`, `withCreatedByLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCreatedByBetween(lower, upper)`, `withCreatedByIn(std::span<const String>)`, `withCreatedByNotIn(std::span<const String>)`, `withCreatedByIsNull()`, `withCreatedByIsNotNull()`.
- Projection/order/group: `selectCreatedBy()`, `orderByCreatedByAsc()`, `orderByCreatedByDesc()`, `groupByCreatedBy()`.
- Group/count: `groupByCreatedBy()`, `groupByCreatedByAs(alias)`, `groupByCreatedByWithFunction(alias, function)`, `countCreatedBy()` and `countCreatedByAs(alias)`.
- Scalar aggregate: `sumCreatedBy()` uses alias `"sum_created_by"`; `sumCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreatedBy()` uses alias `"avg_created_by"`; `avgCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreatedBy()` uses alias `"min_created_by"`; `minCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreatedBy()` uses alias `"max_created_by"`; `maxCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCreatedByContaining(text)`, `withCreatedByStartingWith(text)`, `withCreatedByEndingWith(text)`.

Null alias: `withCreatedByIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withCreatedByIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withCreatedByNotContaining(value)`.

Text predicate: `withCreatedByNotStartingWith(value)`.

Text predicate: `withCreatedByNotEndingWith(value)`.

Text predicate: `withCreatedBySoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
