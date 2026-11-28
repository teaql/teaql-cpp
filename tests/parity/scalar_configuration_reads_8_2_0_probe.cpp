#include <cpp_scalar_configuration_8_2_0.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace teaql;
using namespace cpp_scalar_configuration_8_2_0;

namespace {
const Json& field(const Json& value, std::string_view name) {
    const auto* object = std::get_if<Json::Object>(&value.data);
    if (!object) {
        throw std::runtime_error("A scalar read fixture must be an object");
    }
    const auto found = object->find(name);
    if (found == object->end()) {
        throw std::runtime_error("A scalar read fixture field is missing");
    }
    return found->second;
}

std::string_view text(const Json& value, std::string_view name) {
    const auto* result = std::get_if<String>(&field(value, name).data);
    if (!result) {
        throw std::runtime_error("A scalar read fixture field must be text");
    }
    return *result;
}

template <class T>
Json typed_json(Memory memory, const T& value) {
    if constexpr (std::same_as<T, Decimal> || std::same_as<T, Date>) {
        return Json(memory, value.to_string(memory));
    } else if constexpr (std::same_as<T, Timestamp>) {
        return Json(memory, value.as_millis());
    } else if constexpr (std::same_as<T, Json>) {
        return Json(std::allocator_arg, Allocator(memory), value);
    } else {
        return Json(memory, value);
    }
}

template <class T>
Json typed_json(Memory memory, const std::optional<T>& value) {
    return value ? typed_json(memory, *value) : Json(memory);
}

template <auto Getter>
Json evaluate(Memory memory, const ScalarProbe& entity) {
    auto expression = E::scalarProbe(entity);
    auto result = (expression.*Getter)().tryEval();
    auto out = detail::model_json(memory);
    detail::model_put(out, "ok", result.isOk());
    detail::model_put(out,
                      "value",
                      result.isOk() && result.value() ? typed_json(memory, *result.value())
                                                      : Json(memory));
    detail::model_put(out,
                      "wire",
                      result.isErr() ? result.error().to_wire(memory).to_json(memory)
                                     : Json(memory));
    detail::model_put(out,
                      "human",
                      result.isErr() ? Json(memory, result.error().to_string(memory))
                                     : Json(memory));
    return out;
}

using Reader = Json (*)(Memory, const ScalarProbe&);
constexpr std::array<std::pair<std::string_view, Reader>, 30> readers{{
    {"plain_text", evaluate<&ScalarProbeExpression::getPlainText>},
    {"optional_plain_text", evaluate<&ScalarProbeExpression::getOptionalPlainText>},
    {"large_text", evaluate<&ScalarProbeExpression::getLargeText>},
    {"optional_large_text", evaluate<&ScalarProbeExpression::getOptionalLargeText>},
    {"secret_text", evaluate<&ScalarProbeExpression::getSecretText>},
    {"optional_secret_text", evaluate<&ScalarProbeExpression::getOptionalSecretText>},
    {"unique_text", evaluate<&ScalarProbeExpression::getUniqueText>},
    {"optional_unique_text", evaluate<&ScalarProbeExpression::getOptionalUniqueText>},
    {"integer_value", evaluate<&ScalarProbeExpression::getIntegerValue>},
    {"optional_integer_value", evaluate<&ScalarProbeExpression::getOptionalIntegerValue>},
    {"long_value", evaluate<&ScalarProbeExpression::getLongValue>},
    {"optional_long_value", evaluate<&ScalarProbeExpression::getOptionalLongValue>},
    {"float_value", evaluate<&ScalarProbeExpression::getFloatValue>},
    {"optional_float_value", evaluate<&ScalarProbeExpression::getOptionalFloatValue>},
    {"double_value", evaluate<&ScalarProbeExpression::getDoubleValue>},
    {"optional_double_value", evaluate<&ScalarProbeExpression::getOptionalDoubleValue>},
    {"decimal_value", evaluate<&ScalarProbeExpression::getDecimalValue>},
    {"optional_decimal_value", evaluate<&ScalarProbeExpression::getOptionalDecimalValue>},
    {"bool_value", evaluate<&ScalarProbeExpression::getBoolValue>},
    {"optional_bool_value", evaluate<&ScalarProbeExpression::getOptionalBoolValue>},
    {"json_value", evaluate<&ScalarProbeExpression::getJsonValue>},
    {"optional_json_value", evaluate<&ScalarProbeExpression::getOptionalJsonValue>},
    {"date_value", evaluate<&ScalarProbeExpression::getDateValue>},
    {"optional_date_value", evaluate<&ScalarProbeExpression::getOptionalDateValue>},
    {"time_value", evaluate<&ScalarProbeExpression::getTimeValue>},
    {"optional_time_value", evaluate<&ScalarProbeExpression::getOptionalTimeValue>},
    {"timestamp_value", evaluate<&ScalarProbeExpression::getTimestampValue>},
    {"optional_timestamp_value", evaluate<&ScalarProbeExpression::getOptionalTimestampValue>},
    {"created_at", evaluate<&ScalarProbeExpression::getCreatedAt>},
    {"updated_at", evaluate<&ScalarProbeExpression::getUpdatedAt>},
}};

Json observe(Memory destination, UserContext& user_context, const Json& fixture) {
    const auto naming = text(fixture, "profile");
    const auto profile = naming == "camel"   ? JsonFieldNamingProfile::CamelCase
                         : naming == "snake" ? JsonFieldNamingProfile::SnakeCase
                         : naming == "pascal"
                             ? JsonFieldNamingProfile::PascalCase
                             : throw std::runtime_error("Unknown scalar naming profile");
    auto out = detail::model_json(destination);
    detail::model_put(out, "id", text(fixture, "id"));
    auto decoded = user_context.decode_entity_json<ScalarProbe>(text(fixture, "payload"), profile);
    detail::model_put(out, "ok", decoded.is_ok());
    if (!decoded) {
        auto error = detail::model_json(destination);
        detail::model_put(error, "wire", decoded.error().to_wire(destination));
        detail::model_put(error, "human", decoded.error().to_string(destination));
        detail::model_put(out, "error", error);
        detail::model_put(out, "loaded", Json(destination));
        detail::model_put(out, "read", Json(destination));
        detail::model_put(out, "values", Json(destination));
        detail::model_put(out, "findings", Json::Array(destination));
        return out;
    }
    auto& entity = decoded.value();
    detail::model_put(out, "error", Json(destination));
    const auto name = text(fixture, "field");
    detail::model_put(out, "loaded", entity.is_loaded(name));
    const auto reader = std::find_if(readers.begin(), readers.end(), [&](const auto& entry) {
        return entry.first == name;
    });
    if (reader == readers.end()) {
        throw std::runtime_error("Unknown declared scalar field");
    }
    detail::model_put(out, "read", reader->second(destination, entity));
    auto memory = user_context.memory_resource();
    EntityValues values(std::allocator_arg, Allocator(memory), std::move(entity).into_values());
    auto& checker = user_context.make<ScalarProbeChecker>();
    auto location = ObjectLocation::root(memory).member("scalar_probe_list").element(2);
    CheckResults findings(memory);
    checker.check_fixed_values(user_context, values, location, findings);
    auto named = detail::model_json(destination);
    for (const auto& [key, value] : values.named_entries()) {
        detail::model_put(named, key, value.to_json_value(destination));
    }
    detail::model_put(out, "values", named);
    Json::Array results(destination);
    for (const auto& finding : findings) {
        results.emplace_back(
            finding.to_wire(destination, JsonFieldNamingProfile::CamelCase).to_json(destination));
    }
    detail::model_put(out, "findings", results);
    return out;
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        const auto* path = std::getenv("TEAQL_GENERATED_JSON_CASES");
        if (!path) {
            throw std::runtime_error("Bind the complete scalar read corpus");
        }
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            throw std::runtime_error("Read the complete scalar read corpus");
        }
        const std::string input((std::istreambuf_iterator<char>(file)), {});
        GlobalContext global;
        {
            auto report_user_context = global.make_user_context();
            auto memory = report_user_context->memory_resource();
            auto parsed = Json::parse(memory, input);
            if (!parsed) {
                throw std::runtime_error("Parse the complete scalar read corpus");
            }
            const auto* cases = std::get_if<Json::Array>(&field(*parsed, "cases").data);
            if (!cases) {
                throw std::runtime_error("The scalar read cases must be an array");
            }
            Json::Array rows(memory);
            for (const auto& fixture : *cases) {
                auto user_context = global.make_user_context();
                moduleWithCheckers(*user_context).apply_to(*user_context);
                rows.emplace_back(observe(memory, *user_context, fixture));
                if (!user_context->sql_logs().empty()) {
                    throw std::runtime_error("Scalar E reads must not issue SQL");
                }
            }
            auto& checker = report_user_context->make<ScalarProbeChecker>();
            Json::Array managed(memory);
            for (auto name : checker.managed_context_fields()) {
                managed.emplace_back(Json(memory, name));
            }
            auto out = detail::model_json(memory);
            detail::model_put(out, "input", input);
            detail::model_put(out, "managed", managed);
            detail::model_put(out, "cases", rows);
            std::cout << out.dump(memory) << '\n';
        }
        if (global.live_user_bytes() != 0) {
            throw std::runtime_error("Scalar reads retained User Context memory");
        }
    } catch (...) {
        std::pmr::set_default_resource(previous);
        throw;
    }
    std::pmr::set_default_resource(previous);
}
