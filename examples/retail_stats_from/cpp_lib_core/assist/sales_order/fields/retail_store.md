# Field Assist: sales_order.retail_store

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `retailStoreId()` / `updateRetailStoreId(const std::uint64_t&)`; changed `changedRetailStoreId()`; evaluation `evalRetailStoreId()`; expression `getRetailStoreId()`.
- Scalar predicates: `withRetailStoreIs`, `withRetailStoreIsNot`, `withRetailStoreGreaterThan`, `withRetailStoreGreaterThanOrEqualTo`, `withRetailStoreLessThan`, `withRetailStoreLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailStoreBetween(lower, upper)`, `withRetailStoreIn(std::span<const std::uint64_t>)`, `withRetailStoreNotIn(std::span<const std::uint64_t>)`, `withRetailStoreIsNull()`, `withRetailStoreIsNotNull()`.
- Projection/order/group: `selectRetailStoreId()`, `orderByRetailStoreIdAsc()`, `orderByRetailStoreIdDesc()`, `groupByRetailStore()`.
- Group/count: `groupByRetailStore()`, `groupByRetailStoreAs(alias)`, `groupByRetailStoreWithFunction(alias, function)`, `countRetailStore()` and `countRetailStoreAs(alias)`.
- Forward relation: `retailStore()` returns const RetailStore*, `updateRetailStore(const RetailStore&)`; query `selectRetailStore()`, `selectRetailStoreWith(RetailStoreRequest<P>)`, `withRetailStore(RetailStoreRequest<P>)`; expression `getRetailStore()`.

Null alias: `withRetailStoreIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withRetailStoreIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalRetailStore()`. Matching: `withRetailStoreMatching(child)`, `withoutRetailStoreMatching(child)`. Presence: `haveRetailStore()`, `haveNoRetailStore()`. Facets: `facetByRetailStoreAs(name, child)`, `facetByRetailStoreAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByRetailStoreWith(child)`, `groupByRetailStoreWithDetails()`, `groupByRetailStoreWithDetailsFrom(child)`. Roll-up: `rollUpToRetailStore()`, `rollUpToRetailStoreWith(child)`.

[Model/action index](../../../ASSIST.md)
