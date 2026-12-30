# Field Assist: sales_order.sales_line_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalSalesLineList()`; query view handle: `salesLineListHandle()`.
- Reverse relation: `salesLineList()` returns SmartList<SalesLine>&; query `selectSalesLineList()`, `selectSalesLineListWith(SalesLineRequest<P>)`, `withSalesLineList(SalesLineRequest<P>)`; expression `getSalesLineList()`.

Presence: `haveSalesLines()`, `haveNoSalesLines()`. Matching: `withSalesLineListMatching(child)`, `withoutSalesLineListMatching(child)`.

Count: `countSalesLines()`, `countSalesLinesAs(alias)`, `countSalesLinesWith(alias, child)`. Statistics/details: `statsFromSalesLines(child)`, `statsFromSalesLinesAs(alias, child)`, `groupBySalesLinesWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromSalesLines(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.salesLinesMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.salesOrdersMinimal()
    .statsFromSalesLinesAs("byFirstKey", first)
    .statsFromSalesLinesAs("bySecondKey", second)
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

Field statistic: `sumQuantityOfSalesLines()`, `sumQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `minQuantityOfSalesLines()`, `minQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `maxQuantityOfSalesLines()`, `maxQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `avgQuantityOfSalesLines()`, `avgQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `standardDeviationQuantityOfSalesLines()`, `standardDeviationQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationQuantityOfSalesLines()`, `squareRootOfPopulationStandardDeviationQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `sampleVarianceQuantityOfSalesLines()`, `sampleVarianceQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `samplePopulationVarianceQuantityOfSalesLines()`, `samplePopulationVarianceQuantityOfSalesLinesAs(alias, child)`.

Field statistic: `sumUnitPriceMinorOfSalesLines()`, `sumUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `minUnitPriceMinorOfSalesLines()`, `minUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `maxUnitPriceMinorOfSalesLines()`, `maxUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `avgUnitPriceMinorOfSalesLines()`, `avgUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `standardDeviationUnitPriceMinorOfSalesLines()`, `standardDeviationUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationUnitPriceMinorOfSalesLines()`, `squareRootOfPopulationStandardDeviationUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `sampleVarianceUnitPriceMinorOfSalesLines()`, `sampleVarianceUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `samplePopulationVarianceUnitPriceMinorOfSalesLines()`, `samplePopulationVarianceUnitPriceMinorOfSalesLinesAs(alias, child)`.

Field statistic: `sumDiscountMinorOfSalesLines()`, `sumDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `minDiscountMinorOfSalesLines()`, `minDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `maxDiscountMinorOfSalesLines()`, `maxDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `avgDiscountMinorOfSalesLines()`, `avgDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `standardDeviationDiscountMinorOfSalesLines()`, `standardDeviationDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationDiscountMinorOfSalesLines()`, `squareRootOfPopulationStandardDeviationDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `sampleVarianceDiscountMinorOfSalesLines()`, `sampleVarianceDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `samplePopulationVarianceDiscountMinorOfSalesLines()`, `samplePopulationVarianceDiscountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `sumLineAmountMinorOfSalesLines()`, `sumLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `minLineAmountMinorOfSalesLines()`, `minLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `maxLineAmountMinorOfSalesLines()`, `maxLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `avgLineAmountMinorOfSalesLines()`, `avgLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `standardDeviationLineAmountMinorOfSalesLines()`, `standardDeviationLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationLineAmountMinorOfSalesLines()`, `squareRootOfPopulationStandardDeviationLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `sampleVarianceLineAmountMinorOfSalesLines()`, `sampleVarianceLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `samplePopulationVarianceLineAmountMinorOfSalesLines()`, `samplePopulationVarianceLineAmountMinorOfSalesLinesAs(alias, child)`.

Field statistic: `sumUnitCostMinorOfSalesLines()`, `sumUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `minUnitCostMinorOfSalesLines()`, `minUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `maxUnitCostMinorOfSalesLines()`, `maxUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `avgUnitCostMinorOfSalesLines()`, `avgUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `standardDeviationUnitCostMinorOfSalesLines()`, `standardDeviationUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationUnitCostMinorOfSalesLines()`, `squareRootOfPopulationStandardDeviationUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `sampleVarianceUnitCostMinorOfSalesLines()`, `sampleVarianceUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `samplePopulationVarianceUnitCostMinorOfSalesLines()`, `samplePopulationVarianceUnitCostMinorOfSalesLinesAs(alias, child)`.

Field statistic: `minCreateTimeOfSalesLines()`, `minCreateTimeOfSalesLinesAs(alias, child)`.

Field statistic: `maxCreateTimeOfSalesLines()`, `maxCreateTimeOfSalesLinesAs(alias, child)`.

Field statistic: `minUpdateTimeOfSalesLines()`, `minUpdateTimeOfSalesLinesAs(alias, child)`.

Field statistic: `maxUpdateTimeOfSalesLines()`, `maxUpdateTimeOfSalesLinesAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
