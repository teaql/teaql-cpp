# member_account: query

Fetch a specific `member_account` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::member_account {
inline const ::teaql::SmartList<MemberAccount>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.memberAccountsMinimal()
        .withIdIs(id)
        .comment("what: look up the requested member_account ID")
        .purpose("why: show the caller the authorized member_account");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`retail_group`](fields/retail_group.md), [`member_code`](fields/member_code.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`sales_order_list`](fields/sales_order_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
