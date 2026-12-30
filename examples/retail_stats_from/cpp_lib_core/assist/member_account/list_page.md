# member_account: list_page

Load a page of `member_account` rows in ID order with its total count. Initialize the trusted runtime and schema before querying.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace retail_insight_service::assist_workflows::member_account {
inline const ::teaql::SmartList<MemberAccount>& listPage(
    ::teaql::UserContext& user_context, std::string_view match, std::uint64_t offset, std::uint64_t size) {
    if (offset > 1000000 || size == 0 || size > 100) {
        throw std::invalid_argument("page exceeds the example application's allowed bounds");
    }
    auto Q = user_context.queries<query_factory>();
    auto request = Q.memberAccountsMinimal()
        .selectMemberCode()
        .withMemberCodeContaining(match)
        .orderByIdAsc()
        .comment("what: load a stable page of member_account rows")
        .purpose("why: display the rows and matching total in the list");
    return require_value(request.executeForPage(user_context, offset, size).wait());
}
}
```

Use `page.len()` for the number of returned rows and `page.total_count.value()` for the number of matches before offset and size are applied. An out-of-range offset can return zero rows with a nonzero total. For a nonempty page, read the selected `member_code` with `E::memberAccount(page[0]).getMemberCode().eval()`. Rows and total use the same filter.

The example applies application page bounds. Consume the returned list before its UserContext closes.
