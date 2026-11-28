#pragma once
#include <teaql/runtime.hpp>
#include <teaql/runtime/entity_json_context.hpp>
#include <teaql/runtime/generated_entity_json.hpp>
#include <teaql/runtime/detail/read_hydration.hpp>

namespace model_json_fixture {
using namespace teaql;
using Type = entity_json::Kind::Type;
template <bool Root>
struct Row;
using Root = Row<true>;
using Probe = Row<false>;

inline EntityDescriptor descriptor(Memory r, bool root) {
    EntityDescriptor value(std::allocator_arg, Allocator(r), root ? "WireRoot" : "WireProbe");
    value.property("id", DataType::U64).id();
    value.property("version", DataType::I64).version();
    if (root) {
        value.property("display_name", DataType::Text);
        auto& one = value.relation("single_probe", "WireProbe");
        one.local_key = "id";
        one.foreign_key = "root_record_id";
        auto& many = value.relation("probe_list", "WireProbe");
        many.local_key = "id";
        many.foreign_key = "root_record_id";
        many.many = true;
    } else {
        value.property("reference_code", DataType::Text);
        value.property("count", DataType::I64).integer32().not_null();
        value.property("long_value", DataType::I64).not_null();
        value.property("amount", DataType::Decimal).not_null();
        value.property("flag", DataType::Bool).not_null();
        value.property("ratio", DataType::F64).not_null();
        value.property("weight", DataType::F64).not_null();
        value.property("day", DataType::Date).not_null();
        value.property("clock", DataType::Text).not_null();
        value.property("at", DataType::Timestamp).not_null();
        value.property("raw", DataType::Json).not_null();
        value.property("root_record_id", DataType::U64, "root_record");
        auto& forward = value.relation("root_record", "WireRoot");
        forward.local_key = "root_record_id";
        forward.foreign_key = "id";
    }
    return value;
}

inline Vector<entity_json::Definition> definitions(Memory r) {
    using namespace entity_json;
    Vector<Definition> output(r);
    Vector<Field> root(r);
    root.emplace_back("id", "id", Kind(r, Type::Id));
    root.emplace_back("version", "version", Kind(r, Type::Version));
    root.emplace_back(Field(r, "display_name", "display_name", Kind(r, Type::Text)).nullable(true));
    root.emplace_back(
        Field(r, "single_probe", "single_probe", Kind(r, Type::One, "WireProbe")).nullable(true));
    root.emplace_back("probe_list", "probe_list", Kind(r, Type::Many, "WireProbe"));
    output.emplace_back("WireRoot", root);
    Vector<Field> probe(r);
    for (auto [name, type] : {std::pair("id", Type::Id),
                              std::pair("version", Type::Version),
                              std::pair("reference_code", Type::Text),
                              std::pair("count", Type::Integer),
                              std::pair("long_value", Type::Long),
                              std::pair("amount", Type::Decimal),
                              std::pair("flag", Type::Boolean),
                              std::pair("ratio", Type::Double),
                              std::pair("weight", Type::Float),
                              std::pair("day", Type::Date),
                              std::pair("clock", Type::Time),
                              std::pair("at", Type::DateTime),
                              std::pair("raw", Type::Json)}) {
        probe.emplace_back(name, name, Kind(r, type));
        if (name == std::string_view("reference_code")) {
            probe.back().nullable(true);
        }
    }
    probe.emplace_back(
        Field(
            r, "root_record", "root_record_id", Kind(r, Type::Reference, "WireRoot", "root_record"))
            .nullable(true));
    output.emplace_back("WireProbe", probe);
    return output;
}

template <bool IsRoot>
struct Row : EntityDefaults<Row<IsRoot>> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = IsRoot ? "WireRoot" : "WireProbe";
    CompactRow row;
    EntityRuntimeState state;
    Record properties;
    bool missing_carrier = false;
    bool close_during_read = false;
    const UserContext* closing_context = nullptr;
    const Root* embedded_root = nullptr;
    const Probe* embedded_probe = nullptr;

    Row(std::allocator_arg_t, Allocator a, CompactRow value)
        : row(std::allocator_arg, a, std::move(value)), state(std::allocator_arg, a),
          properties(a.resource()) {}

    Row(std::allocator_arg_t, Allocator a, const Row& value)
        : row(std::allocator_arg, a, value.row), state(std::allocator_arg, a, value.state),
          properties(clone_record(a.resource(), value.properties)),
          missing_carrier(value.missing_carrier) {}

    Row(std::allocator_arg_t, Allocator a, Row&& value)
        : Row(detail::move_to(a.resource(), std::move(value))) {}

    Row(const Row&) = delete;
    Row(Row&&) noexcept = default;

    Memory memory_resource() const {
        return row.memory_resource();
    }

    static EntityDescriptor entity_descriptor(Memory r) {
        return descriptor(r, IsRoot);
    }

    static Result<std::optional<FieldLayout>, EntityError> field_layout(Memory r) {
        auto model = descriptor(r, IsRoot);
        Vector<FieldLayout::Index> indexes(r);
        Vector<FieldLayout::Mapping> mappings(r);
        Vector<std::string_view> members(r), relations(r);
        for (const auto& property : model.properties) {
            indexes.emplace_back(property.name, indexes.size());
            mappings.emplace_back(property.name, property.name, property.column_name);
            members.emplace_back(property.name);
        }
        for (const auto& relation : model.relations) {
            relations.emplace_back(relation.name);
        }
        auto layout = FieldLayout::from_generated(
            r, ENTITY_NAME, "wire_fixture_v1", indexes, mappings, relations, members);
        if (!layout) {
            throw std::invalid_argument("Invalid wire fixture layout");
        }
        return Result<std::optional<FieldLayout>, EntityError>::ok(
            r, std::optional<FieldLayout>(std::in_place, std::move(layout).value()));
    }

    static constexpr bool supports_dynamic_property_load() {
        return !IsRoot;
    }

    static Result<Row, EntityError> from_compact_row(Memory r, CompactRow value) {
        return Result<Row, EntityError>::ok(
            r, Row(std::allocator_arg, Allocator(r), std::move(value)));
    }

    Value id_value() const {
        const auto* value = row.get("id");
        return value ? Value(memory_resource(), *value) : Value(memory_resource());
    }

    bool is_field_loaded(std::string_view name) const {
        return row.contains_key(name);
    }

    MutationValues into_values() && {
        MutationValues values(memory_resource());
        values.fields = row.into_map(memory_resource());
        return values;
    }

    void on_loaded(AnyRef input) {
        if (const auto* graph = input.get<EntityRuntimeState>()) {
            state = EntityRuntimeState(std::allocator_arg, Allocator(memory_resource()), *graph);
            state.set_original_compact_row(ENTITY_NAME, row);
        }
    }

    std::optional<Record> borrowed_json_values(Memory destination,
                                               EntityJsonTraversal& traversal) const {
        if (close_during_read && closing_context) {
            const_cast<UserContext*>(closing_context)->close();
        }
        if (missing_carrier) {
            return {};
        }
        auto id = id_value().try_u64().value_or(0);
        GeneratedEntityJson writer(destination, traversal, ENTITY_NAME, this, state, id);
        auto metadata = descriptor(memory_resource(), IsRoot);
        for (const auto& property : metadata.properties) {
            const auto* value = row.get(property.name);
            writer.field(
                property.name,
                [&] {
                    return Value(destination, *value);
                },
                value != nullptr,
                property.is_id);
        }
        Record dynamic(destination);
        for (const auto& name : row.keys()) {
            if (name.starts_with('_')) {
                dynamic.emplace(name, Value(destination, *row.get(name)));
            }
        }
        for (const auto& [name, value] : properties) {
            dynamic.insert_or_assign(name, Value(destination, value));
        }
        writer.dynamic(dynamic);
        if constexpr (IsRoot) {
            writer.reverse_one<Probe>(
                "single_probe",
                state.resolve_relation_option<Probe>(ENTITY_NAME, id, "single_probe") != nullptr,
                embedded_probe);
            writer.reverse_many<Probe>(
                "probe_list",
                state.resolve_relation_list<Probe>(ENTITY_NAME, id, "probe_list") != nullptr);
        } else {
            const auto* value = row.get("root_record_id");
            Value local(destination);
            if (value) {
                local = Value(destination, *value);
            }
            writer.forward<Root>(
                "root_record",
                embedded_root,
                state.resolve_relation_option<Root>(ENTITY_NAME, id, "root_record") != nullptr,
                local);
        }
        return writer.finish_values(nullptr);
    }

    std::optional<Json> borrowed_json(Memory destination, EntityJsonTraversal& traversal) const {
        if (missing_carrier) {
            return record_to_json_value(destination, row.into_map(destination));
        }
        auto values = borrowed_json_values(destination, traversal);
        if (!values) {
            return {};
        }
        return record_to_json_value(destination, *values);
    }
};

inline entity_json::Model& install(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto& module = user_context.make<RuntimeModule>();
    module.entity<Root>().entity<Probe>();
    auto input = definitions(r);
    auto result = entity_json::Model::create(r, input);
    if (!result) {
        throw std::runtime_error(std::string(result.error().to_string(r)));
    }
    module.entity_json_model(result.value());
    module.apply_to(user_context);
    return *user_context.get_resource<entity_json::Model>();
}
}
