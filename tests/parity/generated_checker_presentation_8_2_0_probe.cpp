#include <cpp_checker_presentation.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace teaql;
using namespace cpp_checker_presentation;

namespace {
const Json& field(const Json& value, std::string_view key) {
    const auto& object = std::get<Json::Object>(value.data);
    auto found = object.find(key);
    if (found == object.end()) {
        throw std::runtime_error("A required generated presentation field is absent");
    }
    return found->second;
}

std::string_view text(const Json& value, std::string_view key) {
    return std::get<String>(field(value, key).data);
}

std::uint64_t integer(const Json& value) {
    if (auto* number = std::get_if<std::uint64_t>(&value.data)) {
        return *number;
    }
    return std::uint64_t(std::get<std::int64_t>(value.data));
}

Json object(Memory r) {
    return Json(r, Json::Object(r));
}

template <class T>
void put(Json& value, std::string_view key, const T& input) {
    auto r = value.memory_resource();
    std::get<Json::Object>(value.data).emplace(String(key, r), Json(r, input));
}

RuntimeModule& factory(UserContext& user_context, std::string_view name) {
    if (name == "module") {
        return module(user_context);
    }
    if (name == "with_checkers") {
        return moduleWithCheckers(user_context);
    }
    if (name == "with_behaviors") {
        return moduleWithBehaviors(user_context);
    }
    if (name == "with_behaviors_and_checkers") {
        return moduleWithBehaviorsAndCheckers(user_context);
    }
    throw std::runtime_error("Unknown generated module factory");
}

Json findings(Memory destination, const UserContext& user_context, const Json& corpus) {
    auto r = user_context.memory_resource();
    Json::Array out(destination);
    for (const auto& input : std::get<Json::Array>(field(corpus, "findings").data)) {
        auto location = ObjectLocation::root(r);
        for (const auto& segment : std::get<Json::Array>(field(input, "path").data)) {
            if (auto* name = std::get_if<String>(&segment.data)) {
                location.member(*name);
            } else {
                location.element(std::size_t(integer(segment)));
            }
        }
        auto name = text(input, "rule");
        if (name != "required" && name != "min_string_length") {
            throw std::runtime_error("Unknown generated finding rule");
        }
        CheckResult result(std::allocator_arg,
                           Allocator(r),
                           name == "required" ? CheckRule::Required : CheckRule::MinStringLength,
                           std::move(location));
        const auto& values = std::get<Json::Object>(input.data);
        if (auto found = values.find("input"); found != values.end()) {
            result.input_value.emplace(r, std::get<String>(found->second.data));
        }
        if (auto found = values.find("system"); found != values.end()) {
            result.system_value.emplace(r, integer(found->second));
        }
        CheckResults results(r);
        results.emplace_back(std::move(result));
        user_context.translate_check_results_from(text(input, "origin"), results);
        const auto& rendered = results.front();
        auto row = object(destination);
        put(row, "id", text(input, "id"));
        put(row, "human", rendered.to_string(r));
        put(row, "debug", debug_string(r, rendered));
        Json::Array wire(destination);
        for (auto profile : {JsonFieldNamingProfile::CamelCase,
                             JsonFieldNamingProfile::SnakeCase,
                             JsonFieldNamingProfile::PascalCase}) {
            wire.emplace_back(rendered.to_wire(destination, profile).to_json(destination));
        }
        put(row, "wire", wire);
        out.emplace_back(std::move(row));
    }
    return Json(destination, std::move(out));
}

Json observe(GlobalContext& global, Memory destination, const Json& corpus, const Json& scene) {
    auto user_context = global.make_user_context();
    auto reference =
        user_context->make_ref<RuntimeModule>(factory(*user_context, text(scene, "factory")));
    auto& generated = user_context->get(reference);
    std::unique_ptr<UserContext> next_user_context;
    auto* execution_context = user_context.get();
    if (text(scene, "assembly") == "apply") {
        generated.apply_to(*user_context);
    } else if (text(scene, "assembly") == "into_context") {
        next_user_context = generated.into_context(global);
        execution_context = next_user_context.get();
    } else {
        throw std::runtime_error("Unknown generated module assembly");
    }
    if (!execution_context->set_language_code(text(scene, "language"))) {
        throw std::runtime_error("The configured finding language must be supported");
    }
    auto out = object(destination);
    put(out, "id", text(scene, "id"));
    put(out, "before", findings(destination, *execution_context, corpus));
    user_context->destroy(reference);
    put(out, "afterDrop", findings(destination, *execution_context, corpus));
    return out;
}

Json retained(GlobalContext& global, Memory destination, const Json& corpus) {
    auto user_context = global.make_user_context();
    auto reference = user_context->make_global<RuntimeModule>(module(*user_context));
    user_context.reset();
    auto next_user_context = global.make_user_context();
    auto rebound = next_user_context->rebind_global(reference);
    next_user_context->get(rebound).apply_to(*next_user_context);
    next_user_context->destroy(rebound);
    Json::Array out(destination);
    for (auto language : {"en", "fr", "zh-CN", "ja"}) {
        if (!next_user_context->set_language_code(language)) {
            throw std::runtime_error("The retained finding language must be supported");
        }
        auto row = object(destination);
        put(row, "language", language);
        put(row, "findings", findings(destination, *next_user_context, corpus));
        out.emplace_back(std::move(row));
    }
    return Json(destination, std::move(out));
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    {
        auto r = user_context->memory_resource();
        auto* path = std::getenv("TEAQL_GENERATED_CHECKER_PRESENTATION_CASES");
        if (!path) {
            throw std::runtime_error("Require the complete generated presentation corpus");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(r);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto parsed = Json::parse(r, input);
        if (!parsed) {
            throw std::runtime_error("The generated presentation corpus must parse");
        }
        const auto& corpus = parsed.value();
        auto out = object(r);
        put(out, "input", input);
        Json::Array cases(r);
        for (const auto& scene : std::get<Json::Array>(field(corpus, "cases").data)) {
            try {
                cases.emplace_back(observe(global, r, corpus, scene));
            } catch (...) {
                std::cerr << "Generated presentation scene: " << text(scene, "id") << '\n';
                throw;
            }
        }
        put(out, "cases", cases);
        put(out, "retained", retained(global, r, corpus));
        std::cout << out.dump(r) << '\n';
    }
    user_context.reset();
    if (global.live_user_bytes() != 0) {
        throw std::runtime_error("Generated presentation retained User blocks after close");
    }
}
