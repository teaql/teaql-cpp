#include <cpp_native_metadata.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace teaql;
using namespace cpp_native_metadata;

namespace {
template <Entity T>
Json observed(Memory destination,
              UserContext& user_context,
              std::string_view payload,
              JsonFieldNamingProfile profile) {
    auto out = detail::model_json(destination);
    auto failed = [&](std::string_view phase, const entity_json::Error& error) {
        detail::model_put(out, "ok", false);
        detail::model_put(out, "phase", phase);
        detail::model_put(out, "values", Json(destination));
        detail::model_put(out, "texts", Json(destination));
        detail::model_put(out, "wire", error.to_wire(destination));
        detail::model_put(out, "human", error.to_string(destination));
    };
    auto& model = generatedEntityJsonModel(user_context);
    auto entities = model.deserialize_many<T>(user_context, payload, profile);
    if (!entities) {
        failed("decode", entities.error());
        return out;
    }
    Json::Array values(destination);
    Json::Array texts(destination);
    for (const auto& entity : entities.value()) {
        auto encoded = user_context.encode_entity_json(entity, profile);
        if (!encoded) {
            failed("encode", encoded.error());
            return out;
        }
        auto value = Json::parse(destination, encoded.value());
        if (!value) {
            throw std::runtime_error("The strict batch codec must emit valid JSON");
        }
        values.emplace_back(std::move(*value));
        texts.emplace_back(encoded.value());
    }
    detail::model_put(out, "ok", true);
    detail::model_put(out, "phase", "roundtrip");
    detail::model_put(out, "values", values);
    detail::model_put(out, "texts", texts);
    detail::model_put(out, "wire", Json(destination));
    detail::model_put(out, "human", Json(destination));
    return out;
}

const Json& field(const Json& value, std::string_view name) {
    const auto* object = std::get_if<Json::Object>(&value.data);
    if (!object) {
        throw std::runtime_error("A generated JSON fixture must be an object");
    }
    const auto found = object->find(name);
    if (found == object->end()) {
        throw std::runtime_error("A generated JSON fixture field is missing");
    }
    return found->second;
}

std::string_view text(const Json& value, std::string_view name) {
    const auto* result = std::get_if<String>(&field(value, name).data);
    if (!result) {
        throw std::runtime_error("A generated JSON fixture field must be text");
    }
    return *result;
}

Json mappings(Memory destination, const GeneratedWireFieldMappings& input) {
    auto out = detail::model_json(destination);
    for (const auto& [entity, fields] : input) {
        auto row = detail::model_json(destination);
        for (const auto& [canonical, spelling] : fields) {
            detail::model_put(row, canonical, spelling);
        }
        detail::model_put(out, entity, row);
    }
    return out;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    const auto* filename = std::getenv("TEAQL_GENERATED_JSON_BATCH_CASES");
    if (!filename) {
        throw std::runtime_error("Set the owned generated JSON fixture input");
    }
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Open the complete generated JSON fixture");
    }
    const std::string input((std::istreambuf_iterator<char>(file)),
                            std::istreambuf_iterator<char>());
    GlobalContext global;
    auto report_user_context = global.make_user_context();
    auto r = report_user_context->memory_resource();
    auto parsed = Json::parse(r, input);
    if (!parsed) {
        throw std::runtime_error("Parse the complete generated JSON fixture");
    }
    const auto* cases = std::get_if<Json::Array>(&field(*parsed, "cases").data);
    if (!cases) {
        throw std::runtime_error("Generated JSON fixture cases must be an array");
    }
    Json::Array rows(r);
    for (const auto& fixture : *cases) {
        auto user_context = global.make_user_context();
        const auto mode = text(fixture, "module");
        if (mode == "plain") {
            module(*user_context).apply_to(*user_context);
        } else if (mode == "checkers") {
            moduleWithCheckers(*user_context).apply_to(*user_context);
        } else if (mode == "behaviors") {
            moduleWithBehaviors(*user_context).apply_to(*user_context);
        } else if (mode == "both") {
            moduleWithBehaviorsAndCheckers(*user_context).apply_to(*user_context);
        } else if (mode != "missing") {
            throw std::runtime_error("Unknown fixture module");
        }
        const auto naming = text(fixture, "profile");
        const auto profile = naming == "camel"   ? JsonFieldNamingProfile::CamelCase
                             : naming == "snake" ? JsonFieldNamingProfile::SnakeCase
                             : naming == "pascal"
                                 ? JsonFieldNamingProfile::PascalCase
                                 : throw std::runtime_error("Unknown fixture profile");
        const auto payload = text(fixture, "payload");
        const auto entity = text(fixture, "entity");
        auto result = entity == "School"    ? observed<School>(r, *user_context, payload, profile)
                      : entity == "Academy" ? observed<Academy>(r, *user_context, payload, profile)
                      : entity == "ResearchAcademy"
                          ? observed<ResearchAcademy>(r, *user_context, payload, profile)
                      : entity == "Platform"
                          ? observed<Platform>(r, *user_context, payload, profile)
                      : entity == "SchoolProfile"
                          ? observed<SchoolProfile>(r, *user_context, payload, profile)
                          : throw std::runtime_error("Unknown fixture entity");
        auto row = detail::model_json(r);
        detail::model_put(row, "id", text(fixture, "id"));
        detail::model_put(row, "result", result);
        rows.emplace_back(std::move(row));
    }
    auto out = detail::model_json(r);
    detail::model_put(out, "input", input);
    const auto profile = generatedJsonFieldNamingProfile();
    detail::model_put(out,
                      "defaultProfile",
                      profile == JsonFieldNamingProfile::CamelCase   ? "CamelCase"
                      : profile == JsonFieldNamingProfile::SnakeCase ? "SnakeCase"
                                                                     : "PascalCase");
    detail::model_put(
        out, "mappings", mappings(r, generatedWireFieldMappings(*report_user_context)));
    detail::model_put(out, "aliases", mappings(r, generatedWireFieldAliases(*report_user_context)));
    detail::model_put(out, "cases", rows);
    std::cout << out.dump(r) << '\n';
}
