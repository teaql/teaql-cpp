# return_credit: list_page

Load a page of `return_credit` rows in ID order with its total count. Initialize the trusted runtime and schema before querying.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace retail_insight_service::assist_workflows::return_credit {
inline const ::teaql::SmartList<ReturnCredit>& listPage(
    ::teaql::UserContext& user_context, std::string_view match, std::uint64_t offset, std::uint64_t size) {
    if (offset > 1000000 || size == 0 || size > 100) {
        throw std::invalid_argument("page exceeds the example application's allowed bounds");
    }
    auto Q = user_context.queries<query_factory>();
    auto request = Q.returnCreditsMinimal()
        .selectCreditNumber()
        .withCreditNumberContaining(match)
        .orderByIdAsc()
        .comment("what: load a stable page of return_credit rows")
        .purpose("why: display the rows and matching total in the list");
    return require_value(request.executeForPage(user_context, offset, size).wait());
}
}
```

Use `page.len()` for the number of returned rows and `page.total_count.value()` for the number of matches before offset and size are applied. An out-of-range offset can return zero rows with a nonzero total. For a nonempty page, read the selected `credit_number` with `E::returnCredit(page[0]).getCreditNumber().eval()`. Rows and total use the same filter.

The example applies application page bounds. Consume the returned list before its UserContext closes.
