#include <teaql/object_reference/json.hpp>
#include <teaql/runtime/detail/entity_json_node.hpp>
#include <teaql/runtime/runtime_logging.hpp>

namespace teaql::object_reference::detail {
namespace wire = entity_json::detail;
using Type = entity_json::Kind::Type;
using Node = wire::Node;
constexpr std::string_view reference = "_secureDocRef";

String instance_path(Memory r, const ObjectLocation& location) {
    String path(r);
    for (const auto& segment : location.segments()) {
        if (segment.kind() == LocationSegment::Kind::Member) {
            path = wire::pointer(r, path, std::get<String>(segment.data));
            continue;
        }
        path = wire::pointer(r, path, Json(r, std::get<std::size_t>(segment.data)).dump(r));
    }
    return path;
}

const entity_json::Model&
binding(const UserContext& user_context, const ObjectLocation& at, std::string_view path) {
    const auto r = user_context.memory_resource();
    try {
        (void)user_context.object_reference_codec();
    } catch (const ObjectReferenceError& error) {
        wire::fail(r, error.what(), at, path);
    }
    auto model = user_context.get_resource<entity_json::Model>();
    if (!model) {
        wire::fail(r, "REFERENCE_UNAVAILABLE", at, path);
    }
    return *model;
}

namespace {
bool identity(Type type) {
    return type == Type::Id || type == Type::Version;
}

bool relation(Type type) {
    return type == Type::Reference || type == Type::One || type == Type::Many;
}

const entity_json::Field& field_for(const wire::Schema& schema, Type kind) {
    return *std::ranges::find_if(schema.fields, [&](const auto& field) {
        return field.kind.type == kind;
    });
}

const Value* value_at(const Record& record, std::string_view key) {
    auto found = record.find(key);
    return found == record.end() ? nullptr : &found->second;
}

bool is_null(const Value& value) {
    return std::holds_alternative<std::monostate>(value.data);
}

void warn(const UserContext& user_context, std::string_view type, std::string_view path) {
    auto r = user_context.memory_resource();
    Json::Object fields(r);
    fields.emplace("objectType", Json(r, type));
    fields.emplace("instancePath", Json(r, path));
    user_context.runtime_logger().write(
        r, "WARN", "OBJECT_REFERENCE_INCOMPLETE", "Incomplete object identity", Json(r, fields));
}

void tick(std::size_t& budget, const ObjectLocation& at, std::string_view path) {
    if (budget == 0) {
        wire::fail(at.memory_resource(), "WIRE_JSON_LIMIT", at, path);
    }
    --budget;
}
}

void check_schema(const wire::Schema& schema, const ObjectLocation& at, std::string_view path) {
    if (schema.ksml_type.empty()) {
        wire::fail(at.memory_resource(), "REFERENCE_UNAVAILABLE", at, path);
    }
    if (schema.keys.contains(reference) ||
        std::ranges::any_of(schema.fields, [](const auto& field) {
            return !identity(field.kind.type) &&
                   (field.canonical == "id" || field.canonical == "version");
        })) {
        wire::fail(at.memory_resource(), "REFERENCE_FIELD_COLLISION", at, path);
    }
}

Json write_record(const UserContext& user_context,
                  const entity_json::Model& model,
                  std::string_view type,
                  const Record& record,
                  Profile profile,
                  const ObjectLocation& at,
                  std::string_view path,
                  std::size_t depth,
                  std::size_t& budget,
                  bool is_new,
                  const ObjectReferenceIdentity* extended) {
    auto r = user_context.memory_resource();
    const auto& schema = wire::schema(model, type, r, at, path);
    check_schema(schema, at, path);
    if (record.contains(reference)) {
        wire::fail(r, "REFERENCE_FIELD_COLLISION", at, path);
    }
    const auto* id = value_at(record, field_for(schema, Type::Id).record);
    const auto* version = value_at(record, field_for(schema, Type::Version).record);
    if (auto marker = value_at(record, "_is_new")) {
        is_new = is_new || (std::get_if<bool>(&marker->data) && std::get<bool>(marker->data));
    }

    // Leave all ordinary fields, dynamic JSON and their type checks in the normal wire kernel.
    Record ordinary(r);
    for (const auto& [key, value] : record) {
        if (key == "_is_new") {
            continue;
        }
        bool handled = std::ranges::any_of(schema.fields, [&](const auto& field) {
            return ((identity(field.kind.type) || relation(field.kind.type)) &&
                    field.record == key) ||
                   (field.kind.type == Type::Reference && field.kind.detail_key == key);
        });
        if (!handled) {
            ordinary.emplace(key, Value(r, value));
        }
    }
    auto result = wire::write_entity(model, type, ordinary, profile, at, path, depth, budget);
    auto& output = std::get<Json::Object>(result.data);
    for (const auto& field : schema.fields) {
        const auto kind = field.kind.type;
        if (!relation(kind)) {
            continue;
        }
        auto value = value_at(record, field.record);
        auto local = value;
        if (kind == Type::Reference) {
            if (auto detail = value_at(record, field.kind.detail_key);
                detail && (!is_null(*detail) || !local)) {
                value = detail;
            }
        }
        if (!value) {
            continue;
        }
        auto name = json_field_name(r, field.canonical, profile);
        auto child = teaql::detail::clone_in(r, at).member(field.canonical);
        auto child_path = wire::pointer(r, path, name);
        Json nested(r);
        const auto check_member = [&]() {
            if (is_null(*value) && field.is_nullable && kind != Type::Many) {
                tick(budget, child, child_path);
                return;
            }
            if (kind == Type::Many) {
                tick(budget, child, child_path);
                auto list = value->as_list();
                if (!list) {
                    wire::fail(r, "WIRE_INVALID_TYPE", child, child_path);
                }
                Json::Array items(r);
                for (std::size_t index = 0; index < list->size(); ++index) {
                    auto item_at = teaql::detail::clone_in(r, child).element(index);
                    auto item_path = wire::pointer(r, child_path, Json(r, index).dump(r));
                    auto graph = (*list)[index].as_object();
                    if (!graph) {
                        wire::fail(r, "WIRE_ENTITY_OBJECT_REQUIRED", item_at, item_path);
                    }
                    items.emplace_back(write_record(user_context,
                                                    model,
                                                    field.kind.target,
                                                    *graph,
                                                    profile,
                                                    item_at,
                                                    item_path,
                                                    depth + 2,
                                                    budget));
                }
                nested.data = std::move(items);
                return;
            }
            if (auto graph = value->as_object()) {
                if (kind == Type::Reference && local && local != value) {
                    auto& target = wire::schema(model, field.kind.target, r, child, child_path);
                    auto found = value_at(*graph, field_for(target, Type::Id).record);
                    if (found && !is_null(*found) && local->try_u64() != found->try_u64()) {
                        wire::fail(r, "WIRE_REFERENCE_ID_MISMATCH", child, child_path);
                    }
                }
                nested = write_record(user_context,
                                      model,
                                      field.kind.target,
                                      *graph,
                                      profile,
                                      child,
                                      child_path,
                                      depth + 1,
                                      budget);
                return;
            }
            if (kind == Type::Reference && value->try_u64()) {
                tick(budget, child, child_path);
                const auto& target = wire::schema(model, field.kind.target, r, child, child_path);
                check_schema(target, child, child_path);
                warn(user_context, target.ksml_type, child_path);
                nested.data.emplace<Json::Object>(r);
                return;
            }
            wire::fail(r, "WIRE_ENTITY_OBJECT_REQUIRED", child, child_path);
        };
        check_member();
        output.emplace(std::move(name), std::move(nested));
    }
    if (!is_new) {
        if (!id || !version || is_null(*id) || is_null(*version)) {
            warn(user_context, schema.ksml_type, path);
            return result;
        }
        const auto a = id->try_i64(), b = version->try_i64();
        if (!a || !b) {
            wire::fail(r, "REFERENCE_PROTECT_FAILED", at, path);
        }
        Identity pair(*a, *b);
        try {
            output.emplace(reference,
                           Json(r,
                                user_context.protect_object_reference(
                                    schema.ksml_type, extended ? *extended : pair)));
        } catch (const ObjectReferenceError& error) {
            wire::fail(r, error.what(), at, path);
        }
    }
    return result;
}

namespace {
void normalize(const UserContext& user_context,
               const entity_json::Model& model,
               std::string_view type,
               Node& node,
               Profile profile,
               InputPolicy policy,
               const ObjectLocation& at,
               std::string_view path) {
    auto r = user_context.memory_resource();
    auto& schema = wire::schema(model, type, r, at, path);
    check_schema(schema, at, path);
    auto object = std::get_if<Node::Object>(&node.data);
    if (!object) {
        wire::fail(r, "REFERENCE_INPUT_MODE", at, path);
    }
    const auto& index = schema.names[wire::profile_index(profile)];
    auto& id = field_for(schema, Type::Id);
    auto& version = field_for(schema, Type::Version);
    auto raw_kind = [&](std::string_view key) -> std::optional<Type> {
        for (const auto& aliases : schema.names) {
            auto known = aliases.find(key);
            if (known != aliases.end() && identity(schema.fields[known->second].kind.type)) {
                return schema.fields[known->second].kind.type;
            }
        }
        if (key == "id" || key == id.record) {
            return Type::Id;
        }
        if (key == "version" || key == version.record) {
            return Type::Version;
        }
        return {};
    };
    std::array<bool, 3> seen{};
    auto ref = object->end();
    for (auto item = object->begin(); item != object->end(); ++item) {
        auto kind = raw_kind(item->first);
        std::size_t slot;
        const auto resolve_slot = [&]() {
            if (item->first == reference) {
                slot = 2;
                ref = item;
                return true;
            }
            if (kind) {
                slot = *kind == Type::Id ? 0 : 1;
                return true;
            }
            return false;
        };
        if (!resolve_slot()) {
            continue;
        }
        if (seen[slot]) {
            wire::fail(r,
                       "REFERENCE_DUPLICATE_MEMBER",
                       teaql::detail::clone_in(r, at).member(item->first),
                       wire::pointer(r, path, item->first));
        }
        seen[slot] = true;
    }
    if (seen[0] || seen[1]) {
        wire::fail(r, "REFERENCE_RAW_IDENTITY", at, path);
    }
    if (!policy) {
        wire::fail(r, "REFERENCE_INPUT_MODE", at, path);
    }
    const auto mode = policy(schema.ksml_type, path);
    if (mode != InputMode::ExistingOnly && mode != InputMode::CreateOnly &&
        mode != InputMode::CreateOrExisting) {
        wire::fail(r, "REFERENCE_INPUT_MODE", at, path);
    }
    if (!seen[2] && mode == InputMode::ExistingOnly) {
        wire::fail(r, "REFERENCE_REQUIRED", at, path);
    }
    if (seen[2]) {
        if (mode == InputMode::CreateOnly) {
            wire::fail(r, "REFERENCE_INPUT_MODE", at, path);
        }
        const auto* token = std::get_if<String>(&ref->second.data);
        auto token_at = teaql::detail::clone_in(r, at).member(reference);
        auto token_path = wire::pointer(r, path, reference);
        if (!token || token->empty()) {
            wire::fail(r, "REFERENCE_INVALID", token_at, token_path);
        }
        try {
            const auto& verified = user_context.restore_object_reference(*token, schema.ksml_type);
            const auto id_value = verified.id(), version_value = verified.version();
            object->erase(ref);
            for (auto [field, number] :
                 {std::pair(&id, id_value), std::pair(&version, version_value)}) {
                Node scalar(r);
                scalar.data.emplace<String>(Json(r, number).dump(r), r);
                object->emplace_back(json_field_name(r, field->canonical, profile),
                                     std::move(scalar));
            }
        } catch (const ObjectReferenceError& error) {
            wire::fail(r, error.what(), token_at, token_path);
        }
    }
    for (auto& [key, nested] : *object) {
        auto found = index.find(key);
        if (found == index.end()) {
            continue;
        }
        auto& field = schema.fields[found->second];
        const auto kind = field.kind.type;
        if (!relation(kind) || std::holds_alternative<std::monostate>(nested.data)) {
            continue;
        }
        auto child = teaql::detail::clone_in(r, at).member(field.canonical);
        auto child_path = wire::pointer(r, path, key);
        if (kind == Type::Many) {
            auto values = std::get_if<Node::Array>(&nested.data);
            if (!values) {
                wire::fail(r, "WIRE_ENTITY_ARRAY_REQUIRED", child, child_path);
            }
            for (std::size_t i = 0; i < values->size(); ++i) {
                auto loc = teaql::detail::clone_in(r, child).element(i);
                normalize(user_context,
                          model,
                          field.kind.target,
                          (*values)[i],
                          profile,
                          policy,
                          loc,
                          wire::pointer(r, child_path, Json(r, i).dump(r)));
            }
            continue;
        }
        if (kind == Type::Reference && !std::holds_alternative<Node::Object>(nested.data)) {
            wire::fail(r, "REFERENCE_RAW_IDENTITY", child, child_path);
        }
        normalize(
            user_context, model, field.kind.target, nested, profile, policy, child, child_path);
    }
}
}

Json read_values(const UserContext& user_context,
                 const entity_json::Model& model,
                 std::string_view type,
                 std::string_view payload,
                 Profile profile,
                 InputPolicy policy,
                 bool many,
                 const ObjectLocation& root,
                 std::string_view base_path) {
    auto r = user_context.memory_resource();
    wire::CallbackGuard guard(
        r, model.memory_resource(), r, wire::ModelAccess::schemas(model).memory_resource());
    auto node = [&] {
        try {
            return wire::parse(r, payload, wire::ModelAccess::limits(model));
        } catch (const entity_json::Error& error) {
            wire::fail(r, error.code, root, base_path);
        }
    }();
    if (!many) {
        normalize(user_context, model, type, node, profile, policy, root, base_path);
        return wire::read_entity(model, type, node, profile, root, base_path);
    }
    const auto& schema = wire::schema(model, type, r, root, base_path);
    check_schema(schema, root, base_path);
    if (!policy) {
        wire::fail(r, "REFERENCE_INPUT_MODE", root, base_path);
    }
    auto items = std::get_if<Node::Array>(&node.data);
    if (!items) {
        wire::fail(r, "WIRE_ENTITY_ARRAY_REQUIRED", root, base_path);
    }
    Json::Array result(r);
    for (std::size_t i = 0; i < items->size(); ++i) {
        auto at = teaql::detail::clone_in(r, root).element(i);
        auto path = wire::pointer(r, base_path, Json(r, i).dump(r));
        normalize(user_context, model, type, (*items)[i], profile, policy, at, path);
        result.emplace_back(wire::read_entity(model, type, (*items)[i], profile, at, path));
    }
    return Json(r, result);
}
}

namespace teaql::object_reference {
Result<entity_json::Model, MappingError>
with_ksml_types(Memory r, const entity_json::Model& original, std::span<const TypeName> names) {
    using Output = Result<entity_json::Model, MappingError>;
    namespace wire = entity_json::detail;
    const auto& schemas = wire::ModelAccess::schemas(original).values;
    std::pmr::map<String, String, std::less<>> bindings(r);
    for (auto [runtime_name, ksml_name] : names) {
        if (ksml_name.empty() || !schemas.contains(runtime_name) ||
            !bindings.emplace(runtime_name, ksml_name).second) {
            return Output::err(
                r, MappingError(r, "REFERENCE_CONFIGURATION", ObjectLocation::root(r), ""));
        }
    }
    Vector<entity_json::Definition> definitions(r);
    for (const auto& [name, schema] : schemas) {
        auto found = bindings.find(name);
        definitions.emplace_back(
            name, schema.fields, found == bindings.end() ? schema.ksml_type : found->second);
    }
    auto selected = entity_json::Model::create(r, definitions);
    if (!selected) {
        return selected;
    }
    return selected.value().with_limits(wire::ModelAccess::limits(original));
}
}
