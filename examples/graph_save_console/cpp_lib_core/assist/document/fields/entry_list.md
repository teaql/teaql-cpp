# Field Assist: document.entry_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalEntryList()`; query view handle: `entryListHandle()`.
- Reverse relation: `entryList()` returns SmartList<Entry>&; query `selectEntryList()`, `selectEntryListWith(EntryRequest<P>)`, `withEntryList(EntryRequest<P>)`; expression `getEntryList()`.

Presence: `haveEntries()`, `haveNoEntries()`. Matching: `withEntryListMatching(child)`, `withoutEntryListMatching(child)`.

Count: `countEntries()`, `countEntriesAs(alias)`, `countEntriesWith(alias, child)`. Statistics/details: `statsFromEntries(child)`, `statsFromEntriesAs(alias, child)`, `groupByEntriesWithDetails(child)`.

Field statistic: `sumQuantityOfEntries()`, `sumQuantityOfEntriesAs(alias, child)`.

Field statistic: `minQuantityOfEntries()`, `minQuantityOfEntriesAs(alias, child)`.

Field statistic: `maxQuantityOfEntries()`, `maxQuantityOfEntriesAs(alias, child)`.

Field statistic: `avgQuantityOfEntries()`, `avgQuantityOfEntriesAs(alias, child)`.

Field statistic: `standardDeviationQuantityOfEntries()`, `standardDeviationQuantityOfEntriesAs(alias, child)`.

Field statistic: `squareRootOfPopulationStandardDeviationQuantityOfEntries()`, `squareRootOfPopulationStandardDeviationQuantityOfEntriesAs(alias, child)`.

Field statistic: `sampleVarianceQuantityOfEntries()`, `sampleVarianceQuantityOfEntriesAs(alias, child)`.

Field statistic: `samplePopulationVarianceQuantityOfEntries()`, `samplePopulationVarianceQuantityOfEntriesAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
