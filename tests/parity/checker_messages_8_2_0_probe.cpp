#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <variant>

#if defined(TEAQL_CHECKER_MESSAGES_MODULE)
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
    const auto& map = std::get<Json::Object>(value.data);
    auto found = map.find(key);
    if (found == map.end()) {
        throw std::runtime_error("A public Checker fixture field is missing");
    }
    return found->second;
}

const Json* optional_field(const Json& value, std::string_view key) {
    const auto& map = std::get<Json::Object>(value.data);
    auto found = map.find(key);
    return found == map.end() ? nullptr : &found->second;
}

std::string_view text(const Json& value, std::string_view key) {
    return std::get<String>(field(value, key).data);
}

std::optional<std::string_view> optional_text(const Json& value, std::string_view key) {
    auto* raw = optional_field(value, key);
    auto* string = raw ? std::get_if<String>(&raw->data) : nullptr;
    return string ? std::optional<std::string_view>(*string) : std::nullopt;
}

ObjectLocation location(Memory r, const Json& value) {
    auto out = ObjectLocation::root(r);
    for (const auto& segment : std::get<Json::Array>(value.data)) {
        if (auto* name = std::get_if<String>(&segment.data)) {
            out.member(*name);
        } else {
            auto index = std::get<std::uint64_t>(segment.data);
            if (index > std::numeric_limits<std::size_t>::max()) {
                throw std::runtime_error("The original fixture needs its locked 64-bit target");
            }
            out.element(std::size_t(index));
        }
    }
    return out;
}

MessageShape shape(std::string_view value) {
    if (value == "one") {
        return MessageShape::One;
    }
    if (value == "two") {
        return MessageShape::Two;
    }
    if (value == "deep") {
        return MessageShape::Deep;
    }
    throw std::runtime_error("Unknown fixture message shape");
}

std::string_view shape_name(MessageShape value) {
    switch (value) {
    case MessageShape::One:
        return "One";
    case MessageShape::Two:
        return "Two";
    case MessageShape::Deep:
        return "Deep";
    }
    throw std::runtime_error("Unknown resolved message shape");
}

UInt128 position(std::string_view value) {
    UInt128 out;
    for (char c : value) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Require a canonical unsigned ordinal input");
        }
        std::uint64_t carry = unsigned(c - '0');
        for (auto& word : out.words) {
            carry += std::uint64_t(word) * 10;
            word = std::uint32_t(carry);
            carry >>= 32;
        }
        if (carry != 0) {
            throw std::runtime_error("Ordinal input exceeds UInt128");
        }
    }
    return out;
}

MessageArguments arguments(Memory r, const Json& corpus) {
    MessageArguments out(r);
    for (const auto& [key, value] : std::get<Json::Object>(field(corpus, "arguments").data)) {
        out.emplace(key, std::get<String>(value.data));
    }
    return out;
}

Json parse_catalog(Memory r, const Json& fixture) {
    auto value = CheckerMessageCatalog::from_json(r, text(fixture, "payload"));
    auto out = object(r);
    put(out, "ok", bool(value));
    put(out, "error", value ? Json(r) : Json(r, value.error().to_string(r)));
    return out;
}

Json parse_model(Memory r, const Json& fixture) {
    auto value = CheckerPresentationModel::from_json(r, text(fixture, "payload"));
    auto out = object(r);
    if (!value) {
        put(out, "ok", false);
        put(out, "phase", "parse");
        put(out, "revision", Json(r));
        put(out, "error", value.error().to_string(r));
        return out;
    }
    if (auto source = optional_text(fixture, "merge")) {
        auto other = CheckerPresentationModel::from_json(r, *source);
        if (!other) {
            throw std::runtime_error("The second merge fixture must be valid");
        }
        auto merged = value.value().merge(other.value());
        put(out, "ok", bool(merged));
        put(out, "phase", "merge");
        put(out, "revision", merged ? Json(r, merged.value().revision()) : Json(r));
        put(out, "error", merged ? Json(r) : Json(r, merged.error().to_string(r)));
        return out;
    }
    put(out, "ok", true);
    put(out, "phase", "parse");
    put(out, "revision", value.value().revision());
    put(out, "error", Json(r));
    return out;
}

CheckerMessageCatalog catalog(Memory r, const Json& corpus, const Json& fixture) {
    if (auto key = optional_text(fixture, "catalog")) {
        auto parsed = CheckerMessageCatalog::from_json(r, text(field(corpus, "catalogs"), *key));
        if (!parsed) {
            throw std::runtime_error("The rendering catalog must be valid");
        }
        return CheckerMessageCatalog(r, parsed.value());
    }
    return CheckerMessageCatalog::builtin(r);
}

Json selection(Memory r, const Json& corpus, const Json& fixture) {
    auto source = catalog(r, corpus, fixture);
    auto language = language_from_code(text(fixture, "language")).value();
    auto rule = text(fixture, "rule");
    auto selected_shape = shape(text(fixture, "shape"));
    auto selected = source.select(language, rule, selected_shape);
    auto out = object(r);
    put(out, "language", language_code(selected.language));
    put(out, "exactLookup", source.lookup(language, rule, selected_shape).has_value());
    put(out, "message", selected.render(r, arguments(r, corpus)));
    return out;
}

Json render(UserContext& user_context, const Json& corpus, const Json& fixture) {
    auto r = user_context.memory_resource();
    auto model_value = [&]() -> CheckerPresentationModel {
        if (auto key = optional_text(fixture, "model")) {
            auto parsed =
                CheckerPresentationModel::from_json(r, text(field(corpus, "models"), *key));
            if (!parsed) {
                throw std::runtime_error("The rendering model must be valid");
            }
            return CheckerPresentationModel(r, parsed.value());
        }
        return CheckerPresentationModel::empty(r);
    }();
    const auto& model = user_context.make<CheckerPresentationModel>(std::move(model_value));
    auto source = catalog(r, corpus, fixture);
    auto presentation = CheckerPresentation::capture(
        r, model, optional_text(fixture, "root"), location(r, field(fixture, "path")));
    if (auto* relocated = optional_field(fixture, "relocate")) {
        presentation = presentation.relocate(location(r, *relocated));
    }
    auto language = language_from_code(text(fixture, "language")).value();
    auto rule = text(fixture, "rule");
    auto selected = source.select(language, rule, presentation.shape());
    auto output = presentation.render(r, source, selected, arguments(r, corpus));
    auto out = object(r);
    put(out, "shape", shape_name(presentation.shape()));
    put(out, "revision", presentation.model_revision());
    put(out, "language", language_code(selected.language));
    put(out, "exactLookup", source.lookup(language, rule, presentation.shape()).has_value());
    put(out, "message", output.message);
    Json::Array warnings(r);
    for (auto warning : output.warnings) {
        warnings.emplace_back(warning_code(warning));
    }
    put(out, "warnings", warnings);
    return out;
}

Json observe(GlobalContext& global, Memory destination, const Json& corpus, const Json& fixture) {
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto operation = text(fixture, "operation");
    Json result(r);
    if (operation == "catalog") {
        result = parse_catalog(r, fixture);
    } else if (operation == "model") {
        result = parse_model(r, fixture);
    } else if (operation == "render") {
        result = render(*user_context, corpus, fixture);
    } else if (operation == "selection") {
        result = selection(r, corpus, fixture);
    } else if (operation == "ordinal") {
        result = object(r);
        put(result, "text", ordinal(r, position(text(fixture, "position"))));
    } else {
        throw std::runtime_error("Unknown public Checker fixture operation");
    }
    auto out = object(r);
    put(out, "id", text(fixture, "id"));
    put(out, "result", result);
    return Json(destination, out);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_CHECKER_MESSAGE_CASES");
    if (!path) {
        throw std::runtime_error("Require the complete public Checker corpus");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(*corpus, "schema") != "teaql.cpp.checker_message_cases.v1") {
        throw std::runtime_error("Require a valid public Checker message corpus");
    }
    Json::Array cases(r);
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        cases.emplace_back(observe(global, r, *corpus, fixture));
    }
    auto out = object(r);
    put(out, "input", input);
    put(out, "cases", cases);
    std::cout << out.dump(r) << '\n';
}
