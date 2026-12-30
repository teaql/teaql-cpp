# sales_order: query

Fetch a specific `sales_order` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::sales_order {
inline const ::teaql::SmartList<SalesOrder>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.salesOrdersMinimal()
        .withIdIs(id)
        .comment("what: look up the requested sales_order ID")
        .purpose("why: show the caller the authorized sales_order");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`retail_store`](fields/retail_store.md), [`member_account`](fields/member_account.md), [`sales_channel`](fields/sales_channel.md), [`order_status`](fields/order_status.md), [`order_number`](fields/order_number.md), [`business_date`](fields/business_date.md), [`currency_code`](fields/currency_code.md), [`total_minor`](fields/total_minor.md), [`cost_minor`](fields/cost_minor.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`sales_line_list`](fields/sales_line_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
