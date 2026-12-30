# retail_store: query

Fetch a specific `retail_store` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::retail_store {
inline const ::teaql::SmartList<RetailStore>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.retailStoresMinimal()
        .withIdIs(id)
        .comment("what: look up the requested retail_store ID")
        .purpose("why: show the caller the authorized retail_store");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`sales_region`](fields/sales_region.md), [`store_code`](fields/store_code.md), [`name`](fields/name.md), [`floor_sqm`](fields/floor_sqm.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`sales_order_list`](fields/sales_order_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
