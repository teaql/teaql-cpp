#include <cstdint>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
import teaql_runtime;

using namespace teaql;

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    PurposedSelectQuery* retained = nullptr;
    {
        auto memory = user_context->memory_resource();
        SelectQuery query(std::allocator_arg, Allocator(memory), "Order");
        query.comment("Load orders").count("total").sum("amount", "sum").page(1, 2);
        PurposedSelectQuery authorized(
            std::allocator_arg, Allocator(memory), query, "Render bounded orders");
        request::QueryOptions options(std::allocator_arg, Allocator(memory));
        options.page_count_operation.emplace(
            QueryOperation::create(memory, QueryOperationKind::NamedCount, "countAs"));
        options.page_count_operation->with_alias("total");
        auto split = authorized.take_requested_list_count(options);
        if (!split || split->first != "total" || authorized.as_query().aggregates.size() != 1 ||
            split->second.as_query().slice || split->second.as_query().aggregates.size() != 1 ||
            split->second.as_query().request_scope()->parent_request() == nullptr ||
            *split->second.as_query().request_scope()->parent_request() !=
                *authorized.as_query().request_scope()) {
            return 1;
        }
        retained = &global.make<PurposedSelectQuery>(split->second);
    }
    user_context->close();
    return retained->as_query().request_scope()->operation()->method() == "countAs" ? 0 : 2;
}
