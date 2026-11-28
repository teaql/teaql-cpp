#include <cpp_request_execution_8_2_0.hpp>
#include "fixture_value.hpp"
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#include <teaql/data_service/sql_log_debug.hpp>
#include <teaql/runtime/log_model_debug.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sqlite3.h>

namespace domain = cpp_request_execution_8_2_0;

static std::uint64_t integer(const Json& input) {
    return std::get<std::uint64_t>(input.data);
}

static String read_file(Memory memory, const char* variable) {
    const auto* path = std::getenv(variable);
    if (!path) {
        throw std::runtime_error("Require the bound request execution fixture path");
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("Read the complete request execution fixture");
    }
    String result(memory);
    result.assign(std::istreambuf_iterator<char>(stream), {});
    return result;
}

template <class Request>
static Request paginate(Request request, const Json& input) {
    for (const auto& operation : std::get<Json::Array>(field(input, "pagination").data)) {
        const auto name = text(field(operation, "op"));
        const auto number = integer(field(operation, "number"));
        const auto size = integer(field(operation, "size"));
        if (name == "limit") {
            request.limit(size);
        } else if (name == "skip") {
            request.skip(number);
        } else if (name == "offset_only") {
            request.offsetOnly(number);
        } else if (name == "offset") {
            request.offset(number, size);
        } else if (name == "page_offset") {
            request.pageOffset(number, size);
        } else if (name == "offset_size") {
            request.offsetSize(number, size);
        } else if (name == "top") {
            request.top(size);
        } else if (name == "page_number") {
            request.pageNumber(number, size);
        } else if (name == "page_number_default") {
            request.pageNumberDefault(number);
        } else if (name == "page") {
            request.page(number, size);
        } else if (name == "page_default") {
            request.pageDefault(number);
        } else if (name == "unlimited") {
            request.unlimited();
        } else {
            throw std::runtime_error("Require a retained pagination operation");
        }
    }
    return request;
}

template <class Entity>
static Json row(Memory memory, const Entity& entity) {
    Json::Array values(memory);
    values.emplace_back(static_cast<std::int64_t>(entity.id()));
    values.emplace_back(entity.version());
    return Json(memory, values);
}

static Json record_values(Memory memory, const Record& values) {
    auto result = detail::model_json(memory);
    for (const auto& [key, value] : values) {
        detail::model_put(result, key, debug_string(memory, value));
    }
    return result;
}

static Json compact_list(Memory memory, const SmartList<CompactRow>& list) {
    auto result = detail::model_json(memory);
    Json::Array rows(memory);
    for (const auto& row : list.data) {
        auto item = detail::model_json(memory);
        for (std::size_t index = 0; index < row.values().size(); ++index) {
            detail::model_put(item, row.keys()[index], debug_string(memory, row.values()[index]));
        }
        rows.emplace_back(std::move(item));
    }
    detail::model_put(result, "data", rows);
    detail::model_put(
        result, "total_count", list.total_count ? Json(memory, *list.total_count) : Json(memory));
    detail::model_put(result, "loaded", list.is_loaded);
    detail::model_put(result, "aggregations", record_values(memory, list.aggregations));
    detail::model_put(result, "summary", record_values(memory, list.summary));
    auto facets = detail::model_json(memory);
    for (const auto& [key, facet] : list.facets) {
        detail::model_put(facets, key, compact_list(memory, facet));
    }
    detail::model_put(result, "facets", facets);
    return result;
}

template <class Request>
static Json execute(UserContext& user_context, Request query, const Json& input) {
    const auto memory = user_context.memory_resource();
    for (const auto& filter : std::get<Json::Array>(field(input, "filters").data)) {
        query.filterWithJson(text(filter));
    }
    const auto optimization = text(field(input, "optimization"));
    if (optimization == "id_set") {
        query.optimizePaginationWithIdSetConfig(
            "execution_fixture", 60, integer(field(input, "max_ids")));
    } else if (optimization == "continuous") {
        query.optimizeForContinuousPageFetchWith("execution_fixture", 60);
    }
    if (const auto* count = optional(input, "count")) {
        const auto name = text(*count);
        if (name == "count") {
            query.count();
        } else if (name == "named") {
            query.countAs("business_total");
        } else if (name == "aggregate") {
            query.aggregateCount("stat_total");
        }
    }
    auto request = [&] {
        if (std::get<bool>(field(input, "after_purpose").data)) {
            return paginate(std::move(query)
                                .comment("inspect generated execution")
                                .purpose("qualify generated execution"),
                            input);
        }
        return paginate(std::move(query), input)
            .comment("inspect generated execution")
            .purpose("qualify generated execution");
    }();
    auto before = debug_string(memory, request.query());
    auto output = detail::model_json(memory);
    const auto& result = request
                             .executeForPage(user_context,
                                             integer(field(input, "offset")),
                                             integer(field(input, "limit")))
                             .wait();
    if (!result) {
        detail::model_put(output, "error", result.error().to_string(memory));
    } else {
        const auto& list = result.value();
        Json::Array rows(memory);
        for (const auto& entity : list.data) {
            rows.emplace_back(row(memory, entity));
        }
        detail::model_put(output, "value", rows);
        detail::model_put(output,
                          "total_count",
                          list.total_count ? Json(memory, *list.total_count) : Json(memory));
        detail::model_put(output, "loaded", list.is_loaded);
        detail::model_put(output, "aggregations", record_values(memory, list.aggregations));
        detail::model_put(output, "summary", record_values(memory, list.summary));
        auto facets = detail::model_json(memory);
        for (const auto& [key, facet] : list.facets) {
            detail::model_put(facets, key, compact_list(memory, facet));
        }
        detail::model_put(output, "facets", facets);
    }
    for (auto key : {"value", "total_count", "loaded", "error"}) {
        if (!optional(output, key)) {
            detail::model_put(output, key, Json(memory));
        }
    }
    for (auto key : {"aggregations", "summary", "facets"}) {
        if (!optional(output, key)) {
            detail::model_put(output, key, detail::model_json(memory));
        }
    }
    detail::model_put(output, "source_unchanged", before == debug_string(memory, request.query()));
    return output;
}

static Json observe(UserContext& user_context, const Json& input) {
    const auto memory = user_context.memory_resource();
    auto connection = user_context.make_resource_ref<SqliteConnection>();
    auto schema = read_file(memory, "TEAQL_REQUEST_SCHEMA");
    auto data = read_file(memory, "TEAQL_REQUEST_ROWS");
    auto* database = user_context.get(connection).native_handle();
    if (sqlite3_exec(database, schema.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK ||
        sqlite3_exec(database, data.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error("Load the retained request SQLite data");
    }
    domain::require_value(domain::serviceRuntimeFromConnection(user_context, connection));
    user_context.with_active_root("Platform", 1);
    user_context.set_user_identifier("fixture");
    user_context.set_trace_id("request_execution");
    auto& cursors = user_context.make<InMemoryContinuousPageCursorStore>();
    auto& identifiers = user_context.make<InMemoryIdSetStore>();
    user_context.set_continuous_page_cursor_store(user_context, cursors);
    user_context.set_id_set_store(user_context, identifiers);
    const auto entity = text(field(input, "entity"));
    if (std::get<bool>(field(input, "missing_table").data)) {
        String sql("ALTER TABLE ", memory);
        sql += entity;
        sql += "_data RENAME TO hidden_";
        sql += entity;
        sql += "_data";
        if (sqlite3_exec(database, sql.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
            throw std::runtime_error("Prepare the actual missing-table execution case");
        }
    }
    const auto minimal = std::get<bool>(field(input, "minimal").data);
    const auto* rounds = optional(input, "rounds");
    Json::Array runs(memory);
    auto Q = user_context.queries<domain::query_factory>();
    for (std::uint64_t iteration = 0; iteration < (rounds ? integer(*rounds) : 1); ++iteration) {
        if (entity == "person") {
            runs.emplace_back(
                execute(user_context, minimal ? Q.peopleMinimal() : Q.people(), input));
        } else if (entity == "product") {
            runs.emplace_back(
                execute(user_context, minimal ? Q.productsMinimal() : Q.products(), input));
        } else if (entity == "order") {
            runs.emplace_back(
                execute(user_context, minimal ? Q.ordersMinimal() : Q.orders(), input));
        } else if (entity == "line") {
            runs.emplace_back(execute(user_context, minimal ? Q.linesMinimal() : Q.lines(), input));
        } else {
            throw std::runtime_error("Require a retained entity family");
        }
    }
    Json::Array logs(memory);
    for (const auto& entry : user_context.sql_logs()) {
        auto log = detail::model_json(memory);
        Json::Array parameters(memory), trace(memory), chain(memory);
        for (const auto& value : entry.params) {
            parameters.emplace_back(debug_string(memory, value));
        }
        for (const auto& node : entry.trace_path) {
            trace.emplace_back(debug_string(memory, node));
        }
        for (const auto& node : entry.trace_chain) {
            chain.emplace_back(debug_string(memory, node));
        }
        detail::model_put(log, "sql", entry.sql);
        detail::model_put(log, "params", parameters);
        detail::model_put(log, "operation", debug_string(memory, entry.operation));
        detail::model_put(
            log, "comment", entry.comment ? Json(memory, *entry.comment) : Json(memory));
        detail::model_put(
            log, "purpose", entry.purpose ? Json(memory, *entry.purpose) : Json(memory));
        detail::model_put(log,
                          "audit_reason",
                          entry.audit_reason ? Json(memory, *entry.audit_reason) : Json(memory));
        detail::model_put(log, "debug_sql", entry.debug_sql);
        detail::model_put(log, "pretty_sql", entry.pretty_sql);
        detail::model_put(log, "context", debug_string(memory, entry.log_context));
        detail::model_put(log, "trace", trace);
        detail::model_put(log, "trace_chain", chain);
        detail::model_put(log,
                          "result_count",
                          entry.result_count ? Json(memory, *entry.result_count) : Json(memory));
        detail::model_put(log,
                          "result_type",
                          entry.result_type ? Json(memory, *entry.result_type) : Json(memory));
        detail::model_put(log,
                          "affected_rows",
                          entry.affected_rows ? Json(memory, *entry.affected_rows) : Json(memory));
        detail::model_put(log, "summary", entry.result_summary);
        logs.emplace_back(std::move(log));
    }
    auto output = detail::model_json(memory);
    detail::model_put(output, "runs", runs);
    detail::model_put(output, "logs", logs);
    return output;
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        ContextLimits limits;
        limits.global.max_bytes = 512 * 1024 * 1024;
        GlobalContext global(std::pmr::new_delete_resource(), 4096, limits);
        const auto memory = global.memory_resource();
        auto input = read_file(memory, "TEAQL_REQUEST_CASES");
        auto corpus = Json::parse(memory, input);
        if (!corpus) {
            throw std::runtime_error("Require complete request execution JSON");
        }
        std::cout << "{\"input\":" << Json(memory, input).dump(memory) << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            {
                auto user_context = global.make_user_context();
                {
                    auto output = detail::model_json(user_context->memory_resource());
                    detail::model_put(output, "id", field(fixture, "id"));
                    detail::model_put(output, "family", field(fixture, "family"));
                    detail::model_put(
                        output, "value", observe(*user_context, field(fixture, "input")));
                    if (!first) {
                        std::cout << ',';
                    }
                    first = false;
                    std::cout << output.dump(user_context->memory_resource());
                }
                user_context.reset();
                if (global.live_user_bytes() != 0) {
                    throw std::runtime_error("Release every request's complete User arena");
                }
            }
        }
        std::cout << "]}\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
