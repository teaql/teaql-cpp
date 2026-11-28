#include <cstdint>
#include <map>
#include <memory_resource>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import teaql_runtime;

int main() {
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& metadata = user_context->make<teaql::InMemoryMetadataStore>();
    teaql::EntityDescriptor descriptor(std::allocator_arg, teaql::Allocator(memory), "Order");
    descriptor.property("id", teaql::DataType::U64).id();
    descriptor.property("version", teaql::DataType::I64).version();
    descriptor.property("name", teaql::DataType::Text);
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    auto& root = user_context->make<teaql::EntityRuntimeState>();
    teaql::EntityKey key(std::allocator_arg,
                         teaql::Allocator(memory),
                         "Order",
                         teaql::Value(memory, std::uint64_t(7)));
    root.set_original_version(key, 1);
    root.set(key, "name", teaql::Value(memory, "Reviewed"));
    auto captured = user_context->make_ref<teaql::EntityChangeSet>(root.current_change_set(memory));
    teaql::Ref<const teaql::EntityChangeSet> frozen(captured.id());
    static_assert(std::is_const_v<std::remove_reference_t<decltype(user_context->get(frozen))>>);
    root.set(key, "name", teaql::Value(memory, "Later"));
    teaql::GraphNode node(std::allocator_arg, teaql::Allocator(memory), "Order");
    node.value("id", std::uint64_t(7)).value("version", std::int64_t(1));
    node.set_comment("Review the frozen ledger");
    auto plan = teaql::detail::ledger_policy_plan_from(
        *user_context, node, root, user_context->get(frozen));
    if (!plan || plan.value().operations.size() != 1) {
        return 1;
    }
    return plan.value().operations.front().changed_values.at("name").try_text() == "Reviewed" ? 0
                                                                                              : 2;
}
