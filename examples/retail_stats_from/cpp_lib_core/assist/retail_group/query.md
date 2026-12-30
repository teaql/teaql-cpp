# retail_group: query

Fetch a specific `retail_group` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::retail_group {
inline const ::teaql::SmartList<RetailGroup>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.retailGroupsMinimal()
        .withIdIs(id)
        .comment("what: look up the requested retail_group ID")
        .purpose("why: show the caller the authorized retail_group");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`name`](fields/name.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`sales_region_list`](fields/sales_region_list.md), [`member_account_list`](fields/member_account_list.md), [`product_category_list`](fields/product_category_list.md), [`sales_channel_list`](fields/sales_channel_list.md), [`order_status_list`](fields/order_status_list.md), [`refund_status_list`](fields/refund_status_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
