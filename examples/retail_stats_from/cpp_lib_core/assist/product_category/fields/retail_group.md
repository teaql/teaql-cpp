# Field Assist: product_category.retail_group

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `retailGroupId()` / `updateRetailGroupId(const std::uint64_t&)`; changed `changedRetailGroupId()`; evaluation `evalRetailGroupId()`; expression `getRetailGroupId()`.
- Scalar predicates: `withRetailGroupIs`, `withRetailGroupIsNot`, `withRetailGroupGreaterThan`, `withRetailGroupGreaterThanOrEqualTo`, `withRetailGroupLessThan`, `withRetailGroupLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailGroupBetween(lower, upper)`, `withRetailGroupIn(std::span<const std::uint64_t>)`, `withRetailGroupNotIn(std::span<const std::uint64_t>)`, `withRetailGroupIsNull()`, `withRetailGroupIsNotNull()`.
- Projection/order/group: `selectRetailGroupId()`, `orderByRetailGroupIdAsc()`, `orderByRetailGroupIdDesc()`, `groupByRetailGroup()`.
- Group/count: `groupByRetailGroup()`, `groupByRetailGroupAs(alias)`, `groupByRetailGroupWithFunction(alias, function)`, `countRetailGroup()` and `countRetailGroupAs(alias)`.
- Forward relation: `retailGroup()` returns const RetailGroup*, `updateRetailGroup(const RetailGroup&)`; query `selectRetailGroup()`, `selectRetailGroupWith(RetailGroupRequest<P>)`, `withRetailGroup(RetailGroupRequest<P>)`; expression `getRetailGroup()`.

Null alias: `withRetailGroupIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withRetailGroupIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalRetailGroup()`. Matching: `withRetailGroupMatching(child)`, `withoutRetailGroupMatching(child)`. Presence: `haveRetailGroup()`, `haveNoRetailGroup()`. Facets: `facetByRetailGroupAs(name, child)`, `facetByRetailGroupAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByRetailGroupWith(child)`, `groupByRetailGroupWithDetails()`, `groupByRetailGroupWithDetailsFrom(child)`. Roll-up: `rollUpToRetailGroup()`, `rollUpToRetailGroupWith(child)`.

[Model/action index](../../../ASSIST.md)
