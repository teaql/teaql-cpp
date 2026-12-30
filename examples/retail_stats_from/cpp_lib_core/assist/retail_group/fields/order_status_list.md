# Field Assist: retail_group.order_status_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalOrderStatusList()`; query view handle: `orderStatusListHandle()`.
- Reverse relation: `orderStatusList()` returns SmartList<OrderStatus>&; query `selectOrderStatusList()`, `selectOrderStatusListWith(OrderStatusRequest<P>)`, `withOrderStatusList(OrderStatusRequest<P>)`; expression `getOrderStatusList()`.

Presence: `haveOrderStatuses()`, `haveNoOrderStatuses()`. Matching: `withOrderStatusListMatching(child)`, `withoutOrderStatusListMatching(child)`.

Count: `countOrderStatuses()`, `countOrderStatusesAs(alias)`, `countOrderStatusesWith(alias, child)`. Statistics/details: `statsFromOrderStatuses(child)`, `statsFromOrderStatusesAs(alias, child)`, `groupByOrderStatusesWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromOrderStatuses(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.orderStatusesMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.retailGroupsMinimal()
    .statsFromOrderStatusesAs("byFirstKey", first)
    .statsFromOrderStatusesAs("bySecondKey", second)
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

Field statistic: `sumDisplayOrderOfOrderStatuses()`, `sumDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `minDisplayOrderOfOrderStatuses()`, `minDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `maxDisplayOrderOfOrderStatuses()`, `maxDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `avgDisplayOrderOfOrderStatuses()`, `avgDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `standardDeviationDisplayOrderOfOrderStatuses()`, `standardDeviationDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationDisplayOrderOfOrderStatuses()`, `squareRootOfPopulationStandardDeviationDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `sampleVarianceDisplayOrderOfOrderStatuses()`, `sampleVarianceDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `samplePopulationVarianceDisplayOrderOfOrderStatuses()`, `samplePopulationVarianceDisplayOrderOfOrderStatusesAs(alias, child)`.

Field statistic: `sumProgressOfOrderStatuses()`, `sumProgressOfOrderStatusesAs(alias, child)`.

Field statistic: `minProgressOfOrderStatuses()`, `minProgressOfOrderStatusesAs(alias, child)`.

Field statistic: `maxProgressOfOrderStatuses()`, `maxProgressOfOrderStatusesAs(alias, child)`.

Field statistic: `avgProgressOfOrderStatuses()`, `avgProgressOfOrderStatusesAs(alias, child)`.

Field statistic: `standardDeviationProgressOfOrderStatuses()`, `standardDeviationProgressOfOrderStatusesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationProgressOfOrderStatuses()`, `squareRootOfPopulationStandardDeviationProgressOfOrderStatusesAs(alias, child)`.

Field statistic: `sampleVarianceProgressOfOrderStatuses()`, `sampleVarianceProgressOfOrderStatusesAs(alias, child)`.

Field statistic: `samplePopulationVarianceProgressOfOrderStatuses()`, `samplePopulationVarianceProgressOfOrderStatusesAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
