#include <memory_resource>
#include <optional>
#include <type_traits>
import teaql_core;

static_assert(
    std::is_same_v<teaql::EntityJsonTraversalError, teaql::core::EntityJsonTraversalError>);

int main() {
    auto traversal =
        teaql::EntityJsonTraversal::for_strict_wire(std::pmr::null_memory_resource(), 1, 1);
    traversal.reject_dynamic_property_collision();
    return traversal.is_strict_wire() &&
                   traversal.failure() == teaql::EntityJsonTraversalError::DynamicPropertyCollision
               ? 0
               : 1;
}
