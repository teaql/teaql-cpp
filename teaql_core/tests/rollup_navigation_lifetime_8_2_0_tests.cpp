#include <iostream>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string_view>
#ifdef TEAQL_NAVIGATION_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/core/request_debug.hpp>
#endif

using namespace teaql;

static void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    std::optional<Expr> retained;
    std::optional<QueryRequestScope> expired;
    {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        auto intent =
            QueryIntent::create(
                memory,
                "A source request with independently owned header storage",
                "A long business purpose retained only through an explicit destination copy")
                .value();
        auto scope = QueryRequestScope::root(memory, "Kind", intent);
        expired.emplace(scope);
        EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "Kind");
        descriptor.property("id", DataType::I64).id();
        descriptor.property("label", DataType::Text, "A long quoted physical label column");
        SelectQuery parent(std::allocator_arg, Allocator(memory), "Kind");
        parent.with_request_scope(scope).filter(
            Expr::eq(memory, "label", "An allocated membership value"));
        retained.emplace(request::rollup_navigation_membership(
            global.memory_resource(), "kind", "kind_id", descriptor, parent));
        check(
            retained->memory_resource() == global.memory_resource() &&
                retained->subquery_data->entity.memory_resource() == global.memory_resource() &&
                retained->subquery_data->query.memory_resource() == global.memory_resource() &&
                *retained->subquery_data->query.request_scope() == scope,
            "Explicit destination membership copies metadata, query and logical request identity");
    }
    check(global.live_user_bytes() == 0, "Actual source UserContext deletion releases every block");
    bool rejected = false;
    try {
        (void)expired->comment();
    } catch (const ReferenceError& error) {
        rejected = error.kind() == ReferenceError::Kind::Closed;
    }
    check(rejected, "Ordinary header borrows do not extend the source Context");
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    check(retained->subquery_data->query.request_scope()->comment().starts_with("A source request"),
          "The explicit Global copy survives actual source deletion");
    SelectQuery query(std::allocator_arg, Allocator(memory), "School");
    query.filter(*retained);
    auto copied = query.clone(memory);
    check(request::clear_rollup_navigation(query, "kind", "id").is_ok() && !query.predicate &&
              copied.predicate,
          "Clearing isolates copied bodies across explicit Global-to-User composition");
    check(debug_string(memory, copied).find("navigation_origin: Some(\"kind\")") != String::npos,
          "The independent copy retains authentic navigation origin");
    std::cout << "Navigation destination ownership, expiry and sibling isolation passed\n";
}
