# Field Assist: retail_group.product_category_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalProductCategoryList()`; query view handle: `productCategoryListHandle()`.
- Reverse relation: `productCategoryList()` returns SmartList<ProductCategory>&; query `selectProductCategoryList()`, `selectProductCategoryListWith(ProductCategoryRequest<P>)`, `withProductCategoryList(ProductCategoryRequest<P>)`; expression `getProductCategoryList()`.

Presence: `haveProductCategories()`, `haveNoProductCategories()`. Matching: `withProductCategoryListMatching(child)`, `withoutProductCategoryListMatching(child)`.

Count: `countProductCategories()`, `countProductCategoriesAs(alias)`, `countProductCategoriesWith(alias, child)`. Statistics/details: `statsFromProductCategories(child)`, `statsFromProductCategoriesAs(alias, child)`, `groupByProductCategoriesWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromProductCategories(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.productCategoriesMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.retailGroupsMinimal()
    .statsFromProductCategoriesAs("byFirstKey", first)
    .statsFromProductCategoriesAs("bySecondKey", second)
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

Field statistic: `minCreateTimeOfProductCategories()`, `minCreateTimeOfProductCategoriesAs(alias, child)`.

Field statistic: `maxCreateTimeOfProductCategories()`, `maxCreateTimeOfProductCategoriesAs(alias, child)`.

Field statistic: `minUpdateTimeOfProductCategories()`, `minUpdateTimeOfProductCategoriesAs(alias, child)`.

Field statistic: `maxUpdateTimeOfProductCategories()`, `maxUpdateTimeOfProductCategoriesAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
