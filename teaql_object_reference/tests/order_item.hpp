#pragma once
#include <teaql/object_reference/json.hpp>
#include <teaql/runtime.hpp>
#include <teaql/runtime/generated_entity_json.hpp>
#include <teaql/runtime/detail/read_hydration.hpp>

// Native KSML fixture for the interop process. The ordinary and protected
// bindings hydrate and serialize the very same TeaQL entity.
namespace object_reference_test {
using namespace teaql;

struct OrderItem : EntityDefaults<OrderItem> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = "OrderItem";
    CompactRow row;
    EntityRuntimeState state;

    OrderItem(std::allocator_arg_t, Allocator a, CompactRow value)
        : row(std::allocator_arg, a, std::move(value)), state(std::allocator_arg, a) {}

    OrderItem(std::allocator_arg_t, Allocator a, const OrderItem& other)
        : row(std::allocator_arg, a, other.row), state(std::allocator_arg, a, other.state) {}

    OrderItem(std::allocator_arg_t, Allocator a, OrderItem&& other)
        : OrderItem(detail::move_to(a.resource(), std::move(other))) {}

    OrderItem(const OrderItem&) = delete;
    OrderItem(OrderItem&&) noexcept = default;

    Memory memory_resource() const {
        return row.memory_resource();
    }

    static EntityDescriptor entity_descriptor(Memory r) {
        EntityDescriptor d(std::allocator_arg, Allocator(r), ENTITY_NAME);
        d.property("id", DataType::U64).id();
        d.property("version", DataType::I64).version();
        d.property("quantity", DataType::I64).integer32();
        return d;
    }

    static Result<std::optional<FieldLayout>, EntityError> field_layout(Memory r) {
        Vector<FieldLayout::Index> indexes(r);
        Vector<FieldLayout::Mapping> mappings(r);
        Vector<std::string_view> names(r), relations(r);
        for (std::string_view name : {"id", "version", "quantity"}) {
            indexes.emplace_back(name, indexes.size());
            mappings.emplace_back(name, name, name);
            names.emplace_back(name);
        }
        auto layout = FieldLayout::from_generated(
            r, ENTITY_NAME, "order_item_v1", indexes, mappings, relations, names);
        return Result<std::optional<FieldLayout>, EntityError>::ok(
            r, std::optional<FieldLayout>(std::in_place, std::move(layout).value()));
    }

    static Result<OrderItem, EntityError> from_compact_row(Memory r, CompactRow value) {
        return Result<OrderItem, EntityError>::ok(
            r, OrderItem(std::allocator_arg, Allocator(r), std::move(value)));
    }

    Value id_value() const {
        auto value = row.get("id");
        return value ? Value(memory_resource(), *value) : Value(memory_resource());
    }

    bool is_field_loaded(std::string_view name) const {
        return row.contains_key(name);
    }

    MutationValues into_values() && {
        MutationValues out(memory_resource());
        out.fields = row.into_map(memory_resource());
        return out;
    }

    void on_loaded(AnyRef input) {
        if (auto graph = input.get<EntityRuntimeState>()) {
            state = EntityRuntimeState(std::allocator_arg, Allocator(memory_resource()), *graph);
            state.set_original_compact_row(ENTITY_NAME, row);
        }
    }

    std::optional<Record> borrowed_json_values(Memory r, EntityJsonTraversal& traversal) const {
        GeneratedEntityJson projection(
            r, traversal, ENTITY_NAME, this, state, id_value().try_u64().value_or(0));
        for (std::string_view field : {"id", "version", "quantity"}) {
            auto value = row.get(field);
            projection.field(
                field,
                [&] {
                    return Value(r, *value);
                },
                value != nullptr,
                field == "id");
        }
        return projection.finish_values(nullptr);
    }
};

inline void install(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto& module = user_context.make<RuntimeModule>();
    module.entity<OrderItem>();
    using namespace entity_json;
    Vector<Field> fields(r);
    for (auto [name, type] : {std::pair("id", Kind::Type::Id),
                              std::pair("version", Kind::Type::Version),
                              std::pair("quantity", Kind::Type::Integer)}) {
        fields.emplace_back(name, name, Kind(r, type));
    }
    Vector<Definition> definitions(r);
    definitions.emplace_back("OrderItem", fields, "order_item");
    auto model = Model::create(r, definitions);
    module.entity_json_model(model.value()).apply_to(user_context);
}
}
