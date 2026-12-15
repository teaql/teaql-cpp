#include <teaql/runtime/detail/entity_json_node.hpp>
#include <cmath>

namespace teaql::entity_json::detail {
namespace {
std::optional<std::uint64_t> key(const Value& value) {
    if (const auto* id = std::get_if<std::uint64_t>(&value.data)) {
        return *id;
    }
    if (const auto* id = std::get_if<std::int64_t>(&value.data); id && *id >= 0) {
        return std::uint64_t(*id);
    }
    return {};
}

void tick(const Model& model,
          const ObjectLocation& location,
          std::string_view path,
          std::size_t depth,
          std::size_t& budget) {
    if (depth > ModelAccess::limits(model).max_depth || budget == 0) {
        fail(location.memory_resource(), "WIRE_JSON_LIMIT", location, path);
    }
    --budget;
}

void check_json(const Model& model,
                const Json& value,
                const ObjectLocation& location,
                std::string_view path,
                std::size_t depth,
                std::size_t& budget) {
    const auto r = location.memory_resource();
    tick(model, location, path, depth, budget);
    std::visit(
        [&](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, std::int64_t> || std::same_as<T, std::uint64_t> ||
                          std::same_as<T, double>) {
                const auto number = double(item);
                if (std::trunc(number) == number && std::abs(number) > 9'007'199'254'740'991.0) {
                    fail(r, "WIRE_UNTYPED_INTEGER_PRECISION", location, path);
                }
            }
            if constexpr (std::same_as<T, String>) {
                if (item.size() > ModelAccess::limits(model).max_bytes) {
                    fail(r, "WIRE_JSON_LIMIT", location, path);
                }
            }
            if constexpr (std::same_as<T, Json::Array>) {
                for (std::size_t i = 0; i < item.size(); ++i) {
                    auto child = teaql::detail::clone_in(r, location).element(i);
                    check_json(model,
                               item[i],
                               child,
                               pointer(r, path, Json(r, i).dump(r)),
                               depth + 1,
                               budget);
                }
            }
            if constexpr (std::same_as<T, Json::Object>) {
                for (const auto& [name, nested] : item) {
                    auto child = teaql::detail::clone_in(r, location).member(name);
                    check_json(model, nested, child, pointer(r, path, name), depth + 1, budget);
                }
            }
        },
        value.data);
}

Json dynamic(const Model& model,
             const Value& value,
             const ObjectLocation& location,
             std::string_view path,
             std::size_t depth,
             std::size_t& budget) {
    const auto r = location.memory_resource();
    return std::visit(
        [&](const auto& item) -> Json {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, std::monostate> || std::same_as<T, bool> ||
                          std::same_as<T, String> || std::same_as<T, std::int64_t> ||
                          std::same_as<T, std::uint64_t> || std::same_as<T, Json>) {
                auto result = value.to_json_value(r);
                check_json(model, result, location, path, depth, budget);
                return result;
            }
            if constexpr (std::same_as<T, double>) {
                if (!std::isfinite(item)) {
                    fail(r, "WIRE_DYNAMIC_TYPE_REQUIRED", location, path);
                }
                Json result(r, item);
                check_json(model, result, location, path, depth, budget);
                return result;
            }
            if constexpr (std::same_as<T, Value::List>) {
                tick(model, location, path, depth, budget);
                Json::Array result(r);
                result.reserve(item.size());
                for (std::size_t i = 0; i < item.size(); ++i) {
                    auto child = teaql::detail::clone_in(r, location).element(i);
                    result.emplace_back(dynamic(model,
                                                item[i],
                                                child,
                                                pointer(r, path, Json(r, i).dump(r)),
                                                depth + 1,
                                                budget));
                }
                Json encoded(r);
                encoded.data = std::move(result);
                return encoded;
            }
            if constexpr (std::same_as<T, Value::Object>) {
                tick(model, location, path, depth, budget);
                Json::Object result(r);
                for (const auto& [name, nested] : item) {
                    auto child = teaql::detail::clone_in(r, location).member(name);
                    result.emplace(
                        name,
                        dynamic(model, nested, child, pointer(r, path, name), depth + 1, budget));
                }
                return Json(r, result);
            }
            fail(r, "WIRE_DYNAMIC_TYPE_REQUIRED", location, path);
        },
        value.data);
}
}

Json write_entity(const Model& model,
                  std::string_view entity,
                  const Record& record,
                  JsonFieldNamingProfile profile,
                  const ObjectLocation& location,
                  std::string_view path,
                  std::size_t depth,
                  std::size_t& budget) {
    const auto r = location.memory_resource();
    tick(model, location, path, depth, budget);
    const auto& selected = schema(model, entity, r, location, path);
    Json::Object output(r);
    for (const auto& [name, value] : record) {
        if (reserved(name)) {
            fail(r,
                 "WIRE_RUNTIME_STATE",
                 teaql::detail::clone_in(r, location).member(name),
                 pointer(r, path, name));
        }
        if (!selected.keys.contains(name) && (name.size() <= 1 || name.front() != '_')) {
            fail(r,
                 "WIRE_UNKNOWN_FIELD",
                 teaql::detail::clone_in(r, location).member(name),
                 pointer(r, path, name));
        }
    }
    for (const auto& field : selected.fields) {
        const auto spelling = json_field_name(r, field.canonical, profile);
        auto child = teaql::detail::clone_in(r, location).member(field.canonical);
        const auto child_path = pointer(r, path, spelling);
        const auto found = record.find(field.record);
        const Value* value = found != record.end() ? &found->second : nullptr;
        if (field.kind.type == Kind::Type::Reference) {
            if (const auto detail = record.find(field.kind.detail_key); detail != record.end()) {
                if (const auto* graph = detail->second.as_object()) {
                    const auto& target = schema(model, field.kind.target, r, child, child_path);
                    const auto identity =
                        std::ranges::find_if(target.fields, [](const auto& candidate) {
                            return candidate.kind.type == Kind::Type::Id;
                        });
                    const auto identity_cell = graph->find(identity->record);
                    const auto id =
                        identity_cell != graph->end() ? key(identity_cell->second) : std::nullopt;
                    if (!id) {
                        fail(r, "WIRE_REFERENCE_ID_REQUIRED", child, child_path);
                    }
                    if (value && key(*value) != id) {
                        fail(r, "WIRE_REFERENCE_ID_MISMATCH", child, child_path);
                    }
                    output.insert_or_assign(spelling,
                                            write_entity(model,
                                                         field.kind.target,
                                                         *graph,
                                                         profile,
                                                         child,
                                                         child_path,
                                                         depth + 1,
                                                         budget));
                    continue;
                }
                if (!std::holds_alternative<std::monostate>(detail->second.data)) {
                    fail(r, "WIRE_INVALID_TYPE", child, child_path);
                }
                if (!value) {
                    value = &detail->second;
                }
            }
        }
        if (!value) {
            continue;
        }
        Json encoded(r);
        const auto write_relation = [&]() {
            if (field.kind.type == Kind::Type::One) {
                const auto validate_null_relation = [&]() {
                    if (std::holds_alternative<std::monostate>(value->data) && field.is_nullable) {
                        tick(model, child, child_path, depth + 1, budget);
                        return;
                    }
                    if (const auto* graph = value->as_object()) {
                        encoded = write_entity(model,
                                               field.kind.target,
                                               *graph,
                                               profile,
                                               child,
                                               child_path,
                                               depth + 1,
                                               budget);
                        return;
                    }
                    fail(r, "WIRE_ENTITY_OBJECT_REQUIRED", child, child_path);
                };
                validate_null_relation();
                return;
            }
            if (field.kind.type == Kind::Type::Many) {
                tick(model, child, child_path, depth + 1, budget);
                const auto* values = value->as_list();
                if (!values) {
                    fail(r, "WIRE_INVALID_TYPE", child, child_path);
                }
                Json::Array items(r);
                items.reserve(std::min(values->size(), budget));
                for (std::size_t index = 0; index < values->size(); ++index) {
                    auto item_location = teaql::detail::clone_in(r, child).element(index);
                    const auto item_path = pointer(r, child_path, Json(r, index).dump(r));
                    const auto* graph = (*values)[index].as_object();
                    if (!graph) {
                        fail(r, "WIRE_ENTITY_OBJECT_REQUIRED", item_location, item_path);
                    }
                    items.emplace_back(write_entity(model,
                                                    field.kind.target,
                                                    *graph,
                                                    profile,
                                                    item_location,
                                                    item_path,
                                                    depth + 2,
                                                    budget));
                }
                encoded.data = std::move(items);
                return;
            }
            if (field.kind.type == Kind::Type::Json) {
                encoded = write_scalar(field, *value, child, child_path);
                check_json(model, encoded, child, child_path, depth + 1, budget);
                return;
            }
            tick(model, child, child_path, depth + 1, budget);
            const auto write_identity = [&]() {
                if (field.kind.type == Kind::Type::Reference) {
                    Field identity(r, field.canonical, field.record, Kind(r, Kind::Type::Id));
                    identity.is_nullable = field.is_nullable;
                    encoded = write_scalar(identity, *value, child, child_path);
                    return;
                }
                encoded = write_scalar(field, *value, child, child_path);
            };
            write_identity();
        };
        write_relation();
        output.insert_or_assign(spelling, std::move(encoded));
    }
    for (const auto& [name, value] : record) {
        if (name.starts_with('_')) {
            auto child = teaql::detail::clone_in(r, location).member(name);
            output.insert_or_assign(
                name, dynamic(model, value, child, pointer(r, path, name), depth + 1, budget));
        }
    }
    return Json(r, output);
}
}

namespace teaql::entity_json {
Result<String, Error> Model::encode_values(Memory r,
                                           std::string_view entity,
                                           const Record& record,
                                           JsonFieldNamingProfile profile) const {
    using Output = Result<String, Error>;
    detail::CallbackGuard guard(
        r, memory_resource(), record.get_allocator().resource(), schema_memory_resource());
    const auto root = ObjectLocation::root(r);
    try {
        auto budget = limits_.max_nodes;
        auto value = detail::write_entity(*this, entity, record, profile, root, "", 0, budget);
        auto encoded = value.dump(r);
        if (encoded.size() > limits_.max_bytes) {
            detail::fail(r, "WIRE_JSON_LIMIT", root, "");
        }
        return Output::ok(r, std::move(encoded));
    } catch (Error& error) {
        return Output::err(r, std::move(error));
    }
}
}
