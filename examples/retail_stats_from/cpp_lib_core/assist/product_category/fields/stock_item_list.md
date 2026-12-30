# Field Assist: product_category.stock_item_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalStockItemList()`; query view handle: `stockItemListHandle()`.
- Reverse relation: `stockItemList()` returns SmartList<StockItem>&; query `selectStockItemList()`, `selectStockItemListWith(StockItemRequest<P>)`, `withStockItemList(StockItemRequest<P>)`; expression `getStockItemList()`.

Presence: `haveStockItems()`, `haveNoStockItems()`. Matching: `withStockItemListMatching(child)`, `withoutStockItemListMatching(child)`.

Count: `countStockItems()`, `countStockItemsAs(alias)`, `countStockItemsWith(alias, child)`. Statistics/details: `statsFromStockItems(child)`, `statsFromStockItemsAs(alias, child)`, `groupByStockItemsWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromStockItems(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.stockItemsMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.productCategoriesMinimal()
    .statsFromStockItemsAs("byFirstKey", first)
    .statsFromStockItemsAs("bySecondKey", second)
    .limit(20)
    .comment("Read two grouped breakdowns for each parent")
    .purpose("Compare the two populations on the same page");
const auto& page = require_value(request.executeForList(user_context).wait());
```

For each `parent` in `page.data`, look up each alias with
`auto it = parent.dynamic.find("byFirstKey");`. Check `it != parent.dynamic.end()`
before reading `it->second.as_list()`. A non-null list pointer can point to an
empty list when no children match. Each group exposes its keys and measures
through `group.as_object()`. The database computes the groups for the page.

Field statistic: `minCreateTimeOfStockItems()`, `minCreateTimeOfStockItemsAs(alias, child)`.

Field statistic: `maxCreateTimeOfStockItems()`, `maxCreateTimeOfStockItemsAs(alias, child)`.

Field statistic: `minUpdateTimeOfStockItems()`, `minUpdateTimeOfStockItemsAs(alias, child)`.

Field statistic: `maxUpdateTimeOfStockItems()`, `maxUpdateTimeOfStockItemsAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
