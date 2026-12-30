# Field Assist: sales_order.member_account

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `memberAccountId()` / `updateMemberAccountId(const std::uint64_t&)`; changed `changedMemberAccountId()`; evaluation `evalMemberAccountId()`; expression `getMemberAccountId()`.
- Scalar predicates: `withMemberAccountIs`, `withMemberAccountIsNot`, `withMemberAccountGreaterThan`, `withMemberAccountGreaterThanOrEqualTo`, `withMemberAccountLessThan`, `withMemberAccountLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withMemberAccountBetween(lower, upper)`, `withMemberAccountIn(std::span<const std::uint64_t>)`, `withMemberAccountNotIn(std::span<const std::uint64_t>)`, `withMemberAccountIsNull()`, `withMemberAccountIsNotNull()`.
- Projection/order/group: `selectMemberAccountId()`, `orderByMemberAccountIdAsc()`, `orderByMemberAccountIdDesc()`, `groupByMemberAccount()`.
- Group/count: `groupByMemberAccount()`, `groupByMemberAccountAs(alias)`, `groupByMemberAccountWithFunction(alias, function)`, `countMemberAccount()` and `countMemberAccountAs(alias)`.
- Forward relation: `memberAccount()` returns const MemberAccount*, `updateMemberAccount(const MemberAccount&)`; query `selectMemberAccount()`, `selectMemberAccountWith(MemberAccountRequest<P>)`, `withMemberAccount(MemberAccountRequest<P>)`; expression `getMemberAccount()`.

Null alias: `withMemberAccountIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withMemberAccountIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalMemberAccount()`. Matching: `withMemberAccountMatching(child)`, `withoutMemberAccountMatching(child)`. Presence: `haveMemberAccount()`, `haveNoMemberAccount()`. Facets: `facetByMemberAccountAs(name, child)`, `facetByMemberAccountAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByMemberAccountWith(child)`, `groupByMemberAccountWithDetails()`, `groupByMemberAccountWithDetailsFrom(child)`. Roll-up: `rollUpToMemberAccount()`, `rollUpToMemberAccountWith(child)`.

[Model/action index](../../../ASSIST.md)
