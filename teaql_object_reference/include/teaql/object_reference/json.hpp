#pragma once
#include <teaql/object_reference/runtime.hpp>
#include <teaql/runtime/detail/entity_json.hpp>
#include <teaql/runtime/entity_json_context.hpp>

namespace teaql::object_reference {
using Profile = JsonFieldNamingProfile;
using MappingError = entity_json::Error;
enum class InputMode { ExistingOnly, CreateOnly, CreateOrExisting };
using InputPolicy = InputMode (*)(std::string_view type, std::string_view instance_path);

inline InputMode existing_only(std::string_view, std::string_view) {
    return InputMode::ExistingOnly;
}

// Attach original model names to generated definitions without editing generated sources.
using TypeName = std::pair<std::string_view, std::string_view>;
Result<entity_json::Model, MappingError>
with_ksml_types(Memory destination, const entity_json::Model&, std::span<const TypeName> names);

namespace detail {
String instance_path(Memory, const ObjectLocation&);
void check_schema(const entity_json::detail::Schema&, const ObjectLocation&, std::string_view path);
const entity_json::Model& binding(const UserContext&, const ObjectLocation&, std::string_view path);
Json write_record(const UserContext&,
                  const entity_json::Model&,
                  std::string_view type,
                  const Record&,
                  Profile,
                  const ObjectLocation&,
                  std::string_view path,
                  std::size_t depth,
                  std::size_t& budget,
                  bool is_new = false,
                  const ObjectReferenceIdentity* extended = nullptr);
Json read_values(const UserContext&,
                 const entity_json::Model&,
                 std::string_view type,
                 std::string_view payload,
                 Profile,
                 InputPolicy,
                 bool many,
                 const ObjectLocation&,
                 std::string_view path);

template <Entity T>
Json write_entity(const UserContext& user_context,
                  const entity_json::Model& model,
                  const T& entity,
                  Profile profile,
                  const ObjectLocation& at,
                  std::string_view path,
                  std::size_t& budget) {
    auto r = user_context.memory_resource();
    entity_json::detail::CallbackGuard guard(
        r,
        model.memory_resource(),
        entity.memory_resource(),
        entity_json::detail::ModelAccess::schemas(model).memory_resource());
    const auto limits = entity_json::detail::ModelAccess::limits(model);
    auto traversal = EntityJsonTraversal::for_strict_wire(r, limits.max_depth, budget, true);
    std::optional<Record> record;
    if constexpr (requires { entity.borrowed_json_values(r, traversal); }) {
        record = entity.borrowed_json_values(r, traversal);
    }
    if (auto failure = traversal.failure()) {
        auto code = *failure == EntityJsonTraversalError::Cycle   ? "WIRE_ENTITY_CYCLE"
                    : *failure == EntityJsonTraversalError::Limit ? "WIRE_JSON_LIMIT"
                                                                  : "WIRE_FIELD_COLLISION";
        entity_json::detail::fail(r, code, at, path);
    }
    if (!record) {
        entity_json::detail::fail(r, "WIRE_ENTITY_CARRIER_REQUIRED", at, path);
    }
    const ObjectReferenceIdentity* extended = nullptr;
    if constexpr (std::derived_from<T, ObjectReferenceIdentity>) {
        extended = &entity;
    }
    return write_record(user_context,
                        model,
                        T::ENTITY_NAME,
                        *record,
                        profile,
                        at,
                        path,
                        0,
                        budget,
                        entity.is_new(),
                        extended);
}

template <class Build>
Result<String, MappingError>
encode(const UserContext& user_context, const ObjectLocation& location, Build&& build) {
    auto r = user_context.memory_resource();
    using Output = Result<String, MappingError>;
    try {
        const auto at = teaql::detail::clone_in(r, location);
        auto path = instance_path(r, at);
        const auto& model = binding(user_context, at, path);
        const auto limits = entity_json::detail::ModelAccess::limits(model);
        auto budget = limits.max_nodes;
        auto encoded = build(model, budget, at, path).dump(r);
        if (encoded.size() > limits.max_bytes) {
            entity_json::detail::fail(r, "WIRE_JSON_LIMIT", at, path);
        }
        return Output::ok(r, std::move(encoded));
    } catch (MappingError& error) {
        return Output::err(r, std::move(error));
    }
}
}

template <Entity T>
Result<String, MappingError> write_at(const UserContext& user_context,
                                      const T& entity,
                                      const ObjectLocation& location,
                                      Profile profile = Profile::CamelCase) {
    return detail::encode(user_context,
                          location,
                          [&](const auto& model,
                              std::size_t& budget,
                              const ObjectLocation& at,
                              std::string_view base_path) {
                              return detail::write_entity(
                                  user_context, model, entity, profile, at, base_path, budget);
                          });
}

template <Entity T>
Result<String, MappingError> write_many_at(const UserContext& user_context,
                                           std::span<const T> items,
                                           const ObjectLocation& location,
                                           Profile profile = Profile::CamelCase) {
    auto r = user_context.memory_resource();
    return detail::encode(
        user_context,
        location,
        [&](const auto& model,
            std::size_t& budget,
            const ObjectLocation& at,
            std::string_view base_path) {
            auto& schema = entity_json::detail::schema(model, T::ENTITY_NAME, r, at, base_path);
            detail::check_schema(schema, at, base_path);
            if (budget == 0) {
                entity_json::detail::fail(r, "WIRE_JSON_LIMIT", at, base_path);
            }
            --budget;
            Json::Array array(r);
            for (std::size_t i = 0; i < items.size(); ++i) {
                auto path = entity_json::detail::pointer(r, base_path, Json(r, i).dump(r));
                array.emplace_back(detail::write_entity(user_context,
                                                        model,
                                                        items[i],
                                                        profile,
                                                        teaql::detail::clone_in(r, at).element(i),
                                                        path,
                                                        budget));
            }
            Json out(r);
            out.data = std::move(array);
            return out;
        });
}

template <Entity T, bool Many>
auto read_typed(const UserContext& user_context,
                std::string_view payload,
                const ObjectLocation& location,
                InputPolicy policy,
                Profile profile) {
    auto r = user_context.memory_resource();
    using Output = Result<std::conditional_t<Many, Vector<T>, T>, MappingError>;
    try {
        const auto at = teaql::detail::clone_in(r, location);
        const auto path = detail::instance_path(r, at);
        const auto& model = detail::binding(user_context, at, path);
        auto value = detail::read_values(
            user_context, model, T::ENTITY_NAME, payload, profile, policy, Many, at, path);
        auto hydrated = [&] {
            if constexpr (Many) {
                return user_context.decode_json_entities<T>(value);
            }
            if constexpr (!Many) {
                return user_context.decode_json_entity<T>(value);
            }
        }();
        if (!hydrated) {
            entity_json::detail::fail(r, "WIRE_ENTITY_HYDRATION", at, path);
        }
        return Output::ok(r, std::move(hydrated).value());
    } catch (MappingError& error) {
        return Output::err(r, std::move(error));
    }
}

template <Entity T>
Result<T, MappingError> read(const UserContext& user_context,
                             std::string_view payload,
                             InputPolicy policy = existing_only,
                             Profile profile = Profile::CamelCase) {
    return read_typed<T, false>(user_context,
                                payload,
                                ObjectLocation::root(user_context.memory_resource()),
                                policy,
                                profile);
}

template <Entity T>
Result<Vector<T>, MappingError> read_many(const UserContext& user_context,
                                          std::string_view payload,
                                          InputPolicy policy = existing_only,
                                          Profile profile = Profile::CamelCase) {
    return read_typed<T, true>(user_context,
                               payload,
                               ObjectLocation::root(user_context.memory_resource()),
                               policy,
                               profile);
}

template <Entity T>
Result<T, MappingError> read_at(const UserContext& user_context,
                                std::string_view payload,
                                const ObjectLocation& at,
                                InputPolicy policy = existing_only,
                                Profile profile = Profile::CamelCase) {
    return read_typed<T, false>(user_context, payload, at, policy, profile);
}

template <Entity T>
Result<Vector<T>, MappingError> read_many_at(const UserContext& user_context,
                                             std::string_view payload,
                                             const ObjectLocation& at,
                                             InputPolicy policy = existing_only,
                                             Profile profile = Profile::CamelCase) {
    return read_typed<T, true>(user_context, payload, at, policy, profile);
}

template <Entity T>
Result<String, MappingError>
write(const UserContext& user_context, const T& entity, Profile profile = Profile::CamelCase) {
    return write_at(
        user_context, entity, ObjectLocation::root(user_context.memory_resource()), profile);
}

template <Entity T>
Result<String, MappingError> write_many(const UserContext& user_context,
                                        std::span<const T> items,
                                        Profile profile = Profile::CamelCase) {
    return write_many_at(
        user_context, items, ObjectLocation::root(user_context.memory_resource()), profile);
}
}
