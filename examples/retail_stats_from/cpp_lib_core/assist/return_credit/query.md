# return_credit: query

Fetch a specific `return_credit` using its generated query, then execute with the same UserContext that created it. Initialize the trusted runtime and schema first.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>

namespace retail_insight_service::assist_workflows::return_credit {
inline const ::teaql::SmartList<ReturnCredit>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.returnCreditsMinimal()
        .withIdIs(id)
        .comment("what: look up the requested return_credit ID")
        .purpose("why: show the caller the authorized return_credit");
    return require_value(request.executeForList(user_context).wait());
}
}
```

Read projected values before the owning UserContext closes. See [E reads](expression.md) and [List Page](list_page.md) for field access and paging.

## Model fields

[`id`](fields/id.md), [`sales_line`](fields/sales_line.md), [`refund_status`](fields/refund_status.md), [`credit_number`](fields/credit_number.md), [`credit_date`](fields/credit_date.md), [`returned_units`](fields/returned_units.md), [`refund_minor`](fields/refund_minor.md), [`recovered_cost_minor`](fields/recovered_cost_minor.md), [`create_time`](fields/create_time.md), [`update_time`](fields/update_time.md), [`version`](fields/version.md)

See the [model index](../../ASSIST.md) for relation selection, grouping, roll-ups, facets and Context ownership.
