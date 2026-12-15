#include <teaql/runtime/detail/entity_json_node.hpp>
#include <teaql/core/detail/json_parser.hpp>
#include <cmath>

namespace teaql::entity_json::detail {
Node parse(Memory r, std::string_view payload, Limits limits) {
    const auto root = ObjectLocation::root(r);
    if (payload.size() > limits.max_bytes) {
        fail(r, "WIRE_JSON_LIMIT", root, "");
    }
    try {
        teaql::detail::BasicJsonParser<Node, true> parser{r, payload};
        parser.limits = teaql::detail::JsonReadLimits{limits.max_depth};
        parser.remaining = limits.max_nodes;
        auto node = parser.value();
        parser.whitespace();
        if (parser.pos != payload.size()) {
            fail(r, "WIRE_INVALID_JSON", root, "");
        }
        return node;
    } catch (const JsonParseError& error) {
        fail(r,
             error.message == "WIRE_JSON_LIMIT" ? "WIRE_JSON_LIMIT" : "WIRE_INVALID_JSON",
             root,
             "");
    }
}

Json into_json(const Node& node, const ObjectLocation& location, std::string_view path) {
    const auto r = location.memory_resource();
    constexpr std::uint64_t safe = 9'007'199'254'740'991;
    return std::visit(
        [&](const auto& value) -> Json {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::same_as<T, Node::Object>) {
                Json::Object output(r);
                for (const auto& [key, child_node] : value) {
                    auto child = teaql::detail::clone_in(r, location).member(key);
                    const auto child_path = pointer(r, path, key);
                    if (output.contains(key)) {
                        fail(r, "WIRE_FIELD_COLLISION", child, child_path);
                    }
                    output.emplace(key, into_json(child_node, child, child_path));
                }
                return Json(r, output);
            }
            if constexpr (std::same_as<T, Node::Array>) {
                Json::Array output(r);
                output.reserve(value.size());
                for (std::size_t index = 0; index < value.size(); ++index) {
                    auto child = teaql::detail::clone_in(r, location).element(index);
                    const auto child_path = pointer(r, path, Json(r, index).dump(r));
                    output.emplace_back(into_json(value[index], child, child_path));
                }
                Json result(r);
                result.data = std::move(output);
                return result;
            }
            if constexpr (std::same_as<T, std::monostate>) {
                return Json(r);
            }
            if constexpr (!((std::same_as<T, Node::Object>) || (std::same_as<T, Node::Array>) ||
                            (std::same_as<T, std::monostate>))) {
                bool unsafe = false;
                if constexpr (std::same_as<T, std::uint64_t>) {
                    unsafe = value > safe;
                }
                if constexpr (std::same_as<T, std::int64_t>) {
                    unsafe = value < -std::int64_t(safe) || value > std::int64_t(safe);
                }
                if constexpr (std::same_as<T, double>) {
                    unsafe = std::trunc(value) == value && std::abs(value) > double(safe);
                }
                if (unsafe) {
                    fail(r, "WIRE_UNTYPED_INTEGER_PRECISION", location, path);
                }
                return Json(r, value);
            }
        },
        node.data);
}

Json read_entity(const Model& model,
                 std::string_view entity,
                 const Node& node,
                 JsonFieldNamingProfile profile,
                 const ObjectLocation& location,
                 std::string_view path) {
    const auto r = location.memory_resource();
    const auto& selected = schema(model, entity, r, location, path);
    const auto* input = std::get_if<Node::Object>(&node.data);
    if (!input) {
        fail(r, "WIRE_ENTITY_OBJECT_REQUIRED", location, path);
    }
    std::pmr::set<String, std::less<>> seen(r);
    Json::Object output(r);
    for (const auto& [spelling, child_node] : *input) {
        const auto child_path = pointer(r, path, spelling);
        if (reserved(spelling)) {
            fail(r,
                 "WIRE_RUNTIME_STATE",
                 teaql::detail::clone_in(r, location).member(spelling),
                 child_path);
        }
        const auto& index = selected.names[profile_index(profile)];
        const auto entry = index.find(spelling);
        if (entry == index.end() && spelling.size() > 1 && spelling.front() == '_') {
            auto child = teaql::detail::clone_in(r, location).member(spelling);
            if (!seen.emplace(spelling).second) {
                fail(r, "WIRE_FIELD_COLLISION", child, child_path);
            }
            output.insert_or_assign(spelling, into_json(child_node, child, child_path));
            continue;
        }
        if (entry == index.end()) {
            fail(r,
                 "WIRE_UNKNOWN_FIELD",
                 teaql::detail::clone_in(r, location).member(spelling),
                 child_path);
        }
        const auto& field = selected.fields[entry->second];
        auto child = teaql::detail::clone_in(r, location).member(field.canonical);
        if (!seen.emplace(field.canonical).second) {
            fail(r, "WIRE_FIELD_COLLISION", child, child_path);
        }
        Json value(r);
        switch (field.kind.type) {
        case Kind::Type::Reference: {
            if (std::holds_alternative<Node::Object>(child_node.data)) {
                auto detail =
                    read_entity(model, field.kind.target, child_node, profile, child, child_path);
                const auto& target = schema(model, field.kind.target, r, child, child_path);
                const auto identity = std::ranges::find_if(target.fields, [](const auto& field) {
                    return field.kind.type == Kind::Type::Id;
                });
                const auto& object = std::get<Json::Object>(detail.data);
                const auto id = object.find(identity->record);
                if (id == object.end()) {
                    fail(r, "WIRE_REFERENCE_ID_REQUIRED", child, child_path);
                }
                output.insert_or_assign(field.record, Json(r, id->second));
                output.insert_or_assign(field.kind.detail_key, std::move(detail));
                continue;
            }
            if (std::holds_alternative<std::monostate>(child_node.data) && field.is_nullable) {
                output.insert_or_assign(field.kind.detail_key, Json(r));
                break;
            }
            auto id = read_id(child_node);
            if (!id) {
                fail(r, "WIRE_INVALID_TYPE", child, child_path);
            }
            value = Json(r, *id);
            break;
        }
        case Kind::Type::One:
            if (!std::holds_alternative<std::monostate>(child_node.data) || !field.is_nullable) {
                value =
                    read_entity(model, field.kind.target, child_node, profile, child, child_path);
            }
            break;
        case Kind::Type::Many: {
            const auto* values = std::get_if<Node::Array>(&child_node.data);
            if (!values) {
                fail(r, "WIRE_INVALID_TYPE", child, child_path);
            }
            Json::Array items(r);
            items.reserve(values->size());
            for (std::size_t i = 0; i < values->size(); ++i) {
                const auto item_location = teaql::detail::clone_in(r, child).element(i);
                const auto item_path = pointer(r, child_path, Json(r, i).dump(r));
                items.emplace_back(read_entity(
                    model, field.kind.target, (*values)[i], profile, item_location, item_path));
            }
            value.data = std::move(items);
            break;
        }
        default:
            value = read_scalar(field, child_node, child, child_path).to_json_value(r);
            break;
        }
        output.insert_or_assign(field.record, std::move(value));
    }
    const bool graph = std::ranges::any_of(selected.fields, [&](const auto& field) {
        switch (field.kind.type) {
        case Kind::Type::Reference:
            return output.contains(field.kind.detail_key);
        case Kind::Type::One:
        case Kind::Type::Many:
            return output.contains(field.record);
        default:
            return false;
        }
    });
    if (graph) {
        const auto identity = std::ranges::find_if(selected.fields, [](const auto& field) {
            return field.kind.type == Kind::Type::Id;
        });
        const auto id = output.find(identity->record);
        if (id == output.end() || !std::holds_alternative<std::uint64_t>(id->second.data)) {
            fail(r,
                 "WIRE_ENTITY_ID_REQUIRED",
                 teaql::detail::clone_in(r, location).member(identity->canonical),
                 pointer(r, path, json_field_name(r, identity->canonical, profile)));
        }
    }
    return Json(r, output);
}
}

namespace teaql::entity_json {
Result<Json, Error> Model::decode_values(Memory r,
                                         std::string_view entity,
                                         std::string_view payload,
                                         JsonFieldNamingProfile profile,
                                         bool many) const {
    using Output = Result<Json, Error>;
    detail::CallbackGuard guard(r, memory_resource(), r, schema_memory_resource());
    const auto root = ObjectLocation::root(r);
    try {
        auto node = detail::parse(r, payload, limits_);
        if (!many) {
            return Output::ok(r, detail::read_entity(*this, entity, node, profile, root, ""));
        }
        const auto* values = std::get_if<detail::Node::Array>(&node.data);
        if (!values) {
            detail::fail(r, "WIRE_ENTITY_ARRAY_REQUIRED", root, "");
        }
        Json::Array items(r);
        items.reserve(values->size());
        for (std::size_t index = 0; index < values->size(); ++index) {
            auto location = ObjectLocation::root(r).element(index);
            auto path = detail::pointer(r, "", Json(r, index).dump(r));
            items.emplace_back(
                detail::read_entity(*this, entity, (*values)[index], profile, location, path));
        }
        Json result(r);
        result.data = std::move(items);
        return Output::ok(r, std::move(result));
    } catch (Error& error) {
        return Output::err(r, std::move(error));
    }
}
}
