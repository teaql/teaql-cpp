#include <cpp_request_execution_8_2_0.hpp>
#include "fixture_value.hpp"
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#include <teaql/data_service/model_debug.hpp>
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

class SqlTrace {
public:
    using allocator_type = Allocator;

    SqlTrace(std::allocator_arg_t, Allocator a, sqlite3* database)
        : database_(database), statements_(a.resource()) {
        if (sqlite3_trace_v2(database_, SQLITE_TRACE_STMT, &record, this) != SQLITE_OK) {
            throw std::runtime_error("Install fixture-owned SQLite statement tracing");
        }
    }

    SqlTrace(const SqlTrace&) = delete;
    SqlTrace& operator=(const SqlTrace&) = delete;

    ~SqlTrace() {
        close();
    }

    int close() noexcept {
        if (database_) {
            auto result = sqlite3_trace_v2(database_, 0, nullptr, nullptr);
            database_ = nullptr;
            return result;
        }
        return SQLITE_OK;
    }

    const Vector<String>& records() const {
        if (failed_) {
            throw std::runtime_error("Preserve every actual SQLite statement");
        }
        return statements_;
    }

private:
    static int record(unsigned mask, void* context, void* statement, void*) noexcept {
        auto& trace = *static_cast<SqlTrace*>(context);
        try {
            if (mask == SQLITE_TRACE_STMT) {
                if (const auto* sql = sqlite3_sql(static_cast<sqlite3_stmt*>(statement))) {
                    trace.statements_.emplace_back(sql);
                }
            }
        } catch (...) {
            trace.failed_ = true;
        }
        return 0;
    }

    sqlite3* database_;
    Vector<String> statements_;
    bool failed_{};
};

template <class T>
static Json list_metadata(Memory memory, const SmartList<T>& list) {
    auto result = detail::model_json(memory);
    detail::model_put(
        result, "total_count", list.total_count ? Json(memory, *list.total_count) : Json(memory));
    detail::model_put(result, "loaded", list.is_loaded);
    detail::model_put(result, "aggregations", record_values(memory, list.aggregations));
    detail::model_put(result, "summary", record_values(memory, list.summary));
    auto facets = detail::model_json(memory);
    for (const auto& [name, rows] : list.facets) {
        detail::model_put(facets, name, compact_list(memory, rows));
    }
    detail::model_put(result, "facets", facets);
    return result;
}

static Json people(Memory memory, const SmartList<domain::Person>& list) {
    auto result = list_metadata(memory, list);
    Json::Array rows(memory);
    for (const auto& person : list.data) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "id", person.id());
        detail::model_put(value, "version", person.version());
        detail::model_put(value, "name_loaded", person.is_loaded("name"));
        detail::model_put(
            value, "name", person.is_loaded("name") ? Json(memory, person.name()) : Json(memory));
        auto handle = person.root.relation_list<domain::Order>(
            domain::Person::ENTITY_NAME, person.id(), "orders");
        const char* state = handle.state() == LoadedRelation::Loaded  ? "Loaded"
                            : handle.state() == LoadedRelation::Empty ? "Empty"
                                                                      : "NotLoaded";
        detail::model_put(value, "orders_state", state);
        Json orders(memory);
        if (const auto* children = handle.value()) {
            orders = list_metadata(memory, *children);
            Json::Array items(memory);
            for (const auto& order : children->data) {
                auto child = detail::model_json(memory);
                detail::model_put(child, "id", order.id());
                detail::model_put(child, "version", order.version());
                detail::model_put(child, "priority_loaded", order.is_loaded("priority"));
                detail::model_put(child,
                                  "priority",
                                  order.is_loaded("priority") ? Json(memory, order.priority())
                                                              : Json(memory));
                detail::model_put(child, "seller_loaded", order.is_loaded("seller"));
                Json seller(memory);
                if (const auto* selected = order.seller()) {
                    Json::Array identity(memory);
                    identity.emplace_back(static_cast<std::int64_t>(selected->id()));
                    identity.emplace_back(selected->version());
                    seller = Json(memory, std::move(identity));
                }
                detail::model_put(child, "seller", seller);
                items.emplace_back(std::move(child));
            }
            detail::model_put(orders, "data", items);
        }
        detail::model_put(value, "orders", orders);
        rows.emplace_back(std::move(value));
    }
    detail::model_put(result, "data", rows);
    return result;
}

template <class Request, class Child>
static Request modify(Request request, const Child& child, const Json& input) {
    request.orderByIdAsc().limit(integer(field(input, "parent_limit")));
    if (std::get<bool>(field(input, "include_deleted").data)) {
        request.withDeletedRows();
    }
    if (std::get<bool>(field(input, "empty_parents").data)) {
        request.filterWithJson(R"({"id":999})");
    }
    request.selectOrdersWith(child);
    return request;
}

static Json observe(UserContext& user_context, const Json& input) {
    auto memory = user_context.memory_resource();
    auto connection = user_context.make_resource_ref<SqliteConnection>();
    auto* database = user_context.get(connection).native_handle();
    auto schema = read_file(memory, "TEAQL_REQUEST_SCHEMA");
    auto data = read_file(memory, "TEAQL_REQUEST_ROWS");
    if (sqlite3_exec(database, schema.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK ||
        sqlite3_exec(database, data.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error("Load the authentic generated Top-N SQLite fixture");
    }
    auto original =
        domain::require_value(domain::serviceRuntimeFromConnection(user_context, connection));
    user_context.with_active_root("Platform", 1);
    user_context.set_user_identifier("fixture");
    user_context.set_trace_id("generated_top_n");
    user_context.set_sql_log_options(
        SqlLogOptions{.select = std::get<bool>(field(input, "logging").data),
                      .mutation = std::get<bool>(field(input, "logging").data)});
    user_context.clear_sql_logs();
    Json::Array events(memory);
    using Executor = domain::DataServiceExecutor;
    Executor::QueryMetadataObserver callback(
        std::allocator_arg,
        Allocator(memory),
        [memory, &events](const ExecutionMetadata& metadata) {
            auto event = detail::model_json(memory);
            detail::model_put(event, "metadata", debug_string(memory, metadata));
            detail::model_put(event,
                              "started_nanos",
                              std::chrono::duration_cast<std::chrono::nanoseconds>(
                                  metadata.started_at.time_since_epoch())
                                  .count());
            detail::model_put(event,
                              "ended_nanos",
                              std::chrono::duration_cast<std::chrono::nanoseconds>(
                                  metadata.ended_at.time_since_epoch())
                                  .count());
            events.emplace_back(std::move(event));
        });
    auto observed = user_context.make_ref<Executor>(
        user_context.get(original).with_query_metadata_observer(callback));
    user_context.register_executor(observed);
    auto Q = user_context.queries<domain::query_factory>();
    const bool minimal = std::get<bool>(field(input, "minimal").data);
    auto child = minimal ? Q.ordersMinimal() : Q.orders();
    child.orderByPriorityDesc().orderByIdAsc().pageOffset(integer(field(input, "child_offset")),
                                                          integer(field(input, "child_limit")));
    if (const auto* threshold = std::get_if<std::uint64_t>(&field(input, "threshold").data)) {
        child.topNProbeParentThreshold(*threshold);
    }
    if (std::get<bool>(field(input, "include_deleted").data)) {
        child.withDeletedRows();
    }
    if (std::get<bool>(field(input, "nested").data)) {
        child.selectSellerWith(minimal ? Q.companiesMinimal() : Q.companies());
    }
    auto parent = minimal ? Q.peopleMinimal() : Q.people();
    auto request = [&] {
        if (std::get<bool>(field(input, "after_purpose").data)) {
            return modify(std::move(parent)
                              .comment("Inspect per-parent generated Top-N")
                              .purpose("Qualify bounded probes and window relation loading"),
                          child,
                          input);
        }
        return modify(std::move(parent), child, input)
            .comment("Inspect per-parent generated Top-N")
            .purpose("Qualify bounded probes and window relation loading");
    }();
    auto before = debug_string(memory, request.query());
    auto& trace = user_context.make_resource<SqlTrace>(database);
    const auto& execution = request.executeForList(user_context).wait();
    auto output = detail::model_json(memory);
    detail::model_put(
        output, "result", execution ? people(memory, execution.value()) : Json(memory));
    detail::model_put(output,
                      "error",
                      execution ? Json(memory) : Json(memory, execution.error().to_string(memory)));
    Json::Array statements(memory);
    for (const auto& sql : trace.records()) {
        statements.emplace_back(sql);
    }
    if (trace.close() != SQLITE_OK) {
        throw std::runtime_error("Remove fixture-owned SQLite statement tracing");
    }
    detail::model_put(output, "physical_sql", statements);
    detail::model_put(output, "source_unchanged", before == debug_string(memory, request.query()));
    detail::model_put(output, "events", events);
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
        auto input = read_file(memory, "TEAQL_TOP_N_CASES");
        auto corpus = Json::parse(memory, input);
        if (!corpus) {
            throw std::runtime_error("Require complete generated Top-N JSON");
        }
        std::cout << "{\"input\":" << Json(memory, input).dump(memory) << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            {
                auto user_context = global.make_user_context();
                {
                    auto output = detail::model_json(user_context->memory_resource());
                    detail::model_put(output, "id", field(fixture, "id"));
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
