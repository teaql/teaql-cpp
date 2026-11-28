#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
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

class Renderer final : public CheckerMessageRenderer {
public:
    using allocator_type = Allocator;

    Renderer(std::allocator_arg_t, Allocator a, std::string_view mode, Json::Array& calls)
        : mode_(mode, a.resource()), calls_(calls) {}

    Memory memory_resource() const {
        return mode_.get_allocator().resource();
    }

    Result<CheckerMessageOutput, CheckerMessageRenderError>
    render(Memory r, const CheckerMessageRequest& request) const override {
        auto call = object(r);
        put(call, "mode", mode_);
        put(call, "revision", request.presentation.model_revision());
        auto shape = request.presentation.shape();
        put(call,
            "shape",
            shape == MessageShape::One   ? "One"
            : shape == MessageShape::Two ? "Two"
                                         : "Deep");
        put(call, "language", language_code(request.selection.language));
        auto args = object(r);
        for (const auto& [key, value] : request.safe_arguments) {
            put(args, key, value);
        }
        put(call, "arguments", args);
        put(call, "selected", request.selection.render(r, request.safe_arguments));
        put(call,
            "hiddenRuleVisible",
            request.catalog.get().lookup(Language::English, "checker.hidden", shape).has_value());
        calls_.emplace_back(std::move(call));
        using Output = Result<CheckerMessageOutput, CheckerMessageRenderError>;
        if (mode_ == "error") {
            return Output::err(r, {});
        }
        if (mode_ == "panic") {
            throw std::runtime_error("renderer panic");
        }
        if (mode_ == "empty" || mode_ == "literal" || mode_ == "secret") {
            CheckerMessageOutput output(r);
            output.message = mode_ == "empty"     ? "  "
                             : mode_ == "literal" ? "Renderer literal"
                                                  : "Renderer private-contact-314159 rejected";
            return Output::ok(r, std::move(output));
        }
        StandardCheckerMessageRenderer standard(std::allocator_arg, Allocator(r));
        return standard.render(r, request);
    }

private:
    String mode_;
    Json::Array& calls_;
};

class Rules final : public Checker {
public:
    using allocator_type = Allocator;

    Rules(std::allocator_arg_t, Allocator a, const CheckResults& values)
        : values_(values, a.resource()) {}

    Memory memory_resource() const {
        return values_.get_allocator().resource();
    }

    std::string_view entity() const override {
        return "Entry";
    }

    void check_and_fix(const UserContext&,
                       EntityValues&,
                       const ObjectLocation&,
                       CheckResults& output) const override {
        for (const auto& item : values_) {
            output.emplace_back(item);
        }
    }

private:
    CheckResults values_;
};

void set_renderer(UserContext& user_context, std::string_view mode, Json::Array& calls) {
    if (mode == "standard") {
        auto& renderer = user_context.make<StandardCheckerMessageRenderer>();
        user_context.set_checker_message_renderer(user_context, renderer);
    } else {
        auto& renderer = user_context.make<Renderer>(mode, calls);
        user_context.set_checker_message_renderer(user_context, renderer);
    }
}

void set_model(UserContext& user_context, const Json& corpus, std::string_view key) {
    auto parsed = CheckerPresentationModel::from_json(user_context.memory_resource(),
                                                      text(field(corpus, "models"), key));
    if (!parsed) {
        throw std::runtime_error("Rendering model must parse");
    }
    auto& model = user_context.make<CheckerPresentationModel>(parsed.value());
    user_context.set_checker_presentation_model(user_context, model);
}

void set_catalog(UserContext& user_context, const Json& corpus, std::string_view key) {
    auto parsed = CheckerMessageCatalog::from_json(user_context.memory_resource(),
                                                   text(field(corpus, "catalogs"), key));
    if (!parsed) {
        throw std::runtime_error("Rendering catalog must parse");
    }
    auto& catalog = user_context.make<CheckerMessageCatalog>(parsed.value());
    user_context.set_checker_message_catalog(user_context, catalog);
}

void set_legacy(UserContext& user_context, const Json& corpus, std::string_view key) {
    auto parsed =
        I18nCatalog::from_json(user_context.memory_resource(), text(field(corpus, "legacy"), key));
    if (!parsed) {
        throw std::runtime_error("Legacy catalog must parse");
    }
    auto& catalog = user_context.make<I18nCatalog>(parsed.value());
    user_context.set_i18n_catalog(user_context, catalog);
}

Json observe(UserContext& user_context, const Json& corpus, const Json& scene) {
    auto r = user_context.memory_resource();
    const auto& init = field(scene, "init");
    CheckResults original(r);
    for (const auto& input : std::get<Json::Array>(field(scene, "findings").data)) {
        original.emplace_back(finding(r, input));
    }
    auto& metadata = user_context.make<InMemoryMetadataStore>();
    EntityDescriptor catalog(std::allocator_arg, Allocator(r), "Catalog");
    metadata.register_entity(std::move(catalog));
    EntityDescriptor entry(std::allocator_arg, Allocator(r), "Entry");
    entry.property("contact_phone", DataType::Text).column("phone_storage");
    auto masking = optional_text(init, "masking");
    if (!masking) {
        entry.audit_mask_fields.emplace_back("phone_storage");
    } else if (*masking == "property" || *masking == "relation") {
        entry.audit_mask_fields.emplace_back("contact_phone");
    }
    if (masking == "relation") {
        RelationDescriptor relation(std::allocator_arg, Allocator(r), "contact", "Catalog");
        relation.local("contact_phone");
        entry.relation(relation);
    }
    metadata.register_entity(std::move(entry));
    user_context.set_metadata(user_context, metadata);
    auto& rules = user_context.make<Rules>(original);
    auto& registry = user_context.make<InMemoryCheckerRegistry>();
    registry.register_checker(user_context, rules);
    user_context.set_checker_registry(user_context, registry);
    Json::Array calls(r), snapshots(r);
    if (auto key = optional_text(init, "model")) {
        set_model(user_context, corpus, *key);
    }
    if (auto key = optional_text(init, "catalog")) {
        set_catalog(user_context, corpus, *key);
    }
    if (auto key = optional_text(init, "legacy")) {
        set_legacy(user_context, corpus, *key);
    }
    set_renderer(user_context, text(init, "renderer"), calls);
    CheckResults results(original, r);
    for (const auto& step : std::get<Json::Array>(field(scene, "steps").data)) {
        auto* raw_index = maybe(step, "index");
        auto index = raw_index ? std::size_t(integer(*raw_index)) : 0;
        auto action = text(step, "action");
        Json error(r), equal(r), values(r);
        if (action == "render") {
            if (!user_context.set_language_code(text(step, "language"))) {
                throw std::runtime_error("Fixture locale must exist");
            }
            try {
                if (auto origin = optional_text(step, "origin")) {
                    user_context.translate_check_results_from(*origin, results);
                } else {
                    user_context.translate_check_results(results);
                }
            } catch (const std::runtime_error& exception) {
                if (std::string_view(exception.what()) != "renderer panic") {
                    throw;
                }
                error = Json(r, "renderer panic");
            }
        } else if (action == "relocate") {
            results[index].location = location(r, field(step, "path"));
        } else if (action == "rule") {
            results[index].rule = rule(text(step, "rule"));
        } else if (action == "input") {
            results[index].input_value = read_value(r, field(step, "value"));
        } else if (action == "message") {
            results[index].with_message(text(step, "message"));
        } else if (action == "clear_message") {
            results[index].message.reset();
        } else if (action == "catalog") {
            set_catalog(user_context, corpus, text(step, "key"));
        } else if (action == "legacy") {
            set_legacy(user_context, corpus, text(step, "key"));
        } else if (action == "model") {
            set_model(user_context, corpus, text(step, "key"));
        } else if (action == "renderer") {
            set_renderer(user_context, text(step, "mode"), calls);
        } else if (action == "invalid_catalog") {
            auto result = user_context.install_checker_message_catalog(text(step, "source"));
            if (!result) {
                error = Json(r, result.error().to_string(r));
            }
        } else if (action == "clone") {
            CheckResults copy(results, r);
            equal = Json(r, copy == results);
            results = std::move(copy);
        } else if (action == "checker") {
            EntityValues input(std::allocator_arg, Allocator(r));
            for (const auto& [key, value] : std::get<Json::Object>(field(step, "values").data)) {
                input.insert(key, *read_value(r, value));
            }
            auto result = user_context.check_and_fix_values("Entry", input);
            if (result || result.error().kind() != RuntimeError::Kind::Check) {
                throw std::runtime_error("Expected Checker findings");
            }
            results = CheckResults(result.error().check_results(), r);
            values = object(r);
            for (const auto& [key, value] : input) {
                put(values, key, value.to_json_value(r));
            }
        } else {
            throw std::runtime_error("Unknown rendering fixture action");
        }
        auto snapshot = object(r);
        put(snapshot, "action", action);
        put(snapshot, "findings", wire(r, results));
        put(snapshot, "calls", calls);
        put(snapshot, "error", error);
        put(snapshot, "equal", equal);
        put(snapshot, "values", values);
        snapshots.emplace_back(std::move(snapshot));
    }
    auto out = object(r);
    put(out, "id", text(scene, "id"));
    put(out, "snapshots", snapshots);
    put(out, "cachedSource", wire(r, original));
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
    auto output = observe(
        *user_context, *corpus, std::get<Json::Array>(field(*corpus, "cases").data).at(index));
    std::cout << output.dump(r) << '\n';
}
