#include <array>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
import teaql_core;

using namespace teaql;

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    Arena memory(4096, std::pmr::new_delete_resource());
    auto intent = QueryIntent::create(&memory, "Load schools", "Render the dashboard");
    auto root = QueryRequestScope::root(&memory, "School", intent.value());
    auto operation = QueryOperation::create(&memory, QueryOperationKind::Aggregate, "rollUpToKind");
    operation.with_relation("kind");
    auto group = root.derive_operation("Kind", operation);
    auto child = group.derive_child("Kind", "Group visible kinds");
    std::array scopes{root, child.value()};
    auto nodes = QueryRequestTraceNode::from_scopes(&memory, scopes);
    if (nodes.size() != 4 || nodes[2].method != "rollUpToKind" || nodes[3].parent_id != 2) {
        return 1;
    }
    SelectQuery original(std::allocator_arg, Allocator(&memory), "School");
    original.with_request_scope(root);
    auto copy = original.clone(&memory);
    copy.clear_request_scope();
    if (!original.request_scope() || copy.request_scope() ||
        !(original.request_scope()->root_request() == root)) {
        return 2;
    }
    return 0;
}
