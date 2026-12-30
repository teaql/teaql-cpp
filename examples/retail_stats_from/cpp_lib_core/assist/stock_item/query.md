# stock_item: query

Fetch a specific `stock_item` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::stock_item {
inline const ::teaql::SmartList<StockItem>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.stockItemsMinimal()
        .withIdIs(id)
        .comment("what: look up the requested stock_item ID")
        .purpose("why: show the caller the authorized stock_item");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`product_category`](fields/product_category.md), [`sku_code`](fields/sku_code.md), [`name`](fields/name.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`sales_line_list`](fields/sales_line_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
