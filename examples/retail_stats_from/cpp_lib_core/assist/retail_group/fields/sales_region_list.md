# Field Assist: retail_group.sales_region_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalSalesRegionList()`; query view handle: `salesRegionListHandle()`.
- Reverse relation: `salesRegionList()` returns SmartList<SalesRegion>&; query `selectSalesRegionList()`, `selectSalesRegionListWith(SalesRegionRequest<P>)`, `withSalesRegionList(SalesRegionRequest<P>)`; expression `getSalesRegionList()`.

Presence: `haveSalesRegions()`, `haveNoSalesRegions()`. Matching: `withSalesRegionListMatching(child)`, `withoutSalesRegionListMatching(child)`.

Count: `countSalesRegions()`, `countSalesRegionsAs(alias)`, `countSalesRegionsWith(alias, child)`. Statistics/details: `statsFromSalesRegions(child)`, `statsFromSalesRegionsAs(alias, child)`, `groupBySalesRegionsWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromSalesRegions(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.salesRegionsMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.retailGroupsMinimal()
    .statsFromSalesRegionsAs("byFirstKey", first)
    .statsFromSalesRegionsAs("bySecondKey", second)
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

Field statistic: `minCreateTimeOfSalesRegions()`, `minCreateTimeOfSalesRegionsAs(alias, child)`.

Field statistic: `maxCreateTimeOfSalesRegions()`, `maxCreateTimeOfSalesRegionsAs(alias, child)`.

Field statistic: `minUpdateTimeOfSalesRegions()`, `minUpdateTimeOfSalesRegionsAs(alias, child)`.

Field statistic: `maxUpdateTimeOfSalesRegions()`, `maxUpdateTimeOfSalesRegionsAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
