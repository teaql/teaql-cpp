# Field Assist: refund_status.return_credit_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalReturnCreditList()`; query view handle: `returnCreditListHandle()`.
- Reverse relation: `returnCreditList()` returns SmartList<ReturnCredit>&; query `selectReturnCreditList()`, `selectReturnCreditListWith(ReturnCreditRequest<P>)`, `withReturnCreditList(ReturnCreditRequest<P>)`; expression `getReturnCreditList()`.

Presence: `haveReturnCredits()`, `haveNoReturnCredits()`. Matching: `withReturnCreditListMatching(child)`, `withoutReturnCreditListMatching(child)`.

Count: `countReturnCredits()`, `countReturnCreditsAs(alias)`, `countReturnCreditsWith(alias, child)`. Statistics/details: `statsFromReturnCredits(child)`, `statsFromReturnCreditsAs(alias, child)`, `groupByReturnCreditsWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromReturnCredits(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.returnCreditsMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.refundStatusesMinimal()
    .statsFromReturnCreditsAs("byFirstKey", first)
    .statsFromReturnCreditsAs("bySecondKey", second)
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

Field statistic: `minCreditDateOfReturnCredits()`, `minCreditDateOfReturnCreditsAs(alias, child)`.

Field statistic: `maxCreditDateOfReturnCredits()`, `maxCreditDateOfReturnCreditsAs(alias, child)`.

Field statistic: `sumReturnedUnitsOfReturnCredits()`, `sumReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `minReturnedUnitsOfReturnCredits()`, `minReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `maxReturnedUnitsOfReturnCredits()`, `maxReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `avgReturnedUnitsOfReturnCredits()`, `avgReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `standardDeviationReturnedUnitsOfReturnCredits()`, `standardDeviationReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationReturnedUnitsOfReturnCredits()`, `squareRootOfPopulationStandardDeviationReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `sampleVarianceReturnedUnitsOfReturnCredits()`, `sampleVarianceReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `samplePopulationVarianceReturnedUnitsOfReturnCredits()`, `samplePopulationVarianceReturnedUnitsOfReturnCreditsAs(alias, child)`.

Field statistic: `sumRefundMinorOfReturnCredits()`, `sumRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `minRefundMinorOfReturnCredits()`, `minRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `maxRefundMinorOfReturnCredits()`, `maxRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `avgRefundMinorOfReturnCredits()`, `avgRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `standardDeviationRefundMinorOfReturnCredits()`, `standardDeviationRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationRefundMinorOfReturnCredits()`, `squareRootOfPopulationStandardDeviationRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `sampleVarianceRefundMinorOfReturnCredits()`, `sampleVarianceRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `samplePopulationVarianceRefundMinorOfReturnCredits()`, `samplePopulationVarianceRefundMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `sumRecoveredCostMinorOfReturnCredits()`, `sumRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `minRecoveredCostMinorOfReturnCredits()`, `minRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `maxRecoveredCostMinorOfReturnCredits()`, `maxRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `avgRecoveredCostMinorOfReturnCredits()`, `avgRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `standardDeviationRecoveredCostMinorOfReturnCredits()`, `standardDeviationRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationRecoveredCostMinorOfReturnCredits()`, `squareRootOfPopulationStandardDeviationRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `sampleVarianceRecoveredCostMinorOfReturnCredits()`, `sampleVarianceRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `samplePopulationVarianceRecoveredCostMinorOfReturnCredits()`, `samplePopulationVarianceRecoveredCostMinorOfReturnCreditsAs(alias, child)`.

Field statistic: `minCreateTimeOfReturnCredits()`, `minCreateTimeOfReturnCreditsAs(alias, child)`.

Field statistic: `maxCreateTimeOfReturnCredits()`, `maxCreateTimeOfReturnCreditsAs(alias, child)`.

Field statistic: `minUpdateTimeOfReturnCredits()`, `minUpdateTimeOfReturnCreditsAs(alias, child)`.

Field statistic: `maxUpdateTimeOfReturnCredits()`, `maxUpdateTimeOfReturnCreditsAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
