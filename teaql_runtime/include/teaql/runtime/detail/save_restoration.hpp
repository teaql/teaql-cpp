#pragma once
#include <teaql/runtime/entity_save.hpp>

namespace teaql::detail {
bool same_restoration_value(const Value&, const Value&);
bool same_restoration_property(DataType, const Value&, const Value&);
RuntimeHookResult
prepare_restored_changes(const UserContext&, const EntityRuntimeState&, GraphNode&);
bool graph_is_unchanged(const GraphNode&) noexcept;

// Owns only staged automatic intent. Business edits and dynamic changes are
// never rolled back by this guard, and borrowed Context lifetimes do not grow.
class ContextUndo {
public:
    using allocator_type = Allocator;
    ContextUndo(std::allocator_arg_t,
                Allocator,
                const UserContext&,
                const EntityRuntimeState&,
                const GraphNode&);
    ContextUndo(const ContextUndo&) = delete;
    ContextUndo& operator=(const ContextUndo&) = delete;
    ~ContextUndo();

    void accept() noexcept;
    void rollback();

private:
    struct Entry {
        using allocator_type = Allocator;
        EntityKey key;
        String field;
        std::optional<Value> before;

        Entry(std::allocator_arg_t,
              Allocator,
              const EntityKey&,
              std::string_view,
              const std::optional<Value>&);
        Entry(std::allocator_arg_t, Allocator, const Entry&);
        Entry(std::allocator_arg_t, Allocator, Entry&&);
        Entry(Entry&&) noexcept = default;
        Entry(const Entry&) = delete;

        Memory memory_resource() const noexcept {
            return field.get_allocator().resource();
        }
    };

    EntityRuntimeState root_;
    Vector<Entry> fields_;
    bool armed_ = true;
};
}
