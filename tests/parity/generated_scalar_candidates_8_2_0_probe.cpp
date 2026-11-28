#include <cpp_scalar_candidates_8_2_0.hpp>
#include <teaql/core/query_debug.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>
using namespace teaql;
using namespace cpp_scalar_candidates_8_2_0;

namespace {
const Json& field(const Json& value, std::string_view key) {
    const auto& data = std::get<Json::Object>(value.data);
    auto found = data.find(key);
    if (found == data.end()) {
        throw std::runtime_error("Missing scalar fixture field");
    }
    return found->second;
}

std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

void apply(DocumentRequest<>& request, std::string_view kind, std::size_t index, bool negative) {
    if (kind == "text") {
        switch (index) {
        case 0:
            negative ? request.withChoiceTextIsNotRed() : request.withChoiceTextIsRed();
            return;
        case 1:
            negative ? request.withChoiceTextIsNotBlue() : request.withChoiceTextIsBlue();
            return;
        case 2:
            negative ? request.withChoiceTextIsNotNull() : request.withChoiceTextIsNull();
            return;
        case 3:
            negative ? request.withChoiceTextIsKnown() : request.withChoiceTextIsUnknown();
            return;
        case 4:
            negative ? request.withChoiceTextIsUnknown() : request.withChoiceTextIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    if (kind == "integer") {
        switch (index) {
        case 0:
            negative ? request.withChoiceIntegerIsNotValue1() : request.withChoiceIntegerIsValue1();
            return;
        case 1:
            negative ? request.withChoiceIntegerIsNotValue2() : request.withChoiceIntegerIsValue2();
            return;
        case 2:
            negative ? request.withChoiceIntegerIsNotValue3() : request.withChoiceIntegerIsValue3();
            return;
        case 3:
            negative ? request.withChoiceIntegerIsKnown() : request.withChoiceIntegerIsUnknown();
            return;
        case 4:
            negative ? request.withChoiceIntegerIsUnknown() : request.withChoiceIntegerIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    if (kind == "nullable_integer") {
        switch (index) {
        case 0:
            negative ? request.withChoiceNullableIntegerIsNotValue1()
                     : request.withChoiceNullableIntegerIsValue1();
            return;
        case 1:
            negative ? request.withChoiceNullableIntegerIsNotValue2()
                     : request.withChoiceNullableIntegerIsValue2();
            return;
        case 2:
            negative ? request.withChoiceNullableIntegerIsNotNull()
                     : request.withChoiceNullableIntegerIsNull();
            return;
        case 3:
            negative ? request.withChoiceNullableIntegerIsKnown()
                     : request.withChoiceNullableIntegerIsUnknown();
            return;
        case 4:
            negative ? request.withChoiceNullableIntegerIsUnknown()
                     : request.withChoiceNullableIntegerIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    if (kind == "number") {
        switch (index) {
        case 0:
            negative ? request.withChoiceNumberIsNotValue15() : request.withChoiceNumberIsValue15();
            return;
        case 1:
            negative ? request.withChoiceNumberIsNotValue25() : request.withChoiceNumberIsValue25();
            return;
        case 2:
            negative ? request.withChoiceNumberIsKnown() : request.withChoiceNumberIsUnknown();
            return;
        case 3:
            negative ? request.withChoiceNumberIsUnknown() : request.withChoiceNumberIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    if (kind == "double") {
        switch (index) {
        case 0:
            negative ? request.withChoiceDoubleIsNotValue15() : request.withChoiceDoubleIsValue15();
            return;
        case 1:
            negative ? request.withChoiceDoubleIsNotValue25() : request.withChoiceDoubleIsValue25();
            return;
        case 2:
            negative ? request.withChoiceDoubleIsKnown() : request.withChoiceDoubleIsUnknown();
            return;
        case 3:
            negative ? request.withChoiceDoubleIsUnknown() : request.withChoiceDoubleIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    if (kind == "date") {
        switch (index) {
        case 0:
            negative ? request.withChoiceDateIsNotValue20261001()
                     : request.withChoiceDateIsValue20261001();
            return;
        case 1:
            negative ? request.withChoiceDateIsNotValue20261002()
                     : request.withChoiceDateIsValue20261002();
            return;
        case 2:
            negative ? request.withChoiceDateIsKnown() : request.withChoiceDateIsUnknown();
            return;
        case 3:
            negative ? request.withChoiceDateIsUnknown() : request.withChoiceDateIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    if (kind == "timestamp") {
        switch (index) {
        case 0:
            negative ? request.withChoiceTimestampIsNotValue20261001()
                     : request.withChoiceTimestampIsValue20261001();
            return;
        case 1:
            negative ? request.withChoiceTimestampIsNotValue20261002()
                     : request.withChoiceTimestampIsValue20261002();
            return;
        case 2:
            negative ? request.withChoiceTimestampIsKnown()
                     : request.withChoiceTimestampIsUnknown();
            return;
        case 3:
            negative ? request.withChoiceTimestampIsUnknown()
                     : request.withChoiceTimestampIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    if (kind == "boolean") {
        switch (index) {
        case 0:
            negative ? request.withChoiceBooleanIsNotTrue() : request.withChoiceBooleanIsTrue();
            return;
        case 1:
            negative ? request.withChoiceBooleanIsNotFalse() : request.withChoiceBooleanIsFalse();
            return;
        case 2:
            negative ? request.withChoiceBooleanIsKnown() : request.withChoiceBooleanIsUnknown();
            return;
        case 3:
            negative ? request.withChoiceBooleanIsUnknown() : request.withChoiceBooleanIsKnown();
            return;
        default:
            throw std::runtime_error("Unknown bound scalar candidate index");
        }
    }
    throw std::runtime_error("Unknown scalar candidate kind");
}

void target_projection(DocumentRequest<>& request, std::string_view kind) {
    if (kind == "text") {
        request.unselectChoiceInteger();
        request.unselectChoiceNullableInteger();
        request.unselectChoiceNumber();
        request.unselectChoiceDouble();
        request.unselectChoiceDate();
        request.unselectChoiceTimestamp();
        request.unselectChoiceBoolean();
        return;
    }
    if (kind == "integer") {
        request.unselectChoiceText();
        request.unselectChoiceNullableInteger();
        request.unselectChoiceNumber();
        request.unselectChoiceDouble();
        request.unselectChoiceDate();
        request.unselectChoiceTimestamp();
        request.unselectChoiceBoolean();
        return;
    }
    if (kind == "nullable_integer") {
        request.unselectChoiceText();
        request.unselectChoiceInteger();
        request.unselectChoiceNumber();
        request.unselectChoiceDouble();
        request.unselectChoiceDate();
        request.unselectChoiceTimestamp();
        request.unselectChoiceBoolean();
        return;
    }
    if (kind == "number") {
        request.unselectChoiceText();
        request.unselectChoiceInteger();
        request.unselectChoiceNullableInteger();
        request.unselectChoiceDouble();
        request.unselectChoiceDate();
        request.unselectChoiceTimestamp();
        request.unselectChoiceBoolean();
        return;
    }
    if (kind == "double") {
        request.unselectChoiceText();
        request.unselectChoiceInteger();
        request.unselectChoiceNullableInteger();
        request.unselectChoiceNumber();
        request.unselectChoiceDate();
        request.unselectChoiceTimestamp();
        request.unselectChoiceBoolean();
        return;
    }
    if (kind == "date") {
        request.unselectChoiceText();
        request.unselectChoiceInteger();
        request.unselectChoiceNullableInteger();
        request.unselectChoiceNumber();
        request.unselectChoiceDouble();
        request.unselectChoiceTimestamp();
        request.unselectChoiceBoolean();
        return;
    }
    if (kind == "timestamp") {
        request.unselectChoiceText();
        request.unselectChoiceInteger();
        request.unselectChoiceNullableInteger();
        request.unselectChoiceNumber();
        request.unselectChoiceDouble();
        request.unselectChoiceDate();
        request.unselectChoiceBoolean();
        return;
    }
    if (kind == "boolean") {
        request.unselectChoiceText();
        request.unselectChoiceInteger();
        request.unselectChoiceNullableInteger();
        request.unselectChoiceNumber();
        request.unselectChoiceDouble();
        request.unselectChoiceDate();
        request.unselectChoiceTimestamp();
        return;
    }
    throw std::runtime_error("Unknown scalar projection");
}

Json observe(GlobalContext& global, Memory destination, const Json& fixture, const Json& group) {
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto& config = user_context->make<ServiceRuntimeConfig>(":memory:");
    auto executor = require_value(serviceRuntime(*user_context, config));
    auto* database = user_context->get(executor).transport.connection().native_handle();
    const auto& sql = std::get<String>(field(group, "sql").data);
    if (sqlite3_exec(database, sql.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    user_context->with_active_root("Tenant", 1);
    user_context->disable_sql_log();
    const auto& input = field(fixture, "input");
    if (std::get<bool>(field(input, "logging").data)) {
        user_context->enable_select_sql_log();
    }
    auto Q = user_context->queries<query_factory>();
    auto request =
        std::get<bool>(field(input, "minimal").data) ? Q.documentsMinimal() : Q.documents();
    if (!std::get<bool>(field(input, "minimal").data)) {
        target_projection(request, text(field(fixture, "kind")));
    }
    for (const auto& step : std::get<Json::Array>(field(input, "steps").data)) {
        apply(request,
              text(field(fixture, "kind")),
              std::get<std::uint64_t>(field(step, "index").data),
              std::get<bool>(field(step, "negative").data));
    }
    request.orderByIdAsc();
    auto out = detail::model_json(r);
    detail::model_put(
        out,
        "filter",
        request.query().predicate ? Json(r, debug_string(r, *request.query().predicate)) : Json(r));
    const auto& result = std::move(request)
                             .comment("what: qualify scalar candidates")
                             .purpose("why: compare source runtime candidates")
                             .executeForList(*user_context)
                             .wait();
    Json::Array rows(r);
    Json error(r);
    if (result) {
        for (const auto& entity : result.value().data) {
            auto row = detail::model_json(r);
            detail::model_put(row, "id", entity.id());
            detail::model_put(row, "version", entity.version());
            auto key = text(field(group, "field"));
            auto loaded = entity.is_loaded(key);
            auto values = std::move(detail::clone_in(r, entity)).into_values();
            auto found = values.fields.find(key);
            Json target(r);
            if (loaded && found != values.fields.end()) {
                target = found->second.to_json_value(r);
            }
            detail::model_put(row, "targetLoaded", loaded);
            detail::model_put(row, "targetValue", target);
            EntityJsonTraversal traversal(std::allocator_arg, Allocator(r));
            auto value = entity.borrowed_json(r, traversal);
            detail::model_put(row, "json", value ? Json(r, *value) : Json(r));
            rows.emplace_back(std::move(row));
        }
    } else {
        error = Json(r, result.error().to_string(r));
    }
    detail::model_put(out, "rows", rows);
    detail::model_put(out, "error", error);
    Json::Array logs(r);
    for (const auto& entry : user_context->sql_logs()) {
        auto log = detail::model_json(r);
        detail::model_put(log, "sql", entry.sql);
        detail::model_put(log, "comment", entry.comment ? Json(r, *entry.comment) : Json(r));
        detail::model_put(log, "purpose", entry.purpose ? Json(r, *entry.purpose) : Json(r));
        Json::Array params(r);
        for (const auto& value : entry.params) {
            params.emplace_back(debug_string(r, value));
        }
        detail::model_put(log, "params", params);
        logs.emplace_back(std::move(log));
    }
    detail::model_put(out, "logs", logs);
    return Json(destination, out);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_SCALAR_CANDIDATE_CASES");
    if (!path) {
        throw std::runtime_error("Require the full scalar candidate corpus");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus ||
        text(field(*corpus, "schema")) != "teaql.cpp.generated_scalar_candidates_cases.v1") {
        throw std::runtime_error("Invalid scalar candidate corpus");
    }
    Json::Array cases(r);
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        const Json* group = nullptr;
        for (const auto& item : std::get<Json::Array>(field(*corpus, "groups").data)) {
            if (text(field(item, "kind")) == text(field(fixture, "kind"))) {
                group = &item;
                break;
            }
        }
        if (!group) {
            throw std::runtime_error("Missing scalar group");
        }
        auto row = detail::model_json(r);
        detail::model_put(row, "id", field(fixture, "id"));
        detail::model_put(row, "value", observe(global, r, fixture, *group));
        cases.emplace_back(std::move(row));
    }
    auto output = detail::model_json(r);
    detail::model_put(output, "input", input);
    detail::model_put(output, "cases", cases);
    std::cout << output.dump(r) << '\n';
}
