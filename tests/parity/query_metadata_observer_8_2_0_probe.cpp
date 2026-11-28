#include <cpp_native_metadata.hpp>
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

namespace domain = cpp_native_metadata;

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

static Json observe(UserContext& user_context, const Json& input) {
    auto memory = user_context.memory_resource();
    auto original = domain::setup(user_context);
    auto* database = user_context.get(original).transport.connection().native_handle();
    if (sqlite3_exec(
            database,
            "INSERT OR IGNORE INTO platform_data(id,name,version) VALUES(1,'fixture',1);"
            "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
            "VALUES(11,1,'private school',1,NULL,NULL,NULL,1),(12,1,'private school',2,NULL,NULL,NULL,1);",
            nullptr,
            nullptr,
            nullptr) != SQLITE_OK) {
        throw std::runtime_error("Prepare the actual generated metadata fixture");
    }
    user_context.set_trace_id("metadata_observer");
    user_context.set_user_identifier("fixture");
    user_context.set_sql_log_options(
        SqlLogOptions{.select = std::get<bool>(field(input, "logging").data),
                      .mutation = std::get<bool>(field(input, "logging").data)});
    user_context.clear_sql_logs();
    if (text(field(input, "population")) == "missing" &&
        sqlite3_exec(database,
                     "ALTER TABLE school_data RENAME TO hidden_school_data",
                     nullptr,
                     nullptr,
                     nullptr) != SQLITE_OK) {
        throw std::runtime_error("Prepare the actual missing-table metadata fixture");
    }
    Json::Array events(memory);
    using Executor = domain::DataServiceExecutor;
    using Callback = Executor::QueryMetadataObserver;
    auto make_callback = [&](const char* tag) {
        return Callback(std::allocator_arg,
                        Allocator(memory),
                        [memory, tag, &events, panics = text(field(input, "callback")) == "panic"](
                            const ExecutionMetadata& metadata) {
                            auto event = detail::model_json(memory);
                            detail::model_put(event, "callback", tag);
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
                            if (panics) {
                                throw std::runtime_error("expected metadata callback failure");
                            }
                        });
    };
    if (text(field(input, "callback")) != "none") {
        auto first = user_context.make_ref<Executor>(
            user_context.get(original).with_query_metadata_observer(make_callback("first")));
        if (std::get<bool>(field(input, "second_clone").data)) {
            auto second = user_context.make_ref<Executor>(
                user_context.get(first).with_query_metadata_observer(make_callback("second")));
            user_context.register_executor(second);
        } else {
            user_context.register_executor(first);
        }
    }
    auto Q = user_context.queries<domain::query_factory>();
    auto query =
        Q.schools().filterWithJson(R"({"name":"private school"})").orderByIdAsc().stream(1);
    if (text(field(input, "population")) == "empty") {
        query.filterWithJson(R"({"id":999})");
    }
    auto request = std::move(query)
                       .comment("Inspect provider metadata callbacks")
                       .purpose("Qualify trusted observation separately from operator diagnostics");
    auto output = detail::model_json(memory);
    Json::Array rows(memory);
    Json count(memory), error(memory);
    auto add_row = [&](const auto& entity) {
        Json::Array values(memory);
        values.emplace_back(entity.id());
        values.emplace_back(static_cast<std::uint64_t>(entity.version()));
        rows.emplace_back(std::move(values));
    };
    auto mode = text(field(input, "mode"));
    if (mode == "count") {
        const auto& result = request.executeForCount(user_context).wait();
        if (result) {
            count = Json(memory, result.value());
        } else {
            error = Json(memory, result.error().to_string(memory));
        }
    } else if (mode == "list") {
        const auto& result = request.executeForList(user_context).wait();
        if (result) {
            for (const auto& entity : result.value().data) {
                add_row(entity);
            }
        } else {
            error = Json(memory, result.error().to_string(memory));
        }
    } else {
        const auto& result = request.executeForStream(user_context).wait();
        if (result) {
            auto& stream = result.value().get();
            while (const auto* item = stream.wait_next()) {
                if (!*item) {
                    error = Json(memory, item->error().to_string(memory));
                    break;
                }
                add_row(item->value());
                if (mode == "stream_one") {
                    break;
                }
            }
            stream.cancel();
        } else {
            error = Json(memory, result.error().to_string(memory));
        }
    }
    detail::model_put(output, "rows", rows);
    detail::model_put(output, "count", count);
    detail::model_put(output, "error", error);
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
        auto input = read_file(memory, "TEAQL_METADATA_OBSERVER_CASES");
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
