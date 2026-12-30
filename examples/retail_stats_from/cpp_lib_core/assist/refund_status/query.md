# refund_status: query

Fetch a specific `refund_status` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::refund_status {
inline const ::teaql::SmartList<RefundStatus>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.refundStatusesMinimal()
        .withIdIs(id)
        .comment("what: look up the requested refund_status ID")
        .purpose("why: show the caller the authorized refund_status");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`retail_group`](fields/retail_group.md), [`id`](fields/id.md), [`name`](fields/name.md), [`code`](fields/code.md), [`color`](fields/color.md), [`display_order`](fields/display_order.md), [`progress`](fields/progress.md), [`version`](fields/version.md), [`return_credit_list`](fields/return_credit_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
