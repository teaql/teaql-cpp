// Shared current identity observer; generated runtime performs every bootstrap.
#pragma once
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include <cstdlib>
#include <fstream>
#include <sqlite3.h>
#include <iostream>

using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view key) {
    const auto& object = std::get<Json::Object>(value.data);
    auto found = object.find(key);
    if (found == object.end()) {
        throw std::runtime_error("Missing constant identity input field");
    }
    return found->second;
}

std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

static Json table(Memory r, sqlite3* database, std::string_view name) {
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(database,
                           "SELECT count(*) FROM sqlite_master WHERE type='table' AND name=?1",
                           -1,
                           &raw,
                           nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> exists(raw, sqlite3_finalize);
    sqlite3_bind_text(raw, 1, name.data(), static_cast<int>(name.size()), SQLITE_TRANSIENT);
    if (sqlite3_step(raw) != SQLITE_ROW) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    if (!sqlite3_column_int64(raw, 0)) {
        return Json(r);
    }
    exists.reset();
    String query("SELECT * FROM ", r);
    query += name;
    query += " ORDER BY 1";
    if (sqlite3_prepare_v2(database, query.c_str(), -1, &raw, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw, sqlite3_finalize);
    Json::Array rows(r);
    int status;
    while ((status = sqlite3_step(raw)) == SQLITE_ROW) {
        Json::Object row(r);
        for (int index = 0; index < sqlite3_column_count(raw); ++index) {
            Json value(r);
            switch (sqlite3_column_type(raw, index)) {
            case SQLITE_NULL:
                break;
            case SQLITE_INTEGER:
                value = Json(r, static_cast<std::int64_t>(sqlite3_column_int64(raw, index)));
                break;
            case SQLITE_FLOAT:
                value = Json(r, sqlite3_column_double(raw, index));
                break;
            default:
                value = Json(
                    r,
                    std::string_view(reinterpret_cast<const char*>(sqlite3_column_text(raw, index)),
                                     static_cast<std::size_t>(sqlite3_column_bytes(raw, index))));
                break;
            }
            row.emplace(String(sqlite3_column_name(raw, index), r), std::move(value));
        }
        rows.emplace_back(row);
    }
    if (status != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    return Json(r, rows);
}

static Json snapshot(Memory r, sqlite3* database) {
    Json::Object result(r);
    result.emplace("platform", table(r, database, "platform_data"));
    result.emplace("status", table(r, database, "status_data"));
    result.emplace("ids", table(r, database, "teaql_id_space"));
    return Json(r, result);
}

static void fixture_sql(sqlite3* database, const char* query) {
    if (sqlite3_exec(database, query, nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

static Json observe(GlobalContext& global, const Json& input) {
    auto r = global.memory_resource();
    auto connection = global.make_resource_ref<SqliteConnection>();
    auto inspection_user_context = global.make_user_context();
    auto* database =
        inspection_user_context->get(inspection_user_context->rebind_global(connection))
            .native_handle();
    const auto inspection_bytes = global.live_user_bytes();
    auto create = [&] {
        auto owner = global.make_user_context();
        auto& user_context = *owner;
        auto mode = text(field(input, "module"));
        auto& module = mode == "plain"      ? domain::module(user_context)
                       : mode == "checker"  ? domain::moduleWithCheckers(user_context)
                       : mode == "behavior" ? domain::moduleWithBehaviors(user_context)
                                            : domain::moduleWithBehaviorsAndCheckers(user_context);
        auto& schema_provider = user_context.make<domain::LocalSchemaProvider>();
        assemble_generated_sqlite_runtime<domain::DataServiceExecutor>(
            user_context, module, user_context.rebind_global(connection), schema_provider);
        return owner;
    };
    auto state = text(field(input, "state"));
    Json warmup_error(r);
    if (state != "fresh") {
        auto user_context = create();
        const auto& result = user_context->ensure_schema().wait();
        if (!result) {
            warmup_error = Json(r, result.error().to_string(r));
        }
        user_context.reset();
        if (std::holds_alternative<std::monostate>(warmup_error.data)) {
            if (state == "drift") {
                fixture_sql(database,
                            "UPDATE status_data SET code='STALE',version=3 WHERE code='BASIC'");
            }
            if (state == "missing") {
                fixture_sql(database, "DELETE FROM status_data WHERE code='BASIC'");
            }
            if (state == "deleted") {
                fixture_sql(database, "UPDATE status_data SET version=-1 WHERE code='BASIC'");
            }
            if (state == "extra") {
                fixture_sql(
                    database,
                    "INSERT INTO status_data(id,platform,code,version) VALUES(777,1,'EXTRA',4)");
            }
        }
    }
    Json::Array rounds(r);
    auto count = std::get<std::uint64_t>(field(input, "rounds").data);
    for (unsigned index = 0; index < count; ++index) {
        Json::Object round(r);
        round.emplace("before", snapshot(r, database));
        auto user_context = create();
        const auto& result = user_context->ensure_schema().wait();
        round.emplace("error", result ? Json(r) : Json(r, result.error().to_string(r)));
        auto root = user_context->require_active_root("Platform");
        round.emplace("root",
                      root ? Json(r, root.value().get().id) : Json(r, root.error().to_string(r)));
        round.emplace("after", snapshot(r, database));
        user_context.reset();
        round.emplace("after_close", snapshot(r, database));
        rounds.emplace_back(round);
    }
    Json::Object out(r);
    out.emplace("warmup_error", std::move(warmup_error));
    out.emplace("rounds", Json(r, rounds));
    if (global.live_user_bytes() != inspection_bytes) {
        throw std::runtime_error("Identity observer retained a closed operation Context");
    }
    return Json(r, out);
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto r = input_global.memory_resource();
        const auto* path = std::getenv("TEAQL_CONSTANT_ID_CASES");
        if (!path) {
            throw std::runtime_error("Require the complete current identity corpus");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(r);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(r, input);
        if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.constant_id_cases.v1") {
            throw std::runtime_error("Invalid current identity corpus");
        }
        std::cout << "{\"input\":" << Json(r, input).dump(r)
                  << ",\"kind\":" << Json(r, std::string_view(TEAQL_CONSTANT_ID_KIND)).dump(r)
                  << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (text(field(fixture, "kind")) != TEAQL_CONSTANT_ID_KIND) {
                continue;
            }
            if (!first) {
                std::cout << ',';
            }
            first = false;
            GlobalContext global;
            auto destination = global.memory_resource();
            auto value = observe(global, field(fixture, "input"));
            auto record = detail::model_json(destination);
            detail::model_put(record, "id", field(fixture, "id"));
            detail::model_put(record, "value", std::move(value));
            std::cout << record.dump(destination);
        }
        std::cout << "]}\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
