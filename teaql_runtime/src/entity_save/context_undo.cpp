#include <teaql/runtime/detail/save_restoration.hpp>
#include <teaql/runtime/detail/checker_intent.hpp>

namespace teaql::detail {
ContextUndo::Entry::Entry(std::allocator_arg_t,
                          Allocator allocator,
                          const EntityKey& key,
                          std::string_view field,
                          const std::optional<Value>& before)
    : key(std::allocator_arg, allocator, key), field(field, allocator.resource()),
      before(clone_in(allocator.resource(), before)) {}

ContextUndo::Entry::Entry(std::allocator_arg_t, Allocator allocator, const Entry& other)
    : Entry(std::allocator_arg, allocator, other.key, other.field, other.before) {}

ContextUndo::Entry::Entry(std::allocator_arg_t, Allocator allocator, Entry&& other)
    : Entry(move_to(allocator.resource(), std::move(other))) {}

namespace {
void collect_keys(const GraphNode& node, EntityRuntimeState::Keys& keys) {
    if (const auto* id = node.id()) {
        keys.emplace(node.entity, *id);
    }
    for (const auto& [relation, children] : node.relations) {
        for (const auto& child : children) {
            collect_keys(child, keys);
        }
    }
}
}

ContextUndo::ContextUndo(std::allocator_arg_t,
                         Allocator allocator,
                         const UserContext& user_context,
                         const EntityRuntimeState& root,
                         const GraphNode& node)
    : root_(std::allocator_arg, Allocator(root.memory_resource()), root),
      fields_(allocator.resource()) {
    auto resource = allocator.resource();
    auto changes = root.current_change_set();
    EntityRuntimeState::Keys keys(resource);
    for (const auto& [key, values] : changes.changes()) {
        keys.emplace(key);
    }
    if (const auto* dynamic = changes.dynamic_changes()) {
        for (const auto& [key, values] : *dynamic) {
            keys.emplace(key);
        }
    }
    collect_keys(node, keys);
    for (const auto& key : keys) {
        auto fields = ContextCheckerAccess::automatic_fields(user_context, key.entity);
        for (const auto& field : fields) {
            fields_.emplace_back(key, field, root.get(key, field));
        }
    }
}

ContextUndo::~ContextUndo() {
    rollback();
}

void ContextUndo::accept() noexcept {
    armed_ = false;
}

void ContextUndo::rollback() {
    if (!armed_) {
        return;
    }
    armed_ = false;
    // Closing the owner invalidates every borrow; it need not allocate new
    // mutation records while reclaiming this in-memory staging state.
    if (resource_arena(root_.memory_resource()).closing()) {
        return;
    }
    for (const auto& entry : fields_) {
        if (entry.before) {
            root_.set(entry.key, entry.field, *entry.before);
            continue;
        }
        EntityRuntimeAccess::discard_restored_field(root_, entry.key, entry.field);
    }
}
}
