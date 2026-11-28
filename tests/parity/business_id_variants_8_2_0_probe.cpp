#include <cpp_business_id_variants_8_2_0.hpp>
#include "fixture_value.hpp"
#include <array>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
using namespace cpp_business_id_variants_8_2_0;

static void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

static void put(Json::Object& object, std::string_view key, Json value) {
    object.emplace(String(key, object.get_allocator().resource()), std::move(value));
}

static Json business_id_probe(UserContext& user_context, const Json& input) {
    auto r = user_context.memory_resource();
    auto& date = user_context.make<BusinessDate>(BusinessDate{*Date::from_ymd(2026, 10, 11)});
    user_context.insert_resource(user_context, date);
    if (auto* root = std::get_if<std::uint64_t>(&field(input, "root").data)) {
        user_context.with_active_root("Tenant", *root);
    }
    if (std::get<bool>(field(input, "service").data)) {
        auto& allocator = user_context.make<InMemoryBusinessIdAllocator>();
        auto& service = user_context.make<BusinessIdService>(user_context, allocator);
        if (std::get<bool>(field(input, "key").data)) {
            std::array<std::uint8_t, 32> bytes{};
            for (std::size_t i = 0; i < bytes.size(); ++i) {
                bytes[i] = static_cast<std::uint8_t>(i);
            }
            auto key = BusinessIdEncodingKey::create(r, 1, bytes);
            auto& provider = user_context.make<StaticBusinessIdKeyProvider>(key.value());
            service.with_key_provider(user_context, provider);
        }
        user_context.set_business_id_service(user_context, service);
    }
    auto evaluate = [&]<class Model, class Number, class Checker>(std::type_identity<Model>,
                                                                  std::type_identity<Number>,
                                                                  std::type_identity<Checker>,
                                                                  std::string_view name,
                                                                  auto getter,
                                                                  auto setter) {
        auto definition = Number::definition(r);
        auto value = Number::create(r, text(field(input, "text")));
        Json::Object factory(r);
        if (value) {
            put(factory, "ok", Json(r, value.value().asStr()));
            put(factory, "debug", Json(r, debug_string(r, value.value())));
        } else {
            put(factory, "error", Json(r, value.error()));
        }
        Record row(r);
        row.emplace(String("id", r), Value(r, std::uint64_t{7}));
        row.emplace(String("name", r), Value(r, "entry"));
        row.emplace(String("tenant_id", r),
                    Value(r, std::get<std::uint64_t>(field(input, "tenant").data)));
        row.emplace(String("version", r), Value(r, std::int64_t{1}));
        row.emplace(String(name, r), Value(r, text(field(input, "before"))));
        auto decoded = Model::from_compact_row(
            r, CompactRow(std::allocator_arg, Allocator(r), std::move(row)));
        auto& model = user_context.make<Model>(decoded.value());
        if (!std::get<bool>(field(input, "loaded").data)) {
            const std::array<std::string_view, 1> fields{"id"};
            model.load_state =
                eval::LoadState::partial(r, fields)
                    .into_indexed(detail::ContextArena::from_memory(r).loaded_snapshots(),
                                  Model::field_layout(r))
                    .value();
        }
        if (std::get<bool>(field(input, "dirty").data)) {
            auto before = text(field(input, "before"));
            auto number = Number::create(r, before.empty() ? "dirty" : before);
            std::invoke(setter, model, number.value());
        }
        CheckResults results(r);
        auto status = std::get<bool>(field(input, "update").data) ? CheckObjectStatus::Update
                                                                  : CheckObjectStatus::Create;
        auto location = ObjectLocation::array_root(r, 2);
        location.member("account_info");
        auto& checker = user_context.make<Checker>();
        checker.check_and_fix_typed(user_context, model, status, location, results);
        Json::Array diagnostics(r);
        for (auto profile : {JsonFieldNamingProfile::CamelCase,
                             JsonFieldNamingProfile::SnakeCase,
                             JsonFieldNamingProfile::PascalCase}) {
            Json::Array errors(r);
            for (const auto& result : results) {
                errors.emplace_back(result.to_wire(r, profile).to_json(r));
            }
            diagnostics.emplace_back(std::move(errors));
        }
        Json::Object config(r);
        put(config, "field", Json(r, definition.field_name));
        put(config, "profile", Json(r, definition.profile));
        put(config, "prefix", Json(r, definition.prefix));
        put(config, "namespace", Json(r, definition.namespace_name));
        put(config, "split", Json(r, definition.split_by_date));
        put(config, "digits", Json(r, std::uint64_t(definition.preserve_digits)));
        put(config, "separator", Json(r, definition.separator));
        Json::Object out(r);
        put(out, "factory", Json(r, std::move(factory)));
        put(out, "definition", Json(r, std::move(config)));
        auto number = std::invoke(getter, model);
        put(out, "value", Json(r, number.asStr()));
        put(out, "loaded", Json(r, model.is_loaded(name)));
        put(out, "tenant", Json(r, model.tenantId()));
        put(out, "diagnostics", Json(r, std::move(diagnostics)));
        return Json(r, std::move(out));
    };
    using namespace cpp_business_id_variants_8_2_0;
    if (text(field(input, "entity")) == "receipt") {
        return evaluate(std::type_identity<Receipt>{},
                        std::type_identity<ReceiptNumber>{},
                        std::type_identity<ReceiptChecker>{},
                        "receipt_number",
                        &Receipt::receiptNumber,
                        &Receipt::updateReceiptNumber);
    }
    return evaluate(std::type_identity<Ticket>{},
                    std::type_identity<TicketNumber>{},
                    std::type_identity<TicketChecker>{},
                    "ticket_number",
                    &Ticket::ticketNumber,
                    &Ticket::updateTicketNumber);
}

template <class F>
static Json capture(Memory r, F&& function) {
    auto output = detail::model_json(r);
    try {
        detail::model_put(output, "ok", function());
    } catch (const ExpressionLogicError& error) {
        detail::model_put(output, "panic", std::string_view(error.what()));
    }
    return output;
}

template <class T>
static Json summary(Memory r, const RuntimeExpression<T>& expression) {
    int callbacks = 0;
    auto evaluation = capture(r, [&] {
        auto v = expression.eval();
        auto output = detail::model_json(r);
        detail::model_put(output, "present", bool(v));
        detail::model_put(output, "value", v ? v->toValue(r).to_json_value(r) : Json(r));
        return output;
    });
    auto unwrapped = capture(r, [&] {
        return expression.unwrap().toValue(r).to_json_value(r);
    });
    auto eager = capture(r, [&] {
        return expression.orIfNull(std::move(T::create(r, "fallback")).value())
            .toValue(r)
            .to_json_value(r);
    });
    auto lazy = capture(r, [&] {
        return expression
            .orElseIfNull([&] {
                ++callbacks;
                return std::move(T::create(r, "fallback")).value();
            })
            .toValue(r)
            .to_json_value(r);
    });
    auto output = detail::model_json(r);
    detail::model_put(output, "eval", evaluation);
    detail::model_put(output, "unwrap", unwrapped);
    detail::model_put(output, "eager", eager);
    detail::model_put(output, "lazy", lazy);
    detail::model_put(output, "callbacks", callbacks);
    return output;
}

static CompactRow row(Memory r, const Json& input, std::string_view name) {
    CompactRow fields(std::allocator_arg, Allocator(r));
    fields.insert("id", Value(r, std::get<std::uint64_t>(field(input, "id").data)));
    fields.insert("version", Value(r, std::int64_t(1)));
    if (std::get<bool>(field(input, "loaded").data)) {
        fields.insert(name, value(r, field(input, "value")));
    }
    return fields;
}

static Json expression_observe(UserContext& user_context, const Json& input) {
    auto r = user_context.memory_resource();
    auto model = text(field(input, "model"));
    if (model == "Receipt") {
        auto decoded = Receipt::from_compact_row(r, row(r, input, "receipt_number"));
        if (!decoded) {
            auto output = detail::model_json(r);
            detail::model_put(output, "decode_error", decoded.error().to_string(r));
            return output;
        }
        auto entity = std::move(decoded).value();
        auto expression = E::receipt(entity).getReceiptNumber();
        auto& alias = user_context.make<Receipt>(entity);
        auto before = summary(r, expression);
        alias.updateReceiptNumber(std::move(ReceiptNumber::create(r, "replacement")).value());
        auto output = detail::model_json(r);
        detail::model_put(output, "before", before);
        detail::model_put(output, "captured", summary(r, expression));
        detail::model_put(output, "current", summary(r, E::receipt(entity).getReceiptNumber()));
        return output;
    }
    if (model == "Ticket") {
        auto decoded = Ticket::from_compact_row(r, row(r, input, "ticket_number"));
        if (!decoded) {
            auto output = detail::model_json(r);
            detail::model_put(output, "decode_error", decoded.error().to_string(r));
            return output;
        }
        auto entity = std::move(decoded).value();
        auto expression = E::ticket(entity).getTicketNumber();
        auto& alias = user_context.make<Ticket>(entity);
        auto before = summary(r, expression);
        alias.updateTicketNumber(std::move(TicketNumber::create(r, "replacement")).value());
        auto output = detail::model_json(r);
        detail::model_put(output, "before", before);
        detail::model_put(output, "captured", summary(r, expression));
        detail::model_put(output, "current", summary(r, E::ticket(entity).getTicketNumber()));
        return output;
    }
    throw std::logic_error("Unknown Business ID model");
}

static void lifetime() {
    GlobalContext global;
    auto source = global.make_user_context();
    auto destination = global.make_user_context();
    auto r = source->memory_resource();
    auto& receipt = source->make<Receipt>();
    receipt.updateId(7);
    receipt.updateReceiptNumber(std::move(ReceiptNumber::create(r, String(1200, 'x', r))).value());
    auto captured = E::receipt(receipt).getReceiptNumber();
    auto retained = captured.copyTo(*destination);
    source.reset();
    bool expired = false;
    try {
        (void)captured.eval();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired, "Business ID E rejects deleted UserContext");
    auto value = retained.unwrap();
    check(value.asStr() == String(1200, 'x', destination->memory_resource()),
          "Explicit typed E copy retains its own text");
    check(value.memory_resource() == destination->memory_resource(),
          "Typed ID E copy binds destination allocator");
}

static Json
case_result(GlobalContext& global, Memory destination, const Json& fixture, bool typed) {
    Json output(destination);
    {
        auto user_context = global.make_user_context();
        {
            auto result = typed ? business_id_probe(*user_context, field(fixture, "input"))
                                : expression_observe(*user_context, field(fixture, "input"));
            auto record = detail::model_json(destination);
            detail::model_put(record, "id", field(fixture, "id"));
            detail::model_put(record, "value", Json(destination, result));
            output = std::move(record);
        }
        user_context.reset();
        check(global.live_user_bytes() == 0, "Every Business-ID case must release its User arena");
    }
    return output;
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        lifetime();
        GlobalContext global;
        auto r = global.memory_resource();
        const auto* path = std::getenv("TEAQL_BUSINESS_ID_VARIANTS_CASES");
        check(path != nullptr, "Require the complete Business-ID variants corpus");
        std::ifstream stream(path, std::ios::binary);
        check(bool(stream), "The complete Business-ID corpus must be readable");
        String input(r);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(r, input);
        check(bool(corpus), "Require valid Business-ID variant JSON");
        Json::Array typed(r), expression(r);
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "typed").data)) {
            typed.emplace_back(case_result(global, r, fixture, true));
        }
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "expression").data)) {
            expression.emplace_back(case_result(global, r, fixture, false));
        }
        auto output = detail::model_json(r);
        detail::model_put(output, "input", input);
        detail::model_put(output, "typed", typed);
        detail::model_put(output, "expression", expression);
        std::cout << output.dump(r) << '\n';
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
