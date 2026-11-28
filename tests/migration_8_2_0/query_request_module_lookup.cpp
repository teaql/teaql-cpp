#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
import teaql_sql;

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    teaql::Arena arena(4096, std::pmr::new_delete_resource());
    auto& body = arena.make<teaql::SelectQuery>("School");
    body.comment("Load schools").purpose("Verify imported request ownership");
    auto request = teaql::QueryRequest::from_query(&arena, body);
    auto other = teaql::QueryRequest::from_query(&arena, body);
    auto denied = request.value().with_query(other.value().query);
    if (denied || denied.error().to_string(&arena) != teaql::QueryScopeOwnerMismatch::message) {
        throw std::runtime_error("The imported request ownership contract is missing");
    }
    auto child = request.value().derive(arena.make<teaql::SelectQuery>("Kind"), "kind");
    teaql::SqlBindings bindings(&arena);
    bindings.capture_query_scope(request.value().query);
    bindings.capture_query_scope(child.value().query);
    auto context = bindings.log_context(&arena, teaql::DatabaseKind::Sqlite);
    if (!context.request_tree || context.request_tree->size() != 4 ||
        context.plan_template(&arena).request_tree) {
        throw std::runtime_error("The imported SQL request provenance contract is missing");
    }
}
