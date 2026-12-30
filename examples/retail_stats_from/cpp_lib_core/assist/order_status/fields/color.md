# Field Assist: order_status.color

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `color()`; Managed by model seed reconciliation. Changed `changedColor()`; evaluation `evalColor()`; expression `getColor()`.
- Candidate filters: `withColorIsValue687386()` and `withColorIsNotValue687386()`; exact value `#687386`.
- Candidate filters: `withColorIsValue415dc5()` and `withColorIsNotValue415dc5()`; exact value `#415DC5`.
- Candidate filters: `withColorIsValue11744E()` and `withColorIsNotValue11744E()`; exact value `#11744E`.
- Candidate filters: `withColorIsA04b36()` and `withColorIsNotA04b36()`; exact value `#A04B36`.
- Scalar predicates: `withColorIs`, `withColorIsNot`, `withColorGreaterThan`, `withColorGreaterThanOrEqualTo`, `withColorLessThan`, `withColorLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withColorBetween(lower, upper)`, `withColorIn(std::span<const String>)`, `withColorNotIn(std::span<const String>)`, `withColorIsNull()`, `withColorIsNotNull()`.
- Projection/order/group: `selectColor()`, `orderByColorAsc()`, `orderByColorDesc()`, `groupByColor()`.
- Group/count: `groupByColor()`, `groupByColorAs(alias)`, `groupByColorWithFunction(alias, function)`, `countColor()` and `countColorAs(alias)`.
- Scalar aggregate: `sumColor()` uses alias `"sum_color"`; `sumColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgColor()` uses alias `"avg_color"`; `avgColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minColor()` uses alias `"min_color"`; `minColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxColor()` uses alias `"max_color"`; `maxColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withColorContaining(text)`, `withColorStartingWith(text)`, `withColorEndingWith(text)`.

Null alias: `withColorIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withColorIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withColorNotContaining(value)`.

Text predicate: `withColorNotStartingWith(value)`.

Text predicate: `withColorNotEndingWith(value)`.

Text predicate: `withColorSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
