#include <iostream>
#include <memory>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#ifdef TEAQL_QUERY_PROVENANCE_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/query_keys.hpp>
#include <teaql/core/query_debug.hpp>
#endif

using namespace teaql;

static void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    std::optional<SelectQuery> normalized;
    std::optional<QueryRequestScope> expired_scope;
    String aggregation(global.memory_resource());
    String continuous(global.memory_resource());
    String id_set(global.memory_resource());
    {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        auto intent = QueryIntent::create(memory, "Load schools", "Render the dashboard").value();
        auto scope = QueryRequestScope::root(memory, "Private request header identity", intent);
        expired_scope.emplace(scope);
        SelectQuery query(std::allocator_arg, Allocator(memory), "School");
        query.with_request_scope(scope).project("id").page(9, 7).stream(3);
        auto copied = query.clone(memory);
        copied.clear_request_scope();
        require(query.request_scope() && !copied.request_scope(),
                "Clearing isolates sibling query wrappers");
        require(copied.purpose_text == "Render the dashboard", "Scope clearing retains purpose");
        auto before = global.allocation_stats().issued_objects;
        normalized.emplace(detail::canonical_aggregation_query(global.memory_resource(), query));
        aggregation =
            detail::aggregation_cache_key(global.memory_resource(), "cache", "query", query);
        continuous =
            detail::continuous_page_query_key(global.memory_resource(), query, "query", "actor");
        id_set = detail::id_set_query_key(global.memory_resource(), query, "query", "actor", {});
        require(
            global.allocation_stats().issued_objects == before,
            "Key-only normalization must not copy discarded managed request headers into Global");
        require(!normalized->request_scope() && query.request_scope(),
                "Normalize only the explicit destination");
        require(normalized->memory_resource() == global.memory_resource(),
                "Retained shape belongs to Global");
    }
    require(global.live_user_bytes() == 0,
            "Actual UserContext deletion releases every source block");
    bool rejected = false;
    try {
        (void)expired_scope->comment();
    } catch (const ReferenceError& error) {
        rejected = error.kind() == ReferenceError::Kind::Closed;
    }
    require(rejected, "An ordinary request-header borrow fails after actual source deletion");
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    require(debug_string(memory, *normalized).find("provenance: None") != String::npos,
            "Explicitly retained normalized shape survives source deletion");
    require(detail::aggregation_cache_key(memory, "cache", "query", *normalized) == aggregation,
            "Aggregation key survives source deletion without header retention");
    require(!continuous.empty() && !id_set.empty(),
            "Hashed key outputs belong to their explicit destination");
    std::cout << "Query provenance normalization, ownership and expiry passed\n";
}
