#include <teaql/runtime/detail/entity_json.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/core/detail/text.hpp>
#include <algorithm>

namespace teaql::entity_json {
std::string_view Kind::description() const {
    switch (type) {
    case Type::Id:
        return "unsigned 64-bit ID string";
    case Type::Version:
    case Type::Long:
        return "signed 64-bit integer string";
    case Type::Integer:
        return "signed 32-bit Integer";
    case Type::Float:
        return "finite Float";
    case Type::Double:
        return "finite Double";
    case Type::Decimal:
        return "exact Decimal string";
    case Type::Text:
        return "string";
    case Type::Boolean:
        return "boolean";
    case Type::Date:
        return "calendar date";
    case Type::Time:
        return "wall-clock time";
    case Type::DateTime:
        return "millisecond RFC3339 instant";
    case Type::Json:
        return "JSON value";
    case Type::Reference:
        return "entity ID or entity object";
    case Type::One:
        return "entity object or null";
    case Type::Many:
        return "entity array";
    }
    throw std::invalid_argument("Invalid entity JSON field kind");
}

Model::Model(Memory r, const detail::ModelSchemas& schemas, Limits limits)
    : schemas_(std::allocator_arg, Allocator(r), schemas), limits_(limits) {}

Memory Model::memory_resource() const {
    return schemas_.memory_resource();
}

Memory Model::schema_memory_resource() const {
    return schemas_.get().memory_resource();
}

Model::Model(std::allocator_arg_t, Allocator a, const Model& value)
    : schemas_(std::allocator_arg,
               a,
               a.resource() == value.memory_resource()
                   ? value.schemas_.get()
                   : teaql::detail::ContextArena::from_memory(a.resource())
                         .make<detail::ModelSchemas>(value.schemas_.get())),
      limits_(value.limits_) {}

Result<Model, Error> Model::create(Memory r, std::span<const Definition> definitions) {
    using Output = Result<Model, Error>;
    auto& owner = teaql::detail::ContextArena::from_memory(r);
    const auto root = ObjectLocation::root(r);
    try {
        detail::ModelSchemas schemas(std::allocator_arg, Allocator(r));
        std::pmr::set<String, std::less<>> ksml_types(r);
        auto invalid = [&] {
            detail::fail(r, "WIRE_MODEL", root, "");
        };
        for (const auto& definition : definitions) {
            auto name = std::string_view(definition.name);
            teaql::detail::trim(name);
            if (name.empty() || schemas.values.contains(definition.name) ||
                (!definition.ksml_type.empty() &&
                 !ksml_types.insert(definition.ksml_type).second)) {
                invalid();
            }
            auto count = [&](Kind::Type type) {
                return std::ranges::count_if(definition.fields, [&](const auto& field) {
                    return field.kind.type == type;
                });
            };
            if (count(Kind::Type::Id) != 1 || count(Kind::Type::Version) != 1) {
                invalid();
            }
            detail::Schema schema(std::allocator_arg, Allocator(r));
            schema.ksml_type = definition.ksml_type;
            schema.fields.reserve(definition.fields.size());
            for (std::size_t index = 0; index < definition.fields.size(); ++index) {
                const auto& field = definition.fields[index];
                const auto type = field.kind.type;
                if (type < Kind::Type::Id || type > Kind::Type::Many || field.canonical.empty() ||
                    field.canonical.front() == '_' || field.canonical.front() == '#' ||
                    field.record.empty() || !schema.keys.emplace(field.record).second) {
                    invalid();
                }
                if (type == Kind::Type::Reference &&
                    (field.kind.target.empty() || field.kind.detail_key.empty() ||
                     !schema.keys.emplace(field.kind.detail_key).second)) {
                    invalid();
                }
                if ((type == Kind::Type::Id || type == Kind::Type::Version ||
                     type == Kind::Type::Many) &&
                    field.is_nullable) {
                    invalid();
                }
                for (auto profile : {JsonFieldNamingProfile::CamelCase,
                                     JsonFieldNamingProfile::SnakeCase,
                                     JsonFieldNamingProfile::PascalCase}) {
                    auto spelling = json_field_name(r, field.canonical, profile);
                    for (auto candidate :
                         {std::string_view(spelling), std::string_view(field.canonical)}) {
                        auto [position, inserted] =
                            schema.names[detail::profile_index(profile)].emplace(candidate, index);
                        if (!inserted && position->second != index) {
                            invalid();
                        }
                    }
                }
                schema.fields.emplace_back(field);
            }
            schemas.values.emplace(definition.name, std::move(schema));
        }
        for (const auto& [name, schema] : schemas.values) {
            for (const auto& field : schema.fields) {
                if ((field.kind.type == Kind::Type::Reference ||
                     field.kind.type == Kind::Type::One || field.kind.type == Kind::Type::Many) &&
                    !schemas.values.contains(field.kind.target)) {
                    invalid();
                }
            }
        }
        // Publish only a validated immutable dictionary in the explicit owning Context.
        auto& installed = owner.make<detail::ModelSchemas>(std::move(schemas));
        return Output::ok(r, Model(r, installed));
    } catch (Error& error) {
        return Output::err(r, std::move(error));
    }
}

Result<Model, Error> Model::with_limits(Limits limits) const {
    const auto r = memory_resource();
    if (limits.max_bytes == 0 || limits.max_depth == 0 || limits.max_depth > 64 ||
        limits.max_nodes == 0) {
        return Result<Model, Error>::err(r, Error(r, "WIRE_MODEL", ObjectLocation::root(r), ""));
    }
    return Result<Model, Error>::ok(r, Model(r, schemas_.get(), limits));
}

Model& Model::operator=(const Model& value) {
    if (this != &value) {
        Model copy(std::allocator_arg, Allocator(memory_resource()), value);
        schemas_ = copy.schemas_;
        limits_ = copy.limits_;
    }
    return *this;
}

Error::Error(Memory r,
             std::string_view code,
             const ObjectLocation& location,
             std::string_view path,
             std::optional<std::string_view> expected)
    : code(code, r), location(std::allocator_arg, Allocator(r), location), instance_path(path, r) {
    if (expected) {
        expected_kind.emplace(*expected, r);
    }
}

Error::Error(Memory r, const Error& value)
    : Error(r,
            value.code,
            value.location,
            value.instance_path,
            value.expected_kind ? std::optional<std::string_view>(*value.expected_kind)
                                : std::nullopt) {}

Error::Error(Memory r, Error&& value) : Error(r, std::as_const(value)) {}

Json Error::to_wire(Memory r) const {
    Json::Object object(r);
    object.emplace("code", Json(r, code));
    Json::Array segments(r);
    for (const auto& segment : location.segments()) {
        if (segment.kind() == LocationSegment::Kind::Member) {
            segments.emplace_back(WireLocationSegment(std::allocator_arg,
                                                      Allocator(r),
                                                      std::get<String>(segment.data))
                                      .to_json(r));
            continue;
        }
        segments.emplace_back(WireLocationSegment(std::allocator_arg,
                                                  Allocator(r),
                                                  std::get<std::size_t>(segment.data))
                                  .to_json(r));
    }
    Json encoded(r);
    encoded.data = std::move(segments);
    object.emplace("location", std::move(encoded));
    object.emplace("instancePath", Json(r, instance_path));
    if (expected_kind) {
        object.emplace("expectedKind", Json(r, *expected_kind));
    }
    return Json(r, object);
}

String Error::to_string(Memory r) const {
    String result(code, r);
    result += " at ";
    result += instance_path;
    if (expected_kind) {
        result += " (expected ";
        result += *expected_kind;
        result += ')';
    }
    return result;
}
}

namespace teaql::entity_json::detail {
CallbackGuard::CallbackGuard(Memory destination, Memory model, Memory source, Memory schema) {
    const std::array resources{destination, model, source, schema};
    for (std::size_t index = 0; index < resources.size(); ++index) {
        if (resources[index] &&
            std::find(resources.begin(), resources.begin() + index, resources[index]) ==
                resources.begin() + index) {
            auto& arena = teaql::detail::ContextArena::from_memory(resources[index]);
            scopes_[index].attach(arena, nullptr, [](void*) noexcept {
                std::terminate();
            });
        }
    }
}

[[noreturn]] void fail(Memory r,
                       std::string_view code,
                       const ObjectLocation& location,
                       std::string_view path,
                       std::optional<std::string_view> expected) {
    throw Error(r, code, location, path, expected);
}

std::size_t profile_index(JsonFieldNamingProfile profile) {
    switch (profile) {
    case JsonFieldNamingProfile::CamelCase:
        return 0;
    case JsonFieldNamingProfile::SnakeCase:
        return 1;
    case JsonFieldNamingProfile::PascalCase:
        return 2;
    }
    throw std::invalid_argument("Invalid entity JSON naming profile");
}

bool reserved(std::string_view name) {
    for (auto candidate : {"_comment",
                           "_dirty_fields",
                           "_original_values",
                           "_is_new",
                           "_is_deleted",
                           "__load_state",
                           "__teaql_runtime_state"}) {
        if (candidate == name) {
            return true;
        }
    }
    return false;
}

String pointer(Memory r, std::string_view path, std::string_view key) {
    String result(path, r);
    result += '/';
    for (char character : key) {
        if (character == '~') {
            result += "~0";
            continue;
        }
        if (character == '/') {
            result += "~1";
            continue;
        }
        result += character;
    }
    return result;
}

const Schema& schema(const Model& model,
                     std::string_view name,
                     Memory r,
                     const ObjectLocation& location,
                     std::string_view path) {
    const auto& schemas = ModelAccess::schemas(model).values;
    auto found = schemas.find(name);
    if (found == schemas.end()) {
        fail(r, "WIRE_UNKNOWN_ENTITY", location, path);
    }
    return found->second;
}
}
