# product_category: query

Fetch a specific `product_category` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::product_category {
inline const ::teaql::SmartList<ProductCategory>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.productCategoriesMinimal()
        .withIdIs(id)
        .comment("what: look up the requested product_category ID")
        .purpose("why: show the caller the authorized product_category");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`retail_group`](fields/retail_group.md), [`name`](fields/name.md), [`category_code`](fields/category_code.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`stock_item_list`](fields/stock_item_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
