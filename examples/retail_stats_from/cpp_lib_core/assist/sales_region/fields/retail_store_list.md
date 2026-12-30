# Field Assist: sales_region.retail_store_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalRetailStoreList()`; query view handle: `retailStoreListHandle()`.
- Reverse relation: `retailStoreList()` returns SmartList<RetailStore>&; query `selectRetailStoreList()`, `selectRetailStoreListWith(RetailStoreRequest<P>)`, `withRetailStoreList(RetailStoreRequest<P>)`; expression `getRetailStoreList()`.

Presence: `haveRetailStores()`, `haveNoRetailStores()`. Matching: `withRetailStoreListMatching(child)`, `withoutRetailStoreListMatching(child)`.

Count: `countRetailStores()`, `countRetailStoresAs(alias)`, `countRetailStoresWith(alias, child)`. Statistics/details: `statsFromRetailStores(child)`, `statsFromRetailStoresAs(alias, child)`, `groupByRetailStoresWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromRetailStores(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.retailStoresMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.salesRegionsMinimal()
    .statsFromRetailStoresAs("byFirstKey", first)
    .statsFromRetailStoresAs("bySecondKey", second)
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

Field statistic: `sumFloorSqmOfRetailStores()`, `sumFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `minFloorSqmOfRetailStores()`, `minFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `maxFloorSqmOfRetailStores()`, `maxFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `avgFloorSqmOfRetailStores()`, `avgFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `standardDeviationFloorSqmOfRetailStores()`, `standardDeviationFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationFloorSqmOfRetailStores()`, `squareRootOfPopulationStandardDeviationFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `sampleVarianceFloorSqmOfRetailStores()`, `sampleVarianceFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `samplePopulationVarianceFloorSqmOfRetailStores()`, `samplePopulationVarianceFloorSqmOfRetailStoresAs(alias, child)`.

Field statistic: `minCreateTimeOfRetailStores()`, `minCreateTimeOfRetailStoresAs(alias, child)`.

Field statistic: `maxCreateTimeOfRetailStores()`, `maxCreateTimeOfRetailStoresAs(alias, child)`.

Field statistic: `minUpdateTimeOfRetailStores()`, `minUpdateTimeOfRetailStoresAs(alias, child)`.

Field statistic: `maxUpdateTimeOfRetailStores()`, `maxUpdateTimeOfRetailStoresAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
