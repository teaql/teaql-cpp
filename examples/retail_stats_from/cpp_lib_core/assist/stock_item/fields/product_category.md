# Field Assist: stock_item.product_category

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `productCategoryId()` / `updateProductCategoryId(const std::uint64_t&)`; changed `changedProductCategoryId()`; evaluation `evalProductCategoryId()`; expression `getProductCategoryId()`.
- Scalar predicates: `withProductCategoryIs`, `withProductCategoryIsNot`, `withProductCategoryGreaterThan`, `withProductCategoryGreaterThanOrEqualTo`, `withProductCategoryLessThan`, `withProductCategoryLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withProductCategoryBetween(lower, upper)`, `withProductCategoryIn(std::span<const std::uint64_t>)`, `withProductCategoryNotIn(std::span<const std::uint64_t>)`, `withProductCategoryIsNull()`, `withProductCategoryIsNotNull()`.
- Projection/order/group: `selectProductCategoryId()`, `orderByProductCategoryIdAsc()`, `orderByProductCategoryIdDesc()`, `groupByProductCategory()`.
- Group/count: `groupByProductCategory()`, `groupByProductCategoryAs(alias)`, `groupByProductCategoryWithFunction(alias, function)`, `countProductCategory()` and `countProductCategoryAs(alias)`.
- Forward relation: `productCategory()` returns const ProductCategory*, `updateProductCategory(const ProductCategory&)`; query `selectProductCategory()`, `selectProductCategoryWith(ProductCategoryRequest<P>)`, `withProductCategory(ProductCategoryRequest<P>)`; expression `getProductCategory()`.

Null alias: `withProductCategoryIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withProductCategoryIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalProductCategory()`. Matching: `withProductCategoryMatching(child)`, `withoutProductCategoryMatching(child)`. Presence: `haveProductCategory()`, `haveNoProductCategory()`. Facets: `facetByProductCategoryAs(name, child)`, `facetByProductCategoryAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByProductCategoryWith(child)`, `groupByProductCategoryWithDetails()`, `groupByProductCategoryWithDetailsFrom(child)`. Roll-up: `rollUpToProductCategory()`, `rollUpToProductCategoryWith(child)`.

[Model/action index](../../../ASSIST.md)
