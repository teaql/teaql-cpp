#include <cpp_scalar_configuration_8_2_0.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/core/request_debug.hpp>
#endif
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace teaql;
using namespace cpp_scalar_configuration_8_2_0;

namespace {
const Json& field(const Json& value, std::string_view name) {
    const auto* object = std::get_if<Json::Object>(&value.data);
    if (!object) {
        throw std::runtime_error("A scalar observation must be an object");
    }
    const auto found = object->find(name);
    if (found == object->end()) {
        throw std::runtime_error("A scalar observation field is missing");
    }
    return found->second;
}

std::string_view text(const Json& value, std::string_view name) {
    const auto* result = std::get_if<String>(&field(value, name).data);
    if (!result) {
        throw std::runtime_error("A scalar observation field must be text");
    }
    return *result;
}

Json observed(Memory destination,
              UserContext& user_context,
              std::string_view payload,
              JsonFieldNamingProfile profile) {
    auto out = detail::model_json(destination);
    auto failed = [&](std::string_view phase, const entity_json::Error& error) {
        detail::model_put(out, "ok", false);
        detail::model_put(out, "phase", phase);
        detail::model_put(out, "value", Json(destination));
        detail::model_put(out, "text", Json(destination));
        detail::model_put(out, "wire", error.to_wire(destination));
        detail::model_put(out, "human", error.to_string(destination));
    };
    auto entity = user_context.decode_entity_json<ScalarProbe>(payload, profile);
    if (!entity) {
        failed("decode", entity.error());
        return out;
    }
    auto encoded = user_context.encode_entity_json(entity.value(), profile);
    if (!encoded) {
        failed("encode", encoded.error());
        return out;
    }
    auto parsed = Json::parse(destination, encoded.value());
    if (!parsed) {
        throw std::runtime_error("The scalar codec must emit valid JSON");
    }
    detail::model_put(out, "ok", true);
    detail::model_put(out, "phase", "roundtrip");
    detail::model_put(out, "value", parsed.value());
    detail::model_put(out, "text", encoded.value());
    detail::model_put(out, "wire", Json(destination));
    detail::model_put(out, "human", Json(destination));
    return out;
}

template <class Request>
void record(Json::Array& rows, Memory memory, std::string_view id, Request request) {
    auto row = detail::model_json(memory);
    detail::model_put(row, "id", id);
    detail::model_put(row, "selection", debug_string(memory, request.selection()));
    rows.emplace_back(std::move(row));
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        const auto* path = std::getenv("TEAQL_GENERATED_JSON_CASES");
        if (!path) {
            throw std::runtime_error("Bind the complete scalar observation corpus");
        }
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            throw std::runtime_error("Read the complete scalar observation corpus");
        }
        const std::string input((std::istreambuf_iterator<char>(file)), {});
        GlobalContext global;
        {
            auto report_user_context = global.make_user_context();
            auto memory = report_user_context->memory_resource();
            auto parsed = Json::parse(memory, input);
            if (!parsed) {
                throw std::runtime_error("Parse the complete scalar observation corpus");
            }
            const auto* cases = std::get_if<Json::Array>(&field(*parsed, "cases").data);
            if (!cases) {
                throw std::runtime_error("The scalar cases must be an array");
            }
            Json::Array rows(memory);
            for (const auto& fixture : *cases) {
                auto user_context = global.make_user_context();
                moduleWithCheckers(*user_context).apply_to(*user_context);
                const auto naming = text(fixture, "profile");
                const auto profile =
                    naming == "camel"   ? JsonFieldNamingProfile::CamelCase
                    : naming == "snake" ? JsonFieldNamingProfile::SnakeCase
                    : naming == "pascal"
                        ? JsonFieldNamingProfile::PascalCase
                        : throw std::runtime_error("Unknown scalar naming profile");
                auto row = detail::model_json(memory);
                detail::model_put(row, "id", text(fixture, "id"));
                detail::model_put(
                    row,
                    "result",
                    observed(memory, *user_context, text(fixture, "payload"), profile));
                rows.emplace_back(std::move(row));
            }
            module(*report_user_context).apply_to(*report_user_context);
            auto Q = report_user_context->queries<query_factory>();
            Json::Array queries(memory);
            record(queries, memory, "scalar/default", Q.scalarProbes());
            record(queries, memory, "scalar/self", Q.scalarProbes().selectSelf());
            record(queries, memory, "scalar/all", Q.scalarProbes().selectAll());
            record(queries, memory, "scalar/children", Q.scalarProbes().selectChildren());
            record(queries, memory, "scalar/any", Q.scalarProbes().selectAny());
            record(queries, memory, "tenant/default", Q.tenants());
            record(queries, memory, "tenant/self", Q.tenants().selectSelf());
            record(queries, memory, "tenant/all", Q.tenants().selectAll());
            record(queries, memory, "tenant/children", Q.tenants().selectChildren());
            record(queries, memory, "tenant/any", Q.tenants().selectAny());
            auto out = detail::model_json(memory);
            detail::model_put(out, "input", input);
            detail::model_put(out, "cases", rows);
            detail::model_put(out, "queries", queries);
            std::cout << out.dump(memory) << '\n';
        }
        if (global.live_user_bytes() != 0) {
            throw std::runtime_error("Scalar observations retained User Context memory");
        }
    } catch (...) {
        std::pmr::set_default_resource(previous);
        throw;
    }
    std::pmr::set_default_resource(previous);
}
