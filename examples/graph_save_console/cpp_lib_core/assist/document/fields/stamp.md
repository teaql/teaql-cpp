# Field Assist: document.stamp

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `stamp()` / `updateStamp(std::string_view)`; changed `changedStamp()`; evaluation `evalStamp()`; expression `getStamp()`.
- Scalar predicates: `withStampIs`, `withStampIsNot`, `withStampGreaterThan`, `withStampGreaterThanOrEqualTo`, `withStampLessThan`, `withStampLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withStampBetween(lower, upper)`, `withStampIn(std::span<const String>)`, `withStampNotIn(std::span<const String>)`, `withStampIsNull()`, `withStampIsNotNull()`.
- Projection/order/group: `selectStamp()`, `orderByStampAsc()`, `orderByStampDesc()`, `groupByStamp()`.
- Group/count: `groupByStamp()`, `groupByStampAs(alias)`, `groupByStampWithFunction(alias, function)`, `countStamp()` and `countStampAs(alias)`.
- Scalar aggregate: `sumStamp()` uses alias `"sum_stamp"`; `sumStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgStamp()` uses alias `"avg_stamp"`; `avgStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minStamp()` uses alias `"min_stamp"`; `minStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxStamp()` uses alias `"max_stamp"`; `maxStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withStampContaining(text)`, `withStampStartingWith(text)`, `withStampEndingWith(text)`.

Null alias: `withStampIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withStampIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withStampNotContaining(value)`.

Text predicate: `withStampNotStartingWith(value)`.

Text predicate: `withStampNotEndingWith(value)`.

Text predicate: `withStampSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
