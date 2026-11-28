// Observe actual current sample entry; generated runtime owns planning and Save.
#pragma once
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include "../parity/fixture_value.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>
using namespace teaql;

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

static Json physical(Memory r, sqlite3* database) {
    auto out = detail::model_json(r);
    for (auto name :
         {"platform_data", "device_data", "profile_data", "school_data", "teaql_id_space"}) {
        detail::model_put(out, name, table(r, database, name));
    }
    detail::model_put(out, "autocommit", sqlite3_get_autocommit(database) != 0);
    return out;
}

static void fixture_sql(sqlite3* database, std::string_view query) {
    std::string value(query);
    if (sqlite3_exec(database, value.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

static Json table_rows(Memory r, sqlite3* database, std::string_view name) {
    auto values = table(r, database, name);
    Json::Array rows(r);
    for (const auto& row : std::get<Json::Array>(values.data)) {
        Json::Array fields(r);
        for (auto field_name : {"id", "name", "platform", "version"}) {
            fields.emplace_back(field(row, field_name));
        }
        rows.emplace_back(fields);
    }
    return Json(r, rows);
}

static Json observe(UserContext& user_context,
                    sqlite3* database,
                    Memory destination,
                    const Json& input,
                    const char*& stage) {
    user_context.with_active_root("Platform", 1);
    fixture_sql(
        database,
        "CREATE TABLE platform_data(id INTEGER PRIMARY KEY,name TEXT,version INTEGER);CREATE TABLE device_data(id INTEGER PRIMARY KEY,name TEXT,platform INTEGER,version INTEGER);CREATE TABLE profile_data(id INTEGER PRIMARY KEY,name TEXT,platform INTEGER,version INTEGER);CREATE TABLE school_data(id INTEGER PRIMARY KEY,name TEXT,platform INTEGER,version INTEGER);");
    if (std::get<bool>(field(input, "root").data)) {
        fixture_sql(database, "INSERT INTO platform_data VALUES(1,'existing root',1);");
    }
    if (auto* target = optional(input, "fault_model")) {
        auto model = text(*target);
        if (model != "device" && model != "profile" && model != "school") {
            throw std::runtime_error("Invalid sample trigger model");
        }
        auto fail_at = std::get<std::uint64_t>(field(input, "fail_at").data);
        fixture_sql(database,
                    "CREATE TRIGGER sample_failure BEFORE INSERT ON " + std::string(model) +
                        "_data WHEN NEW.id=" + std::to_string(fail_at) +
                        " BEGIN SELECT RAISE(ABORT,'sample fixture write failed'); END;");
    }
    if (auto* error = optional(input, "root_query_error"); error && std::get<bool>(error->data)) {
        fixture_sql(database, "DROP TABLE platform_data;");
    }
    auto scale_name = text(field(input, "scale"));
    auto scale = scale_name == "Tiny"    ? SampleDataScale::Tiny
                 : scale_name == "Small" ? SampleDataScale::Small
                                         : SampleDataScale::Medium;
    auto seed = std::get<std::uint64_t>(field(input, "seed").data);
    Json::Array rounds(destination);
    for (std::uint64_t index = 0; index < std::get<std::uint64_t>(field(input, "rounds").data);
         ++index) {
        auto before = physical(destination, database);
        stage = "sample";
        const auto& result = domain::generateSampleData(user_context, {scale, seed}).wait();
        stage = "collect";
        auto report = detail::model_json(destination);
        if (result) {
            auto counts = detail::model_json(destination);
            for (const auto& [name, count] : result.value().generated) {
                detail::model_put(counts, name, Json(destination, std::uint64_t(count)));
            }
            Json::Array skipped(destination);
            for (const auto& entry : result.value().skipped) {
                auto item = detail::model_json(destination);
                detail::model_put(item, "entity", entry.entity);
                detail::model_put(item, "reason", entry.reason);
                skipped.emplace_back(std::move(item));
            }
            detail::model_put(report, "generated", std::move(counts));
            detail::model_put(report, "skipped", Json(destination, skipped));
            detail::model_put(report, "error", Json(destination));
        } else {
            detail::model_put(report, "error", result.error().to_string(destination));
        }
        auto tables = detail::model_json(destination);
        for (auto name : {"device_data", "profile_data", "school_data"}) {
            detail::model_put(tables, name, table_rows(destination, database, name));
        }
        auto round = detail::model_json(destination);
        detail::model_put(round, "report", std::move(report));
        detail::model_put(round, "tables", std::move(tables));
        detail::model_put(round, "before", std::move(before));
        detail::model_put(round, "after", physical(destination, database));
        rounds.emplace_back(std::move(round));
    }
    auto output = detail::model_json(destination);
    detail::model_put(output, "rounds", Json(destination, rounds));
    return output;
}

int main() {
    static_assert(std::string_view(TEAQL_SAMPLE_WORKFLOWS_SCOPE) == "execution" ||
                  std::string_view(TEAQL_SAMPLE_WORKFLOWS_SCOPE) == "automatic_schema");
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto input_resource = input_global.memory_resource();
        const auto* path = std::getenv("TEAQL_SAMPLE_WORKFLOWS_CASES");
        if (!path) {
            throw std::runtime_error("Require complete sample workflow inputs");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(input_resource);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(input_resource, input);
        if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.sample_workflows_cases.v1") {
            throw std::runtime_error("Invalid current sample workflow corpus");
        }
        std::cout << "{\"input\":" << Json(input_resource, input).dump(input_resource)
                  << ",\"scope\":"
                  << Json(input_resource, std::string_view(TEAQL_SAMPLE_WORKFLOWS_SCOPE))
                         .dump(input_resource)
                  << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            auto family = text(field(fixture, "family"));
            auto automatic = family == "automatic_schema";
            if (text(field(fixture, "kind")) != "relations" ||
                automatic !=
                    (std::string_view(TEAQL_SAMPLE_WORKFLOWS_SCOPE) == "automatic_schema")) {
                continue;
            }
            if (!first) {
                std::cout << ',';
            }
            first = false;
            ContextLimits limits;
            limits.user.max_bytes = 1024ull * 1024 * 1024;
            limits.max_live_user_bytes = limits.user.max_bytes;
            GlobalContext global(std::pmr::new_delete_resource(), 4096, limits);
            auto destination = global.memory_resource();
            auto connection = global.make_resource_ref<SqliteConnection>();
            auto inspection_user_context = global.make_user_context();
            auto* database =
                inspection_user_context->get(inspection_user_context->rebind_global(connection))
                    .native_handle();
            auto baseline = global.live_user_bytes();
            auto user_context = global.make_user_context();
            const char* stage = "assembly";
            Json output(destination);
            try {
                auto& module = domain::moduleWithBehaviorsAndCheckers(*user_context);
                auto& schema = user_context->make<domain::LocalSchemaProvider>();
                assemble_generated_sqlite_runtime<domain::DataServiceExecutor>(
                    *user_context, module, user_context->rebind_global(connection), schema);
                if (automatic) {
                    output = detail::model_json(destination);
                    detail::model_put(output, "before", physical(destination, database));
                    stage = "schema";
                    const auto& result = user_context->ensure_schema().wait();
                    detail::model_put(
                        output,
                        "error",
                        result ? Json(destination)
                               : Json(destination, result.error().to_string(destination)));
                    auto root = user_context->require_active_root("Platform");
                    detail::model_put(output,
                                      "root",
                                      root ? Json(destination, root.value().get().id)
                                           : Json(destination));
                    detail::model_put(output, "after", physical(destination, database));
                } else {
                    output = observe(
                        *user_context, database, destination, field(fixture, "input"), stage);
                }
                auto stats = user_context->allocation_stats();
                std::cerr << "sample_workflow_summary case=" << text(field(fixture, "id"))
                          << " stage=" << stage << " user_peak=" << stats.peak_bytes
                          << " user_objects=" << stats.issued_objects
                          << " global_peak=" << global.allocation_stats().peak_bytes << '\n';
            } catch (const MemoryLimitError&) {
                auto stats = user_context->allocation_stats();
                std::cerr << "sample_workflow_budget case=" << text(field(fixture, "id"))
                          << " stage=" << stage << " user_peak=" << stats.peak_bytes
                          << " user_objects=" << stats.issued_objects
                          << " global_peak=" << global.allocation_stats().peak_bytes << '\n';
                throw;
            }
            user_context.reset();
            if (global.live_user_bytes() != baseline) {
                throw std::logic_error("Sample workflow retained a closed operation Context");
            }
            detail::model_put(output, "after_close", physical(destination, database));
            auto record = detail::model_json(destination);
            detail::model_put(record, "id", Json(destination, field(fixture, "id")));
            detail::model_put(record, "value", std::move(output));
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
