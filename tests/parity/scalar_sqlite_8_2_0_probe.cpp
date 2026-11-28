#include <cpp_scalar_configuration_8_2_0.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/core/debug.hpp>
#endif
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
using namespace cpp_scalar_configuration_8_2_0;

namespace {
using Request = ScalarProbeRequest<>;

template <class T>
concept HasUnavailableStringPatterns =
    requires(T& request) { request.withLargeTextContaining("x"); } ||
    requires(T& request) { request.withLargeTextStartingWith("x"); } ||
    requires(T& request) { request.withLargeTextEndingWith("x"); } ||
    requires(T& request) { request.withOptionalLargeTextContaining("x"); } ||
    requires(T& request) { request.withOptionalLargeTextStartingWith("x"); } ||
    requires(T& request) { request.withOptionalLargeTextEndingWith("x"); } ||
    requires(T& request) { request.withSecretTextContaining("x"); } ||
    requires(T& request) { request.withSecretTextStartingWith("x"); } ||
    requires(T& request) { request.withSecretTextEndingWith("x"); } ||
    requires(T& request) { request.withOptionalSecretTextContaining("x"); } ||
    requires(T& request) { request.withOptionalSecretTextStartingWith("x"); } ||
    requires(T& request) { request.withOptionalSecretTextEndingWith("x"); };

static_assert(!HasUnavailableStringPatterns<Request>,
              "Current typed requests must retain the original String-kind API boundary");

const Json& field(const Json& value, std::string_view name) {
    const auto* object = std::get_if<Json::Object>(&value.data);
    if (!object) {
        throw std::runtime_error("A scalar SQLite fixture must be an object");
    }
    const auto found = object->find(name);
    if (found == object->end()) {
        throw std::runtime_error("A scalar SQLite fixture field is missing");
    }
    return found->second;
}

std::string_view text(const Json& value, std::string_view name) {
    const auto* result = std::get_if<String>(&field(value, name).data);
    if (!result) {
        throw std::runtime_error("A scalar SQLite fixture field must be text");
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

struct Accessor {
    std::string_view name;
    Request& (Request::*select)() &;
    Json (*read)(Memory, const ScalarProbe&);
};

constexpr std::array<Accessor, 30> accessors{{
    {"plain_text", &Request::selectPlainText, evaluate<&ScalarProbeExpression::getPlainText>},
    {"optional_plain_text",
     &Request::selectOptionalPlainText,
     evaluate<&ScalarProbeExpression::getOptionalPlainText>},
    {"large_text", &Request::selectLargeText, evaluate<&ScalarProbeExpression::getLargeText>},
    {"optional_large_text",
     &Request::selectOptionalLargeText,
     evaluate<&ScalarProbeExpression::getOptionalLargeText>},
    {"secret_text", &Request::selectSecretText, evaluate<&ScalarProbeExpression::getSecretText>},
    {"optional_secret_text",
     &Request::selectOptionalSecretText,
     evaluate<&ScalarProbeExpression::getOptionalSecretText>},
    {"unique_text", &Request::selectUniqueText, evaluate<&ScalarProbeExpression::getUniqueText>},
    {"optional_unique_text",
     &Request::selectOptionalUniqueText,
     evaluate<&ScalarProbeExpression::getOptionalUniqueText>},
    {"integer_value",
     &Request::selectIntegerValue,
     evaluate<&ScalarProbeExpression::getIntegerValue>},
    {"optional_integer_value",
     &Request::selectOptionalIntegerValue,
     evaluate<&ScalarProbeExpression::getOptionalIntegerValue>},
    {"long_value", &Request::selectLongValue, evaluate<&ScalarProbeExpression::getLongValue>},
    {"optional_long_value",
     &Request::selectOptionalLongValue,
     evaluate<&ScalarProbeExpression::getOptionalLongValue>},
    {"float_value", &Request::selectFloatValue, evaluate<&ScalarProbeExpression::getFloatValue>},
    {"optional_float_value",
     &Request::selectOptionalFloatValue,
     evaluate<&ScalarProbeExpression::getOptionalFloatValue>},
    {"double_value", &Request::selectDoubleValue, evaluate<&ScalarProbeExpression::getDoubleValue>},
    {"optional_double_value",
     &Request::selectOptionalDoubleValue,
     evaluate<&ScalarProbeExpression::getOptionalDoubleValue>},
    {"decimal_value",
     &Request::selectDecimalValue,
     evaluate<&ScalarProbeExpression::getDecimalValue>},
    {"optional_decimal_value",
     &Request::selectOptionalDecimalValue,
     evaluate<&ScalarProbeExpression::getOptionalDecimalValue>},
    {"bool_value", &Request::selectBoolValue, evaluate<&ScalarProbeExpression::getBoolValue>},
    {"optional_bool_value",
     &Request::selectOptionalBoolValue,
     evaluate<&ScalarProbeExpression::getOptionalBoolValue>},
    {"json_value", &Request::selectJsonValue, evaluate<&ScalarProbeExpression::getJsonValue>},
    {"optional_json_value",
     &Request::selectOptionalJsonValue,
     evaluate<&ScalarProbeExpression::getOptionalJsonValue>},
    {"date_value", &Request::selectDateValue, evaluate<&ScalarProbeExpression::getDateValue>},
    {"optional_date_value",
     &Request::selectOptionalDateValue,
     evaluate<&ScalarProbeExpression::getOptionalDateValue>},
    {"time_value", &Request::selectTimeValue, evaluate<&ScalarProbeExpression::getTimeValue>},
    {"optional_time_value",
     &Request::selectOptionalTimeValue,
     evaluate<&ScalarProbeExpression::getOptionalTimeValue>},
    {"timestamp_value",
     &Request::selectTimestampValue,
     evaluate<&ScalarProbeExpression::getTimestampValue>},
    {"optional_timestamp_value",
     &Request::selectOptionalTimestampValue,
     evaluate<&ScalarProbeExpression::getOptionalTimestampValue>},
    {"created_at", &Request::selectCreatedAt, evaluate<&ScalarProbeExpression::getCreatedAt>},
    {"updated_at", &Request::selectUpdatedAt, evaluate<&ScalarProbeExpression::getUpdatedAt>},
}};

struct Filter {
    std::string_view field;
    std::string_view operation;
    void (*apply)(Request&, std::string_view);
};

#define SCALAR_FILTER(field, operation, method)                                                    \
    {field, operation, [](Request& request, std::string_view value) {                              \
         request.method(value);                                                                    \
     }}
#define SCALAR_NULL_FILTER(field, operation, method)                                               \
    {field, operation, [](Request& request, std::string_view) {                                    \
         request.method();                                                                         \
     }}

const std::array<Filter, 30> filters{{
    SCALAR_FILTER("plain_text", "is", withPlainTextIs),
    SCALAR_FILTER("plain_text", "is_not", withPlainTextIsNot),
    SCALAR_FILTER("plain_text", "containing", withPlainTextContaining),
    SCALAR_FILTER("plain_text", "starting_with", withPlainTextStartingWith),
    SCALAR_FILTER("plain_text", "ending_with", withPlainTextEndingWith),
    SCALAR_FILTER("plain_text", "not_containing", withPlainTextNotContaining),
    SCALAR_FILTER("plain_text", "not_starting_with", withPlainTextNotStartingWith),
    SCALAR_FILTER("plain_text", "not_ending_with", withPlainTextNotEndingWith),
    SCALAR_FILTER("plain_text", "sounding_like", withPlainTextSoundingLike),
    SCALAR_FILTER("large_text", "is", withLargeTextIs),
    SCALAR_FILTER("large_text", "is_not", withLargeTextIsNot),
    SCALAR_FILTER("secret_text", "is", withSecretTextIs),
    SCALAR_FILTER("secret_text", "is_not", withSecretTextIsNot),
    SCALAR_FILTER("unique_text", "is", withUniqueTextIs),
    SCALAR_FILTER("unique_text", "is_not", withUniqueTextIsNot),
    SCALAR_FILTER("unique_text", "containing", withUniqueTextContaining),
    SCALAR_FILTER("unique_text", "starting_with", withUniqueTextStartingWith),
    SCALAR_FILTER("unique_text", "ending_with", withUniqueTextEndingWith),
    SCALAR_FILTER("unique_text", "not_containing", withUniqueTextNotContaining),
    SCALAR_FILTER("unique_text", "not_starting_with", withUniqueTextNotStartingWith),
    SCALAR_FILTER("unique_text", "not_ending_with", withUniqueTextNotEndingWith),
    SCALAR_FILTER("unique_text", "sounding_like", withUniqueTextSoundingLike),
    SCALAR_NULL_FILTER("optional_plain_text", "is_null", withOptionalPlainTextIsUnknown),
    SCALAR_NULL_FILTER("optional_plain_text", "is_not_null", withOptionalPlainTextIsKnown),
    SCALAR_NULL_FILTER("optional_large_text", "is_null", withOptionalLargeTextIsUnknown),
    SCALAR_NULL_FILTER("optional_large_text", "is_not_null", withOptionalLargeTextIsKnown),
    SCALAR_NULL_FILTER("optional_secret_text", "is_null", withOptionalSecretTextIsUnknown),
    SCALAR_NULL_FILTER("optional_secret_text", "is_not_null", withOptionalSecretTextIsKnown),
    SCALAR_NULL_FILTER("optional_unique_text", "is_null", withOptionalUniqueTextIsUnknown),
    SCALAR_NULL_FILTER("optional_unique_text", "is_not_null", withOptionalUniqueTextIsKnown),
}};
#undef SCALAR_NULL_FILTER
#undef SCALAR_FILTER

Json encoded(Memory destination, UserContext& user_context, const ScalarProbe& entity) {
    auto out = detail::model_json(destination);
    auto result = user_context.encode_entity_json(entity, generatedJsonFieldNamingProfile());
    detail::model_put(out, "ok", result.is_ok());
    if (result) {
        auto value = Json::parse(destination, result.value());
        if (!value) {
            throw std::runtime_error("The generated codec must emit valid JSON");
        }
        detail::model_put(out, "value", value.value());
        detail::model_put(out, "text", result.value());
        detail::model_put(out, "wire", Json(destination));
        detail::model_put(out, "human", Json(destination));
    } else {
        detail::model_put(out, "value", Json(destination));
        detail::model_put(out, "text", Json(destination));
        detail::model_put(out, "wire", result.error().to_wire(destination));
        detail::model_put(out, "human", result.error().to_string(destination));
    }
    return out;
}

Json observe(Memory destination,
             UserContext& user_context,
             const Json& fixture,
             std::string_view sql) {
    auto memory = user_context.memory_resource();
    auto connection = user_context.make_resource_ref<SqliteConnection>();
    auto* database = user_context.get(connection).native_handle();
    String statements(sql, memory);
    if (sqlite3_exec(database, statements.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error("Initialize the source-neutral SQLite fixture");
    }
    auto original = require_value(serviceRuntimeFromConnection(user_context, connection));
    user_context.with_active_root("Tenant", 1);
    user_context.set_sql_log_options(SqlLogOptions::select_only());
    auto& metadata = user_context.make<Vector<Json>>();
    using Executor = ServiceRuntimeExecutor;
    Executor::QueryMetadataObserver observer(
        std::allocator_arg, Allocator(memory), [&](const ExecutionMetadata& entry) {
            auto event = detail::model_json(memory);
            detail::model_put(event, "backend", entry.backend);
            detail::model_put(event,
                              "sql",
                              entry.parameterized_query ? Json(memory, *entry.parameterized_query)
                                                        : Json(memory));
            metadata.emplace_back(std::move(event));
        });
    auto observed = user_context.make_ref<Executor>(
        user_context.get(original).with_query_metadata_observer(std::move(observer)));
    user_context.register_executor(observed);
    auto Q = user_context.queries<query_factory>();
    auto request = Q.scalarProbesMinimal();
    const auto name = text(fixture, "field");
    const auto operation = text(fixture, "operation");
    const auto accessor = std::find_if(accessors.begin(), accessors.end(), [&](const auto& value) {
        return value.name == name;
    });
    if (accessor == accessors.end()) {
        throw std::runtime_error("Unknown scalar SQLite field");
    }
    if (operation != "minimal") {
        (request.*accessor->select)();
        if (operation != "projection") {
            const auto filter =
                std::find_if(filters.begin(), filters.end(), [&](const auto& value) {
                    return value.field == name && value.operation == operation;
                });
            if (filter == filters.end()) {
                throw std::runtime_error("Unknown admitted scalar predicate");
            }
            const auto* value = std::get_if<String>(&field(fixture, "value").data);
            filter->apply(request, value ? std::string_view(*value) : std::string_view{});
        }
    }
    const auto& result = request.orderByIdAsc()
                             .comment("Read configured scalar fields")
                             .purpose("Verify generated SQLite projections and field predicates")
                             .executeForList(user_context)
                             .wait();
    const auto before = metadata.size();
    Json::Array rows(destination);
    auto out = detail::model_json(destination);
    detail::model_put(out, "id", text(fixture, "id"));
    detail::model_put(out,
                      "error",
                      result ? Json(destination)
                             : Json(destination, result.error().to_string(destination)));
    if (result) {
        for (const auto& entity : result.value()) {
            auto row = detail::model_json(destination);
            detail::model_put(row, "id", entity.id());
            detail::model_put(row, "version", entity.version());
            detail::model_put(row, "loaded", entity.is_loaded(name));
            detail::model_put(row, "read", accessor->read(destination, entity));
            detail::model_put(row, "json", encoded(destination, user_context, entity));
            auto copy = detail::clone_in(memory, entity);
            EntityValues values(
                std::allocator_arg, Allocator(memory), std::move(copy).into_values());
            auto named = detail::model_json(destination);
            for (const auto& [key, value] : values.named_entries()) {
                detail::model_put(named, key, value.to_json_value(destination));
            }
            detail::model_put(row, "values", named);
            rows.emplace_back(std::move(row));
        }
    }
    detail::model_put(out, "rows", rows);
    detail::model_put(out, "readStatements", metadata.size() - before);
    detail::model_put(out, "metadata", metadata);
    Json::Array logs(destination);
    for (const auto& entry : user_context.sql_logs()) {
        auto row = detail::model_json(destination);
        detail::model_put(row, "sql", entry.sql);
        detail::model_put(
            row, "comment", entry.comment ? Json(destination, *entry.comment) : Json(destination));
        detail::model_put(
            row, "purpose", entry.purpose ? Json(destination, *entry.purpose) : Json(destination));
        Json::Array params(destination);
        for (const auto& value : entry.params) {
            params.emplace_back(Json(destination, debug_string(destination, value)));
        }
        detail::model_put(row, "params", params);
        logs.emplace_back(std::move(row));
    }
    detail::model_put(out, "logs", logs);
    return out;
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        const auto* path = std::getenv("TEAQL_GENERATED_JSON_CASES");
        if (!path) {
            throw std::runtime_error("Bind the admitted scalar SQLite input");
        }
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            throw std::runtime_error("Read the admitted scalar SQLite input");
        }
        const std::string input((std::istreambuf_iterator<char>(file)), {});
        GlobalContext global;
        {
            auto report_user_context = global.make_user_context();
            auto memory = report_user_context->memory_resource();
            auto parsed = Json::parse(memory, input);
            if (!parsed) {
                throw std::runtime_error("Parse the admitted scalar SQLite input");
            }
            const auto* cases = std::get_if<Json::Array>(&field(*parsed, "cases").data);
            if (!cases) {
                throw std::runtime_error("The scalar SQLite cases must be an array");
            }
            Json::Array rows(memory);
            for (const auto& fixture : *cases) {
                auto user_context = global.make_user_context();
                rows.emplace_back(observe(memory, *user_context, fixture, text(*parsed, "sql")));
            }
            auto out = detail::model_json(memory);
            detail::model_put(out, "input", input);
            detail::model_put(out, "cases", rows);
            std::cout << out.dump(memory) << '\n';
        }
        if (global.live_user_bytes() != 0) {
            throw std::runtime_error("Scalar SQLite execution retained User Context memory");
        }
    } catch (...) {
        std::pmr::set_default_resource(previous);
        throw;
    }
    std::pmr::set_default_resource(previous);
}
