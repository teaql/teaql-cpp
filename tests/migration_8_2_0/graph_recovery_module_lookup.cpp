#include <cstdint>
#include <map>
#include <memory_resource>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
import teaql_runtime;

int main() {
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& state = user_context->make<teaql::EntityRuntimeState>();
    teaql::EntityKey key(std::allocator_arg,
                         teaql::Allocator(memory),
                         "Order",
                         teaql::Value(memory, std::uint64_t(7)));
    state.mark_as_recover(key);
    teaql::GraphNode node(std::allocator_arg, teaql::Allocator(memory), "Order");
    node.recover().value("id", std::uint64_t(7)).value("version", std::int64_t(-6));
    if (node.operation != teaql::GraphOperation::Recover || !state.is_marked_as_recover(key) ||
        state.recovered_keys().size() != 1) {
        return 1;
    }
    state.mark_as_delete(key);
    return state.recovered_keys().empty() ? 0 : 2;
}
