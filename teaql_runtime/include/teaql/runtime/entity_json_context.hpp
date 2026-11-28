#pragma once
#include <teaql/runtime/detail/context/declarations.hpp>
#include <teaql/runtime/entity_json.hpp>

namespace teaql::entity_json {
template <Entity T>
Result<T, Error> Model::deserialize(const UserContext& user_context,
                                    std::string_view payload,
                                    JsonFieldNamingProfile profile) const {
    auto r = user_context.memory_resource();
    using Output = Result<T, Error>;
    detail::CallbackGuard guard(r, memory_resource(), r, schema_memory_resource());
    auto value = decode_values(r, T::ENTITY_NAME, payload, profile);
    if (!value) {
        return Output::err(r, std::move(value).error());
    }
    auto hydrated = user_context.decode_json_entity<T>(value.value());
    if (!hydrated) {
        return Output::err(r, Error(r, "WIRE_ENTITY_HYDRATION", ObjectLocation::root(r), ""));
    }
    return Output::ok(r, std::move(hydrated).value());
}

template <Entity T>
Result<Vector<T>, Error> Model::deserialize_many(const UserContext& user_context,
                                                 std::string_view payload,
                                                 JsonFieldNamingProfile profile) const {
    auto r = user_context.memory_resource();
    using Output = Result<Vector<T>, Error>;
    detail::CallbackGuard guard(r, memory_resource(), r, schema_memory_resource());
    auto value = decode_values(r, T::ENTITY_NAME, payload, profile, true);
    if (!value) {
        return Output::err(r, std::move(value).error());
    }
    auto hydrated = user_context.decode_json_entities<T>(value.value());
    if (!hydrated) {
        return Output::err(r, Error(r, "WIRE_ENTITY_HYDRATION", ObjectLocation::root(r), ""));
    }
    return Output::ok(r, std::move(hydrated).value());
}
}

namespace teaql {
template <Entity T>
Result<String, entity_json::Error>
UserContext::encode_entity_json(const T& entity, JsonFieldNamingProfile profile) const {
    check_public();
    auto r = memory_resource();
    if (const auto* model = get_resource<entity_json::Model>()) {
        return model->serialize(r, entity, profile);
    }
    return Result<String, entity_json::Error>::err(
        r, entity_json::Error(r, "WIRE_MODEL_NOT_INSTALLED", ObjectLocation::root(r), ""));
}

template <Entity T>
Result<T, entity_json::Error>
UserContext::decode_entity_json(std::string_view payload, JsonFieldNamingProfile profile) const {
    check_public();
    auto r = memory_resource();
    if (const auto* model = get_resource<entity_json::Model>()) {
        return model->deserialize<T>(*this, payload, profile);
    }
    return Result<T, entity_json::Error>::err(
        r, entity_json::Error(r, "WIRE_MODEL_NOT_INSTALLED", ObjectLocation::root(r), ""));
}
}
