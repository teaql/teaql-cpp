# sales_line: query

Fetch a specific `sales_line` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::sales_line {
inline const ::teaql::SmartList<SalesLine>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.salesLinesMinimal()
        .withIdIs(id)
        .comment("what: look up the requested sales_line ID")
        .purpose("why: show the caller the authorized sales_line");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`sales_order`](fields/sales_order.md), [`stock_item`](fields/stock_item.md), [`quantity`](fields/quantity.md), [`unit_price_minor`](fields/unit_price_minor.md), [`discount_minor`](fields/discount_minor.md), [`line_amount_minor`](fields/line_amount_minor.md), [`unit_cost_minor`](fields/unit_cost_minor.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`return_credit_list`](fields/return_credit_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
