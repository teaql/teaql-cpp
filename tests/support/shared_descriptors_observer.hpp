#pragma once

namespace shared_descriptors_fixture {
using namespace teaql;
constexpr auto& model = ModelSymbols::literal<struct Model, "School", "Academy">();
constexpr auto& a = EntitySymbols::
    literal<struct A, model, EntityTypeId{0}, SymbolNames<"id", "name", "version">>();
constexpr auto& b = EntitySymbols::
    literal<struct B, model, EntityTypeId{0}, SymbolNames<"id", "name", "version">>();
constexpr auto& bad =
    EntitySymbols::literal<struct Bad, model, EntityTypeId{0}, SymbolNames<"#bad">>();
constexpr auto& invalid =
    EntitySymbols::literal<struct Invalid, model, EntityTypeId{99}, SymbolNames<>>();

const Json& field(const Json& input, std::string_view name) {
    return std::get<Json::Object>(input.data).find(name)->second;
}

std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

std::uint64_t number(const Json& value) {
    return std::get<std::uint64_t>(value.data);
}

Json object(Memory memory) {
    return Json(memory, Json::Object(memory));
}

template <class T>
void put(Json& output, std::string_view name, T&& value) {
    auto memory = output.memory_resource();
    std::get<Json::Object>(output.data)
        .emplace(String(name, memory), Json(memory, std::forward<T>(value)));
}

EntityDescriptor base(Memory memory) {
    EntityDescriptor value(std::allocator_arg, Allocator(memory), "School");
    PropertyDescriptor id(memory, "id", DataType::U64);
    id.id().not_null();
    PropertyDescriptor version(memory, "version", DataType::I64);
    version.version().not_null();
    PropertyDescriptor name(memory, "name", DataType::Text, "Legacy Name");
    value.property(id).property(version).property(name);
    return value;
}

using Models = std::array<std::optional<EntityDescriptor>, 3>;

Json observe(Memory memory, const Models& models) {
    Json::Array states(memory), shared(memory), roots(memory);
    for (const auto& entry : models) {
        if (!entry) {
            states.emplace_back();
        } else {
            auto state = object(memory);
            put(state, "debug", debug_string(memory, *entry));
            put(state, "pretty", debug_string(memory, *entry, {.pretty = true}));
            const auto* name = entry->property_by_name("name");
            put(state,
                "name_lookup",
                name ? Json(memory, debug_string(memory, *name)) : Json(memory));
            put(state, "root", entry->inheritance_root().read().name);
            Json::Array writable(memory);
            for (const auto& property : entry->writable_properties()) {
                writable.emplace_back(property.name);
            }
            put(state, "writable", std::move(writable));
            states.emplace_back(std::move(state));
        }
        Json::Array row(memory), root_row(memory);
        for (const auto& other : models) {
            if (!entry || !other) {
                row.emplace_back();
                root_row.emplace_back();
            } else {
                row.emplace_back(&entry->read() == &other->read());
                root_row.emplace_back(&entry->inheritance_root().read() ==
                                      &other->inheritance_root().read());
            }
        }
        shared.emplace_back(std::move(row));
        roots.emplace_back(std::move(root_row));
    }
    auto output = object(memory);
    put(output, "states", std::move(states));
    put(output, "shared", std::move(shared));
    put(output, "roots", std::move(roots));
    return output;
}

DataType kind(std::string_view value) {
    if (value == "I64") {
        return DataType::I64;
    }
    if (value == "U64") {
        return DataType::U64;
    }
    if (value == "Text") {
        return DataType::Text;
    }
    if (value == "Decimal") {
        return DataType::Decimal;
    }
    throw std::invalid_argument("Unknown type");
}

Json evaluate(Memory memory, const Json& input) {
    Models models;
    models[0].emplace(base(memory));
    auto before = observe(memory, models);
    Json::Array steps(memory);
    for (const auto& action : std::get<Json::Array>(field(input, "actions").data)) {
        Json result(memory);
        try {
            auto target = number(field(action, "target"));
            auto op = text(field(action, "op"));
            if (op == "drop") {
                models.at(target).reset();
            } else if (op == "new") {
                models.at(target).emplace(
                    std::allocator_arg, Allocator(memory), text(field(action, "value")));
            } else if (op == "clone" || op == "storage") {
                const auto& source = models.at(number(field(action, "source"))).value();
                auto value = op == "clone"
                                 ? EntityDescriptor(std::allocator_arg, Allocator(memory), source)
                                 : source.storage_descriptor(memory);
                models.at(target).emplace(std::move(value));
            } else {
                EntityDescriptor value(
                    std::allocator_arg, Allocator(memory), models.at(target).value());
                if (op == "table") {
                    value.table(text(field(action, "value")));
                } else if (op == "service") {
                    value.service(text(field(action, "value")));
                } else if (op == "max") {
                    const auto& length = field(action, "value");
                    value.audit_max_length(std::holds_alternative<std::monostate>(length.data)
                                               ? std::nullopt
                                               : std::optional<std::size_t>(number(length)));
                } else if (op == "mask") {
                    Vector<String> names(memory);
                    for (const auto& name : std::get<Json::Array>(field(action, "value").data)) {
                        names.emplace_back(text(name));
                    }
                    value.mask_fields(names);
                } else if (op == "child") {
                    value.inheritance_child("TrainingAcademy", "training_table", "ID Column");
                } else if (op == "symbols") {
                    auto name = text(field(action, "value"));
                    value.with_symbols(name == "a"     ? a
                                       : name == "b"   ? b
                                       : name == "bad" ? bad
                                                       : invalid);
                } else if (op == "property" || op == "context_property") {
                    PropertyDescriptor property(
                        memory, text(field(action, "name")), kind(text(field(action, "kind"))));
                    if (op == "property") {
                        property.column("");
                        if (std::get<bool>(field(action, "int32").data)) {
                            property.integer32();
                        }
                    } else {
                        property.context_root(text(field(action, "value")));
                    }
                    value.property(property);
                } else if (op == "relation") {
                    RelationDescriptor relation(
                        std::allocator_arg, Allocator(memory), "orders", "Order");
                    relation.local("id").foreign("School ID").detached().keep_missing();
                    if (std::get<bool>(field(action, "many").data)) {
                        relation.to_many();
                    }
                    value.relation(relation);
                } else if (op == "inherit") {
                    value.inherits(models.at(number(field(action, "source"))).value());
                } else {
                    throw std::invalid_argument("Unknown operation");
                }
                models.at(target).emplace(std::move(value));
            }
        } catch (const std::exception& error) {
            result = object(memory);
            put(result, "panic", std::string_view(error.what()));
        }
        auto step = object(memory);
        put(step, "result", std::move(result));
        put(step, "state", observe(memory, models));
        steps.emplace_back(std::move(step));
    }
    auto output = object(memory);
    put(output, "id", number(field(input, "id")));
    put(output, "before", std::move(before));
    put(output, "steps", std::move(steps));
    return output;
}
}
