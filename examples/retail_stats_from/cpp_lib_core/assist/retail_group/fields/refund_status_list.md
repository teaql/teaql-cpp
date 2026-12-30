# Field Assist: retail_group.refund_status_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalRefundStatusList()`; query view handle: `refundStatusListHandle()`.
- Reverse relation: `refundStatusList()` returns SmartList<RefundStatus>&; query `selectRefundStatusList()`, `selectRefundStatusListWith(RefundStatusRequest<P>)`, `withRefundStatusList(RefundStatusRequest<P>)`; expression `getRefundStatusList()`.

Presence: `haveRefundStatuses()`, `haveNoRefundStatuses()`. Matching: `withRefundStatusListMatching(child)`, `withoutRefundStatusListMatching(child)`.

Count: `countRefundStatuses()`, `countRefundStatusesAs(alias)`, `countRefundStatusesWith(alias, child)`. Statistics/details: `statsFromRefundStatuses(child)`, `statsFromRefundStatusesAs(alias, child)`, `groupByRefundStatusesWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromRefundStatuses(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.refundStatusesMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.retailGroupsMinimal()
    .statsFromRefundStatusesAs("byFirstKey", first)
    .statsFromRefundStatusesAs("bySecondKey", second)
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

Field statistic: `sumDisplayOrderOfRefundStatuses()`, `sumDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `minDisplayOrderOfRefundStatuses()`, `minDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `maxDisplayOrderOfRefundStatuses()`, `maxDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `avgDisplayOrderOfRefundStatuses()`, `avgDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `standardDeviationDisplayOrderOfRefundStatuses()`, `standardDeviationDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationDisplayOrderOfRefundStatuses()`, `squareRootOfPopulationStandardDeviationDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `sampleVarianceDisplayOrderOfRefundStatuses()`, `sampleVarianceDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `samplePopulationVarianceDisplayOrderOfRefundStatuses()`, `samplePopulationVarianceDisplayOrderOfRefundStatusesAs(alias, child)`.

Field statistic: `sumProgressOfRefundStatuses()`, `sumProgressOfRefundStatusesAs(alias, child)`.

Field statistic: `minProgressOfRefundStatuses()`, `minProgressOfRefundStatusesAs(alias, child)`.

Field statistic: `maxProgressOfRefundStatuses()`, `maxProgressOfRefundStatusesAs(alias, child)`.

Field statistic: `avgProgressOfRefundStatuses()`, `avgProgressOfRefundStatusesAs(alias, child)`.

Field statistic: `standardDeviationProgressOfRefundStatuses()`, `standardDeviationProgressOfRefundStatusesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationProgressOfRefundStatuses()`, `squareRootOfPopulationStandardDeviationProgressOfRefundStatusesAs(alias, child)`.

Field statistic: `sampleVarianceProgressOfRefundStatuses()`, `sampleVarianceProgressOfRefundStatusesAs(alias, child)`.

Field statistic: `samplePopulationVarianceProgressOfRefundStatuses()`, `samplePopulationVarianceProgressOfRefundStatusesAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
