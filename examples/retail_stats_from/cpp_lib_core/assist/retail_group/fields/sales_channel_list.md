# Field Assist: retail_group.sales_channel_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalSalesChannelList()`; query view handle: `salesChannelListHandle()`.
- Reverse relation: `salesChannelList()` returns SmartList<SalesChannel>&; query `selectSalesChannelList()`, `selectSalesChannelListWith(SalesChannelRequest<P>)`, `withSalesChannelList(SalesChannelRequest<P>)`; expression `getSalesChannelList()`.

Presence: `haveSalesChannels()`, `haveNoSalesChannels()`. Matching: `withSalesChannelListMatching(child)`, `withoutSalesChannelListMatching(child)`.

Count: `countSalesChannels()`, `countSalesChannelsAs(alias)`, `countSalesChannelsWith(alias, child)`. Statistics/details: `statsFromSalesChannels(child)`, `statsFromSalesChannelsAs(alias, child)`, `groupBySalesChannelsWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromSalesChannels(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.salesChannelsMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.retailGroupsMinimal()
    .statsFromSalesChannelsAs("byFirstKey", first)
    .statsFromSalesChannelsAs("bySecondKey", second)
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

Field statistic: `sumDisplayOrderOfSalesChannels()`, `sumDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `minDisplayOrderOfSalesChannels()`, `minDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `maxDisplayOrderOfSalesChannels()`, `maxDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `avgDisplayOrderOfSalesChannels()`, `avgDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `standardDeviationDisplayOrderOfSalesChannels()`, `standardDeviationDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationDisplayOrderOfSalesChannels()`, `squareRootOfPopulationStandardDeviationDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `sampleVarianceDisplayOrderOfSalesChannels()`, `sampleVarianceDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `samplePopulationVarianceDisplayOrderOfSalesChannels()`, `samplePopulationVarianceDisplayOrderOfSalesChannelsAs(alias, child)`.

Field statistic: `sumProgressOfSalesChannels()`, `sumProgressOfSalesChannelsAs(alias, child)`.

Field statistic: `minProgressOfSalesChannels()`, `minProgressOfSalesChannelsAs(alias, child)`.

Field statistic: `maxProgressOfSalesChannels()`, `maxProgressOfSalesChannelsAs(alias, child)`.

Field statistic: `avgProgressOfSalesChannels()`, `avgProgressOfSalesChannelsAs(alias, child)`.

Field statistic: `standardDeviationProgressOfSalesChannels()`, `standardDeviationProgressOfSalesChannelsAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationProgressOfSalesChannels()`, `squareRootOfPopulationStandardDeviationProgressOfSalesChannelsAs(alias, child)`.

Field statistic: `sampleVarianceProgressOfSalesChannels()`, `sampleVarianceProgressOfSalesChannelsAs(alias, child)`.

Field statistic: `samplePopulationVarianceProgressOfSalesChannels()`, `samplePopulationVarianceProgressOfSalesChannelsAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
