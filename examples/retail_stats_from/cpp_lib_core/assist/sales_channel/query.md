# sales_channel: query

Fetch a specific `sales_channel` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::sales_channel {
inline const ::teaql::SmartList<SalesChannel>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.salesChannelsMinimal()
        .withIdIs(id)
        .comment("what: look up the requested sales_channel ID")
        .purpose("why: show the caller the authorized sales_channel");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`retail_group`](fields/retail_group.md), [`id`](fields/id.md), [`name`](fields/name.md), [`code`](fields/code.md), [`color`](fields/color.md), [`display_order`](fields/display_order.md), [`progress`](fields/progress.md), [`version`](fields/version.md), [`sales_order_list`](fields/sales_order_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
