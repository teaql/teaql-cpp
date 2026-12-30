# Field Assist: sales_line.stock_item

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `stockItemId()` / `updateStockItemId(const std::uint64_t&)`; changed `changedStockItemId()`; evaluation `evalStockItemId()`; expression `getStockItemId()`.
- Scalar predicates: `withStockItemIs`, `withStockItemIsNot`, `withStockItemGreaterThan`, `withStockItemGreaterThanOrEqualTo`, `withStockItemLessThan`, `withStockItemLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withStockItemBetween(lower, upper)`, `withStockItemIn(std::span<const std::uint64_t>)`, `withStockItemNotIn(std::span<const std::uint64_t>)`, `withStockItemIsNull()`, `withStockItemIsNotNull()`.
- Projection/order/group: `selectStockItemId()`, `orderByStockItemIdAsc()`, `orderByStockItemIdDesc()`, `groupByStockItem()`.
- Group/count: `groupByStockItem()`, `groupByStockItemAs(alias)`, `groupByStockItemWithFunction(alias, function)`, `countStockItem()` and `countStockItemAs(alias)`.
- Forward relation: `stockItem()` returns const StockItem*, `updateStockItem(const StockItem&)`; query `selectStockItem()`, `selectStockItemWith(StockItemRequest<P>)`, `withStockItem(StockItemRequest<P>)`; expression `getStockItem()`.

Null alias: `withStockItemIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withStockItemIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalStockItem()`. Matching: `withStockItemMatching(child)`, `withoutStockItemMatching(child)`. Presence: `haveStockItem()`, `haveNoStockItem()`. Facets: `facetByStockItemAs(name, child)`, `facetByStockItemAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByStockItemWith(child)`, `groupByStockItemWithDetails()`, `groupByStockItemWithDetailsFrom(child)`. Roll-up: `rollUpToStockItem()`, `rollUpToStockItemWith(child)`.

[Model/action index](../../../ASSIST.md)
