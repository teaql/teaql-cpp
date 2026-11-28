#include <cpp_business_id_variants_8_2_0.hpp>
#include "fixture_value.hpp"
#include <teaql/core/query_debug.hpp>
#include <teaql/core/request_debug.hpp>
#include <teaql/data_service/sql_log_debug.hpp>
#include <teaql/runtime/log_model_debug.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sqlite3.h>
namespace domain = cpp_business_id_variants_8_2_0;

template <class Request>
static Json request_state(Memory r, const Request& request) {
    auto copy = request;
    auto output = detail::model_json(r);
    detail::model_put(output, "core", debug_string(r, request.coreQuery()));
    detail::model_put(output, "options", debug_string(r, request.queryOptions()));
    detail::model_put(output, "selection", debug_string(r, request.selection()));
    detail::model_put(output, "converted", debug_string(r, std::move(copy).intoQuery()));
    return output;
}

template <Entity T>
static Json snapshot(Memory r, const T& entity) {
    Json::Object output(r), loaded(r);
    auto descriptor = T::entity_descriptor(r);
    for (const auto& field : descriptor.properties) {
        loaded.emplace(String(field.name, r), Json(r, entity.is_field_loaded(field.name)));
    }
    for (const auto& relation : descriptor.relations) {
        loaded.emplace(String(relation.name, r), Json(r, entity.is_field_loaded(relation.name)));
    }
    T copy(std::allocator_arg, Allocator(r), entity);
    output.emplace("loaded", Json(r, loaded));
    output.emplace("json", std::move(copy).into_json(r));
    return Json(r, output);
}

template <class Factory, class Number, class Manual, class Lookup>
static Json
execute(UserContext& user_context, Factory Q, Manual manual, Lookup lookup, const Json& input) {
    auto r = user_context.memory_resource();
    auto number = Number::create(r, text(field(input, "text")));
    if (!number) {
        Json::Object error(r);
        error.emplace("error", Json(r, number.error()));
        return Json(r, error);
    }
    auto reference = manual(Q, number.value());
    auto query = lookup(Q, number.value());
    Json::Object output(r);
    output.emplace("value", Json(r, number.value().asStr()));
    output.emplace("manual", Json(r, debug_string(r, reference.query())));
    output.emplace("lookup", Json(r, debug_string(r, query.query())));
    output.emplace("manual_state", request_state(r, reference));
    output.emplace("lookup_state", request_state(r, query));
    auto operation = text(field(input, "operation"));
    if (operation == "larger") {
        query.limit(10);
    } else if (operation == "offset") {
        query.skip(2).limit(10);
    } else if (operation == "deleted") {
        query.withDeletedRows().limit(10);
    }
    output.emplace("after", Json(r, debug_string(r, query.query())));
    output.emplace("after_state", request_state(r, query));
    Json::Array rows(r);
    Json scalar(r), error(r);
    auto mode = text(field(input, "mode"));
    if (mode != "construct") {
        auto request = std::move(query)
                           .comment("Lookup a business identifier")
                           .purpose("Qualify typed lookup scope");
        if (mode == "count") {
            const auto& result = request.executeForCount(user_context).wait();
            if (result) {
                scalar = Json(r, result.value());
            } else {
                error = Json(r, result.error().to_string(r));
            }
        } else if (mode == "one") {
            const auto& result = request.executeForOne(user_context).wait();
            if (result) {
                if (result.value()) {
                    rows.emplace_back(snapshot(r, *result.value()));
                }
            } else {
                error = Json(r, result.error().to_string(r));
            }
        } else if (mode == "list") {
            const auto& result = request.executeForList(user_context).wait();
            if (result) {
                for (const auto& entity : result.value().data) {
                    rows.emplace_back(snapshot(r, entity));
                }
            } else {
                error = Json(r, result.error().to_string(r));
            }
        } else {
            const auto& result = request.executeForRows(user_context).wait();
            if (result) {
                for (const auto& row : result.value().data) {
                    Json::Object values(r);
                    for (const auto& [key, value] : row.iter()) {
                        values.emplace(String(key, r), Json(r, debug_string(r, value)));
                    }
                    rows.emplace_back(values);
                }
            } else {
                error = Json(r, result.error().to_string(r));
            }
        }
    }
    output.emplace("rows", Json(r, rows));
    output.emplace("scalar", std::move(scalar));
    output.emplace("error", std::move(error));
    Json::Array logs(r);
    for (const auto& entry : user_context.sql_logs()) {
        Json::Object log(r);
        Json::Array params(r), trace(r), trace_chain(r);
        for (const auto& value : entry.params) {
            params.emplace_back(debug_string(r, value));
        }
        for (const auto& node : entry.trace_path) {
            trace.emplace_back(debug_string(r, node));
        }
        for (const auto& node : entry.trace_chain) {
            trace_chain.emplace_back(debug_string(r, node));
        }
        log.emplace("operation", Json(r, debug_string(r, entry.operation)));
        log.emplace("audit_reason", entry.audit_reason ? Json(r, *entry.audit_reason) : Json(r));
        log.emplace("trace_chain", Json(r, trace_chain));
        log.emplace("sql", Json(r, entry.sql));
        log.emplace("params", Json(r, params));
        log.emplace("comment", entry.comment ? Json(r, *entry.comment) : Json(r));
        log.emplace("purpose", entry.purpose ? Json(r, *entry.purpose) : Json(r));
        log.emplace("debug_sql", Json(r, entry.debug_sql));
        log.emplace("pretty_sql", Json(r, entry.pretty_sql));
        log.emplace("context", Json(r, debug_string(r, entry.log_context)));
        log.emplace("trace", Json(r, trace));
        log.emplace("result_count", entry.result_count ? Json(r, *entry.result_count) : Json(r));
        log.emplace("result_type", entry.result_type ? Json(r, *entry.result_type) : Json(r));
        log.emplace("affected_rows", entry.affected_rows ? Json(r, *entry.affected_rows) : Json(r));
        log.emplace("summary", Json(r, entry.result_summary));
        logs.emplace_back(log);
    }
    output.emplace("logs", Json(r, logs));
    return Json(r, output);
}

static Json observe(UserContext& user_context, const Json& input) {
    auto connection = user_context.make_resource_ref<SqliteConnection>();
    const auto* path = std::getenv("TEAQL_BUSINESS_ID_LOOKUP_ROWS");
    if (!path) {
        throw std::runtime_error("Require the exact lookup SQL fixture");
    }
    std::ifstream file(path);
    std::ostringstream sql;
    sql << file.rdbuf();
    if (!file || sqlite3_exec(user_context.get(connection).native_handle(),
                              sql.str().c_str(),
                              nullptr,
                              nullptr,
                              nullptr) != SQLITE_OK) {
        throw std::runtime_error("Load the unchanged Business-ID lookup fixture");
    }
    domain::require_value(domain::serviceRuntimeFromConnection(user_context, connection));
    user_context.with_active_root("Tenant", 1);
    auto Q = user_context.queries<domain::query_factory>();
    if (text(field(input, "entity")) == "receipt") {
        return execute<domain::query_factory, domain::ReceiptNumber>(
            user_context,
            Q,
            [](auto& query, const auto& number) {
                return query.receipts().withReceiptNumberIs(number).limit(2);
            },
            [](auto& query, const auto& number) {
                return query.receiptByReceiptNumber(number);
            },
            input);
    }
    if (text(field(input, "entity")) == "ticket") {
        return execute<domain::query_factory, domain::TicketNumber>(
            user_context,
            Q,
            [](auto& query, const auto& number) {
                return query.tickets().withTicketNumberIs(number).limit(2);
            },
            [](auto& query, const auto& number) {
                return query.ticketByTicketNumber(number);
            },
            input);
    }
    throw std::runtime_error("Require a selected ordinary Business-ID lookup");
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        auto r = global.memory_resource();
        const auto* path = std::getenv("TEAQL_BUSINESS_ID_LOOKUP_CASES");
        if (!path) {
            throw std::runtime_error("Require the complete typed lookup corpus");
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            throw std::runtime_error("Read the complete typed lookup corpus");
        }
        String input(r);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(r, input);
        if (!corpus) {
            throw std::runtime_error("Require valid typed lookup JSON");
        }
        Json::Array cases(r);
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (text(field(field(fixture, "input"), "entity")) == "document") {
                continue;
            }
            auto record = detail::model_json(r);
            detail::model_put(record, "id", field(fixture, "id"));
            {
                auto user_context = global.make_user_context();
                {
                    auto observed = observe(*user_context, field(fixture, "input"));
                    detail::model_put(record, "value", Json(r, observed));
                }
                user_context.reset();
                if (global.live_user_bytes() != 0) {
                    throw std::runtime_error(
                        "Every typed lookup must release all User arena blocks");
                }
            }
            cases.emplace_back(std::move(record));
        }
        auto output = detail::model_json(r);
        detail::model_put(output, "input", input);
        detail::model_put(output, "scope", "ordinary");
        detail::model_put(output, "cases", cases);
        std::cout << output.dump(r) << '\n';
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
