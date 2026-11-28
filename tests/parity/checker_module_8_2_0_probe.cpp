#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <charconv>
#include <limits>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <variant>

#if defined(TEAQL_CHECKER_RENDERING_MODULE)
import teaql_runtime;
#else
#include <teaql/runtime.hpp>
#endif

using namespace teaql;
using namespace teaql::checker_messages;

namespace {
Json object(Memory r) {
    Json out(r);
    out.data.emplace<Json::Object>(r);
    return out;
}

template <class T>
void put(Json& out, std::string_view key, T&& value) {
    auto r = out.memory_resource();
    std::get<Json::Object>(out.data).emplace(String(key, r), Json(r, std::forward<T>(value)));
}

const Json& field(const Json& value, std::string_view key) {
    auto& map = std::get<Json::Object>(value.data);
    auto found = map.find(key);
    if (found == map.end()) {
        throw std::runtime_error("Missing rendering fixture field");
    }
    return found->second;
}

const Json* maybe(const Json& value, std::string_view key) {
    auto& map = std::get<Json::Object>(value.data);
    auto found = map.find(key);
    return found == map.end() ? nullptr : &found->second;
}

std::string_view text(const Json& value, std::string_view key) {
    return std::get<String>(field(value, key).data);
}

std::optional<std::string_view> optional_text(const Json& value, std::string_view key) {
    auto* raw = maybe(value, key);
    auto* string = raw ? std::get_if<String>(&raw->data) : nullptr;
    return string ? std::optional<std::string_view>(*string) : std::nullopt;
}

std::int64_t integer(const Json& value) {
    if (auto* n = std::get_if<std::int64_t>(&value.data)) {
        return *n;
    }
    return std::int64_t(std::get<std::uint64_t>(value.data));
}

std::optional<Value> read_value(Memory r, const Json& input) {
    auto kind = text(input, "kind");
    const auto& raw = field(input, "value");
    if (kind == "absent") {
        return {};
    }
    if (kind == "null") {
        return Value(r);
    }
    if (kind == "typed_null") {
        return Value(r, TypedNull{DataType::Text});
    }
    if (kind == "text") {
        return Value(r, std::get<String>(raw.data));
    }
    if (kind == "i64") {
        return Value(r, integer(raw));
    }
    if (kind == "u64") {
        return Value(r, std::uint64_t(integer(raw)));
    }
    if (kind == "bool") {
        return Value(r, std::get<bool>(raw.data));
    }
    if (kind == "f64") {
        double number = 0;
        if (auto* s = std::get_if<String>(&raw.data)) {
            number = *s == "NaN"   ? std::numeric_limits<double>::quiet_NaN()
                     : *s == "inf" ? std::numeric_limits<double>::infinity()
                                   : -std::numeric_limits<double>::infinity();
        } else if (auto* n = std::get_if<double>(&raw.data)) {
            number = *n;
        } else {
            number = double(integer(raw));
        }
        return Value(r, number);
    }
    if (kind == "decimal") {
        return Value(r, Decimal::parse(std::get<String>(raw.data)).value());
    }
    if (kind == "date") {
        return Value(r, Date::parse(std::get<String>(raw.data)).value());
    }
    if (kind == "timestamp") {
        return Value(r, Timestamp(integer(raw)));
    }
    if (kind == "json") {
        return Value(r, raw);
    }
    if (kind == "binary") {
        Value::Binary bytes(r);
        for (const auto& byte : std::get<Json::Array>(raw.data)) {
            bytes.emplace_back(std::uint8_t(integer(byte)));
        }
        return Value(r, bytes);
    }
    if (kind == "list") {
        Value::List values(r);
        for (const auto& child : std::get<Json::Array>(raw.data)) {
            values.emplace_back(*read_value(r, child));
        }
        return Value(r, values);
    }
    if (kind == "object") {
        Value::Object values(r);
        for (const auto& [key, child] : std::get<Json::Object>(raw.data)) {
            values.emplace(String(key, r), *read_value(r, child));
        }
        return Value(r, values);
    }
    throw std::runtime_error("Unknown typed rendering value");
}

CheckRule rule(std::string_view input) {
    for (auto value : {CheckRule::Required,
                       CheckRule::InvalidType,
                       CheckRule::Min,
                       CheckRule::Max,
                       CheckRule::MinStringLength,
                       CheckRule::MaxStringLength,
                       CheckRule::ContextRootMissing,
                       CheckRule::ContextRootMismatch,
                       CheckRule::InvalidDeletionState,
                       CheckRule::InvalidVersionState,
                       CheckRule::VersionExhausted}) {
        if (wire_id(value) == input) {
            return value;
        }
    }
    throw std::runtime_error("Unknown rendering rule");
}

ObjectLocation location(Memory r, const Json& input) {
    auto out = ObjectLocation::root(r);
    for (const auto& part : std::get<Json::Array>(input.data)) {
        if (auto* name = std::get_if<String>(&part.data)) {
            out.member(*name);
        } else {
            out.element(std::size_t(integer(part)));
        }
    }
    return out;
}

CheckResult finding(Memory r, const Json& input) {
    CheckResult out(std::allocator_arg,
                    Allocator(r),
                    rule(text(input, "rule")),
                    location(r, field(input, "path")));
    out.input_value = read_value(r, field(input, "input"));
    out.system_value = read_value(r, field(input, "system"));
    if (auto message = optional_text(input, "message")) {
        out.with_message(*message);
    }
    if (auto owner = optional_text(input, "entity")) {
        out.with_entity_type(*owner);
    }
    if (auto source = optional_text(input, "sourcePath")) {
        out.with_source_instance_path(*source);
    }
    return out;
}

Json wire(Memory r, const CheckResults& results) {
    Json::Array rows(r);
    for (const auto& item : results) {
        auto out = object(r);
        put(out, "human", item.to_string(r));
        put(out, "debug", debug_string(r, item));
        Json::Array values(r);
        for (auto profile : {JsonFieldNamingProfile::CamelCase,
                             JsonFieldNamingProfile::SnakeCase,
                             JsonFieldNamingProfile::PascalCase}) {
            values.emplace_back(item.to_wire(r, profile).to_json(r));
        }
        put(out, "wire", values);
        rows.emplace_back(std::move(out));
    }
    return Json(r, rows);
}

class Recorder final : public CheckerMessageRenderer {
public:
    using allocator_type = Allocator;

    Recorder(std::allocator_arg_t, Allocator, Json::Array& calls) : calls_(calls) {}

    Result<CheckerMessageOutput, CheckerMessageRenderError>
    render(Memory r, const CheckerMessageRequest& request) const override {
        auto call = object(r);
        put(call, "revision", request.presentation.model_revision());
        put(call, "language", language_code(request.selection.language));
        auto shape = request.presentation.shape();
        put(call,
            "shape",
            shape == MessageShape::One   ? "One"
            : shape == MessageShape::Two ? "Two"
                                         : "Deep");
        auto arguments = object(r);
        for (const auto& [key, value] : request.safe_arguments) {
            put(arguments, key, value);
        }
        put(call, "arguments", arguments);
        put(call, "selected", request.selection.render(r, request.safe_arguments));
        calls_.emplace_back(std::move(call));
        StandardCheckerMessageRenderer standard(std::allocator_arg, Allocator(r));
        return standard.render(r, request);
    }

private:
    Json::Array& calls_;
};

CheckerPresentationModel model(Memory r, const Json& corpus, std::string_view key) {
    if (key == "merged") {
        auto base = model(r, corpus, "base");
        auto extra = model(r, corpus, "extra");
        auto merged = base.merge(extra);
        if (!merged) {
            throw std::runtime_error("The explicit module model merge must succeed");
        }
        return std::move(merged).value();
    }
    auto parsed = CheckerPresentationModel::from_json(r, text(field(corpus, "models"), key));
    if (!parsed) {
        throw std::runtime_error("The module model must parse");
    }
    return std::move(parsed).value();
}

Ref<RuntimeModule> make_module(UserContext& module_context, const Json& corpus, const Json& raw) {
    auto r = module_context.memory_resource();
    auto reference = module_context.make_ref<RuntimeModule>();
    auto& module = module_context.get(reference);
    if (auto marker = optional_text(raw, "marker")) {
        module.descriptor(EntityDescriptor(std::allocator_arg, Allocator(r), *marker));
    }
    if (auto key = optional_text(raw, "model")) {
        module.checker_presentation_model(model(r, corpus, *key));
    }
    if (auto code = optional_text(raw, "language")) {
        module.language(language_from_code(*code).value());
    }
    return reference;
}

Json observe(GlobalContext& global,
             UserContext& module_context,
             const Json& corpus,
             const Json& scene) {
    auto loader = module_context.memory_resource();
    std::pmr::map<String, Ref<RuntimeModule>, std::less<>> modules(loader);
    for (const auto& raw : std::get<Json::Array>(field(scene, "modules").data)) {
        modules.emplace(String(text(raw, "id"), loader), make_module(module_context, corpus, raw));
    }
    auto get_module = [&](std::string_view name) -> RuntimeModule& {
        auto found = modules.find(name);
        if (found == modules.end()) {
            throw std::runtime_error("Require a configured module identity");
        }
        return module_context.get(found->second);
    };
    const auto& init = field(scene, "init");
    auto into = optional_text(init, "contextModule");
    auto user_context = into ? get_module(*into).into_context(global) : global.make_user_context();
    if (!into && !user_context->set_language_code(text(init, "language"))) {
        throw std::runtime_error("Require the configured Context language");
    }
    auto r = user_context->memory_resource();
    CheckResults original(r);
    for (const auto& raw : std::get<Json::Array>(field(scene, "findings").data)) {
        original.emplace_back(finding(r, raw));
    }
    CheckResults results(original, r);
    Json::Array calls(r), snapshots(loader);
    for (const auto& step : std::get<Json::Array>(field(scene, "steps").data)) {
        auto action = text(step, "action");
        if (action == "apply") {
            get_module(text(step, "module")).apply_to(*user_context);
        } else if (action == "clone_module") {
            auto copy = module_context.make_ref<RuntimeModule>(get_module(text(step, "module")));
            modules.emplace(String(text(step, "destination"), loader), copy);
        } else if (action == "configure_model") {
            get_module(text(step, "module"))
                .checker_presentation_model(model(loader, corpus, text(step, "model")));
        } else if (action == "observe") {
            auto& recorder = user_context->make<Recorder>(calls);
            user_context->set_checker_message_renderer(*user_context, recorder);
            CheckResults fresh(original, r);
            user_context->translate_check_results_from("Catalog", fresh);
            auto& standard = user_context->make<StandardCheckerMessageRenderer>();
            user_context->set_checker_message_renderer(*user_context, standard);
            results = CheckResults(original, r);
            user_context->translate_check_results_from("Catalog", results);
        } else if (action == "rerender") {
            user_context->translate_check_results_from("Catalog", results);
        } else {
            throw std::runtime_error("Unknown module scene action");
        }
        auto snapshot = object(loader);
        put(snapshot, "action", action);
        put(snapshot, "findings", wire(loader, results));
        put(snapshot, "calls", calls);
        put(snapshot, "error", Json(loader));
        put(snapshot, "equal", Json(loader));
        auto values = object(loader);
        put(values, "language", language_code(user_context->language()));
        put(values, "hasOne", user_context->entity("One") != nullptr);
        put(values, "hasTwo", user_context->entity("Two") != nullptr);
        put(snapshot, "values", values);
        snapshots.emplace_back(std::move(snapshot));
    }
    auto out = object(loader);
    put(out, "id", text(scene, "id"));
    put(out, "snapshots", snapshots);
    put(out, "cachedSource", wire(loader, original));
    return out;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto* path = std::getenv("TEAQL_CHECKER_RENDERING_CASES");
    auto* selected = std::getenv("TEAQL_CHECKER_RENDERING_SCENE");
    if (!path || !selected) {
        throw std::runtime_error("Require the complete rendering corpus and selected scene");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(*corpus, "schema") != "teaql.cpp.checker_rendering_cases.v1") {
        throw std::runtime_error("Require valid rendering inputs");
    }
    std::size_t index = 0;
    auto end = selected + std::char_traits<char>::length(selected);
    auto parsed = std::from_chars(selected, end, index);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        throw std::runtime_error("Require a complete scene index");
    }
    auto output = observe(global,
                          *user_context,
                          *corpus,
                          std::get<Json::Array>(field(*corpus, "cases").data).at(index));
    std::cout << output.dump(r) << '\n';
}
