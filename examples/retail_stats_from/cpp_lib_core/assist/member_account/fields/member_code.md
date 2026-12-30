# Field Assist: member_account.member_code

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `memberCode()` / `updateMemberCode(std::string_view)`; changed `changedMemberCode()`; evaluation `evalMemberCode()`; expression `getMemberCode()`.
- Scalar predicates: `withMemberCodeIs`, `withMemberCodeIsNot`, `withMemberCodeGreaterThan`, `withMemberCodeGreaterThanOrEqualTo`, `withMemberCodeLessThan`, `withMemberCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withMemberCodeBetween(lower, upper)`, `withMemberCodeIn(std::span<const String>)`, `withMemberCodeNotIn(std::span<const String>)`, `withMemberCodeIsNull()`, `withMemberCodeIsNotNull()`.
- Projection/order/group: `selectMemberCode()`, `orderByMemberCodeAsc()`, `orderByMemberCodeDesc()`, `groupByMemberCode()`.
- Group/count: `groupByMemberCode()`, `groupByMemberCodeAs(alias)`, `groupByMemberCodeWithFunction(alias, function)`, `countMemberCode()` and `countMemberCodeAs(alias)`.
- Scalar aggregate: `sumMemberCode()` uses alias `"sum_member_code"`; `sumMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgMemberCode()` uses alias `"avg_member_code"`; `avgMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minMemberCode()` uses alias `"min_member_code"`; `minMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxMemberCode()` uses alias `"max_member_code"`; `maxMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withMemberCodeContaining(text)`, `withMemberCodeStartingWith(text)`, `withMemberCodeEndingWith(text)`.

Null alias: `withMemberCodeIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withMemberCodeIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Text predicate: `withMemberCodeNotContaining(value)`.

Text predicate: `withMemberCodeNotStartingWith(value)`.

Text predicate: `withMemberCodeNotEndingWith(value)`.

Text predicate: `withMemberCodeSoundingLike(value)`.

[Model/action index](../../../ASSIST.md)
