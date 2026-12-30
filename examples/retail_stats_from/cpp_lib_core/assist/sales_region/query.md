# sales_region: query

Fetch a specific `sales_region` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::sales_region {
inline const ::teaql::SmartList<SalesRegion>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.salesRegionsMinimal()
        .withIdIs(id)
        .comment("what: look up the requested sales_region ID")
        .purpose("why: show the caller the authorized sales_region");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`retail_group`](fields/retail_group.md), [`region_code`](fields/region_code.md), [`name`](fields/name.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md), [`retail_store_list`](fields/retail_store_list.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
