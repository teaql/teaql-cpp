# Field Assist: member_account.sales_order_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalSalesOrderList()`; query view handle: `salesOrderListHandle()`.
- Reverse relation: `salesOrderList()` returns SmartList<SalesOrder>&; query `selectSalesOrderList()`, `selectSalesOrderListWith(SalesOrderRequest<P>)`, `withSalesOrderList(SalesOrderRequest<P>)`; expression `getSalesOrderList()`.

Presence: `haveSalesOrders()`, `haveNoSalesOrders()`. Matching: `withSalesOrderListMatching(child)`, `withoutSalesOrderListMatching(child)`.

Count: `countSalesOrders()`, `countSalesOrdersAs(alias)`, `countSalesOrdersWith(alias, child)`. Statistics/details: `statsFromSalesOrders(child)`, `statsFromSalesOrdersAs(alias, child)`, `groupBySalesOrdersWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromSalesOrders(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.salesOrdersMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.memberAccountsMinimal()
    .statsFromSalesOrdersAs("byFirstKey", first)
    .statsFromSalesOrdersAs("bySecondKey", second)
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

Field statistic: `minBusinessDateOfSalesOrders()`, `minBusinessDateOfSalesOrdersAs(alias, child)`.

Field statistic: `maxBusinessDateOfSalesOrders()`, `maxBusinessDateOfSalesOrdersAs(alias, child)`.

Field statistic: `sumTotalMinorOfSalesOrders()`, `sumTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `minTotalMinorOfSalesOrders()`, `minTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `maxTotalMinorOfSalesOrders()`, `maxTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `avgTotalMinorOfSalesOrders()`, `avgTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `standardDeviationTotalMinorOfSalesOrders()`, `standardDeviationTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationTotalMinorOfSalesOrders()`, `squareRootOfPopulationStandardDeviationTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `sampleVarianceTotalMinorOfSalesOrders()`, `sampleVarianceTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `samplePopulationVarianceTotalMinorOfSalesOrders()`, `samplePopulationVarianceTotalMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `sumCostMinorOfSalesOrders()`, `sumCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `minCostMinorOfSalesOrders()`, `minCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `maxCostMinorOfSalesOrders()`, `maxCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `avgCostMinorOfSalesOrders()`, `avgCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `standardDeviationCostMinorOfSalesOrders()`, `standardDeviationCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationCostMinorOfSalesOrders()`, `squareRootOfPopulationStandardDeviationCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `sampleVarianceCostMinorOfSalesOrders()`, `sampleVarianceCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `samplePopulationVarianceCostMinorOfSalesOrders()`, `samplePopulationVarianceCostMinorOfSalesOrdersAs(alias, child)`.

Field statistic: `minCreateTimeOfSalesOrders()`, `minCreateTimeOfSalesOrdersAs(alias, child)`.

Field statistic: `maxCreateTimeOfSalesOrders()`, `maxCreateTimeOfSalesOrdersAs(alias, child)`.

Field statistic: `minUpdateTimeOfSalesOrders()`, `minUpdateTimeOfSalesOrdersAs(alias, child)`.

Field statistic: `maxUpdateTimeOfSalesOrders()`, `maxUpdateTimeOfSalesOrdersAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
