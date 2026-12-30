# Field Assist: retail_group.member_account_list

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model relation evaluation: `evalMemberAccountList()`; query view handle: `memberAccountListHandle()`.
- Reverse relation: `memberAccountList()` returns SmartList<MemberAccount>&; query `selectMemberAccountList()`, `selectMemberAccountListWith(MemberAccountRequest<P>)`, `withMemberAccountList(MemberAccountRequest<P>)`; expression `getMemberAccountList()`.

Presence: `haveMemberAccounts()`, `haveNoMemberAccounts()`. Matching: `withMemberAccountListMatching(child)`, `withoutMemberAccountListMatching(child)`.

Count: `countMemberAccounts()`, `countMemberAccountsAs(alias)`, `countMemberAccountsWith(alias, child)`. Statistics/details: `statsFromMemberAccounts(child)`, `statsFromMemberAccountsAs(alias, child)`, `groupByMemberAccountsWithDetails(child)`.

### Independent breakdowns on one parent query

`statsFromMemberAccounts(child)` uses the default alias `refinements`. For multiple dimensions,
build `first` and `second` as separate unpurposed requests from `Q.memberAccountsMinimal()`
in the same UserContext. Give each its own filters, generated group-by method
and measures such as `countAs("rows")`. Use distinct aliases on the parent.

```cpp
auto request = Q.retailGroupsMinimal()
    .statsFromMemberAccountsAs("byFirstKey", first)
    .statsFromMemberAccountsAs("bySecondKey", second)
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

Field statistic: `minCreateTimeOfMemberAccounts()`, `minCreateTimeOfMemberAccountsAs(alias, child)`.

Field statistic: `maxCreateTimeOfMemberAccounts()`, `maxCreateTimeOfMemberAccountsAs(alias, child)`.

Field statistic: `minUpdateTimeOfMemberAccounts()`, `minUpdateTimeOfMemberAccountsAs(alias, child)`.

Field statistic: `maxUpdateTimeOfMemberAccounts()`, `maxUpdateTimeOfMemberAccountsAs(alias, child)`.

[Model/action index](../../../ASSIST.md)
