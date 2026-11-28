// Current constant temporal observation; actual generated code owns bootstrap.
#pragma once
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include "../parity/fixture_value.hpp"
#include <chrono>
#include <thread>
#include <fstream>
#include <teaql/core/query_debug.hpp>
#include <cstdlib>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;

static Json database_view(Memory r, sqlite3* database) {
    Json::Object output(r);
    for (auto name : {"platform_data", "priority_data", "label_data", "teaql_id_space"}) {
        std::string sql = "SELECT * FROM " + std::string(name) + " ORDER BY " +
                          (std::string_view(name) == "teaql_id_space" ? "type_name" : "id");
        sqlite3_stmt* raw = nullptr;
        if (sqlite3_prepare_v2(database, sql.c_str(), -1, &raw, nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw, sqlite3_finalize);
        Json::Array rows(r);
        int status = SQLITE_OK;
        while ((status = sqlite3_step(statement.get())) == SQLITE_ROW) {
            Json::Object row(r);
            for (int index = 0; index < sqlite3_column_count(statement.get()); ++index) {
                Json value(r);
                switch (sqlite3_column_type(statement.get(), index)) {
                case SQLITE_NULL:
                    break;
                case SQLITE_INTEGER:
                    value = Json(
                        r, static_cast<std::int64_t>(sqlite3_column_int64(statement.get(), index)));
                    break;
                case SQLITE_FLOAT:
                    value = Json(r, sqlite3_column_double(statement.get(), index));
                    break;
                case SQLITE_TEXT:
                    value = Json(r,
                                 std::string_view(reinterpret_cast<const char*>(
                                                      sqlite3_column_text(statement.get(), index)),
                                                  static_cast<std::size_t>(sqlite3_column_bytes(
                                                      statement.get(), index))));
                    break;
                default:
                    throw std::runtime_error("Unexpected temporal fixture SQLite value");
                }
                row.emplace(sqlite3_column_name(statement.get(), index), std::move(value));
            }
            rows.emplace_back(row);
        }
        if (status != SQLITE_DONE) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        output.emplace(name, Json(r, rows));
    }
    return Json(r, output);
}

static std::int64_t signed_number(const Json& value) {
    if (auto* signed_value = std::get_if<std::int64_t>(&value.data)) {
        return *signed_value;
    }
    return static_cast<std::int64_t>(std::get<std::uint64_t>(value.data));
}

static Json observe(GlobalContext& global, const Json& input) {
    auto r = global.memory_resource();
    auto wall = Timestamp::now().as_millis();
    auto system_wall = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    auto monotonic = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    auto monotonic_advances =
        std::chrono::steady_clock::now() - monotonic >= std::chrono::milliseconds(1);
    auto connection = global.make_resource_ref<SqliteConnection>();
    auto inspection_user_context = global.make_user_context();
    auto* database =
        inspection_user_context->get(inspection_user_context->rebind_global(connection))
            .native_handle();
    const auto inspection_bytes = global.live_user_bytes();
    auto require_reclaimed = [&] {
        if (global.live_user_bytes() != inspection_bytes) {
            throw std::logic_error("Temporal observer retained a closed operation Context");
        }
    };
    auto business_millis = signed_number(field(input, "business_millis"));
    auto create = [&](UserContext& user_context, std::string_view mode) {
        auto& module = mode == "plain"      ? domain::module(user_context)
                       : mode == "checker"  ? domain::moduleWithCheckers(user_context)
                       : mode == "behavior" ? domain::moduleWithBehaviors(user_context)
                                            : domain::moduleWithBehaviorsAndCheckers(user_context);
        auto& schema_provider = user_context.make<domain::LocalSchemaProvider>();
        assemble_generated_sqlite_runtime<domain::DataServiceExecutor>(
            user_context, module, user_context.rebind_global(connection), schema_provider);
        auto seconds = business_millis / 1000;
        auto remainder = business_millis % 1000;
        if (remainder < 0) {
            --seconds;
            remainder += 1000;
        }
        auto& clock = user_context.make<FixedBusinessClock>(
            UtcDateTime::from_timestamp(seconds, static_cast<std::uint32_t>(remainder * 1000000))
                .value());
        user_context.set_business_clock(user_context, clock);
        user_context.disable_sql_log();
    };
    auto warmup = global.make_user_context();
    create(*warmup, "combined");
    const auto& initial = warmup->ensure_schema().wait();
    if (!initial) {
        Json::Object output(r);
        output.emplace("wall_millis", Json(r, wall));
        output.emplace("system_wall_millis", Json(r, system_wall));
        output.emplace("monotonic_advances", Json(r, monotonic_advances));
        output.emplace("warmup_error", Json(r, initial.error().to_string(r)));
        warmup.reset();
        require_reclaimed();
        return Json(r, output);
    }
    warmup.reset();
    auto state = text(field(input, "state"));
    std::string_view fixture_sql;
    if (state == "empty") {
        fixture_sql = "DELETE FROM label_data;DELETE FROM priority_data;DELETE FROM platform_data;";
    } else if (state == "corrupt") {
        fixture_sql =
            "UPDATE priority_data SET name='stale',instant=0,clock='stale',optional_clock=NULL,created_at=0,updated_at=0 WHERE id=1;";
    } else if (state == "missing") {
        fixture_sql = "DELETE FROM label_data WHERE id=32;DELETE FROM priority_data WHERE id=22;";
    } else if (state == "deleted") {
        fixture_sql = "UPDATE priority_data SET version=-1 WHERE id=1;";
    } else if (state == "extra") {
        fixture_sql =
            "INSERT INTO label_data(id,code,platform,priority,version) VALUES(99,'CUSTOM',1,1,7);";
    } else if (state != "existing") {
        throw std::runtime_error("Unknown temporal fixture state");
    }
    if (sqlite3_exec(database, std::string(fixture_sql).c_str(), nullptr, nullptr, nullptr) !=
        SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    Json::Array rounds(r);
    auto count = std::get<std::uint64_t>(field(input, "rounds").data);
    for (std::uint64_t index = 0; index < count; ++index) {
        auto wall =
            signed_number(field(input, "wall_millis")) +
            static_cast<std::int64_t>(index + 1) * signed_number(field(input, "tick_per_round"));
        if (setenv("TEAQL_TEST_SAMPLE_WALL_MILLIS", std::to_string(wall).c_str(), 1) != 0) {
            throw std::runtime_error("Cannot configure fixture wall clock");
        }
        auto user_context = global.make_user_context();
        create(*user_context, text(field(input, "module")));
        if (std::get<bool>(field(input, "logging").data)) {
            user_context->enable_all_sql_log();
        }
        auto before = database_view(r, database);
        const auto& result = user_context->ensure_schema().wait();
        Json::Object round(r);
        round.emplace("before", std::move(before));
        round.emplace("after", database_view(r, database));
        round.emplace("error", result ? Json(r) : Json(r, result.error().to_string(r)));
        auto root = user_context->require_active_root("Platform");
        round.emplace("root", root ? Json(r, root.value().get().id) : Json(r));
        auto business_time = user_context->business_time();
        round.emplace("business_millis",
                      Json(r,
                           business_time.timestamp() * 1000 +
                               business_time.timestamp_subsec_nanos() / 1000000));
        Json::Array evidence(r), logs(r);
        for (const auto& value : user_context->last_fix_evidence()) {
            Json::Object item(r);
            item.emplace("entity", Json(r, value.entity_type));
            item.emplace("path", Json(r, value.model_path));
            item.emplace("source", Json(r, fix_evidence_source_name(value.source)));
            item.emplace("label", Json(r, value.source_label));
            evidence.emplace_back(item);
        }
        for (const auto& entry : user_context->sql_logs()) {
            Json::Object item(r);
            item.emplace("sql", Json(r, entry.sql));
            item.emplace("comment", entry.comment ? Json(r, *entry.comment) : Json(r));
            item.emplace("purpose", entry.purpose ? Json(r, *entry.purpose) : Json(r));
            item.emplace("audit_as", entry.audit_reason ? Json(r, *entry.audit_reason) : Json(r));
            Json::Array parameters(r);
            for (const auto& parameter : entry.params) {
                parameters.emplace_back(debug_string(r, parameter));
            }
            item.emplace("params", Json(r, parameters));
            logs.emplace_back(item);
        }
        round.emplace("evidence", Json(r, evidence));
        round.emplace("logs", Json(r, logs));
        user_context.reset();
        round.emplace("wall_millis", Json(r, Timestamp::now().as_millis()));
        round.emplace("after_close", database_view(r, database));
        require_reclaimed();
        rounds.emplace_back(round);
    }
    if (setenv("TEAQL_TEST_SAMPLE_WALL_MILLIS",
               std::to_string(signed_number(field(input, "wall_millis"))).c_str(),
               1) != 0) {
        throw std::runtime_error("Cannot restore fixture wall clock");
    }
    Json::Object output(r);
    output.emplace("wall_millis", Json(r, Timestamp::now().as_millis()));
    output.emplace("system_wall_millis", Json(r, system_wall));
    output.emplace("monotonic_advances", Json(r, monotonic_advances));
    output.emplace("rounds", Json(r, rounds));
    return Json(r, output);
}

static void set_wall(std::int64_t wall) {
    if (setenv("TEAQL_TEST_SAMPLE_WALL_MILLIS", std::to_string(wall).c_str(), 1) != 0) {
        throw std::runtime_error("Cannot configure the temporal observer wall clock");
    }
}

static Json boundaries(Memory r) {
    const auto* old = std::getenv("TEAQL_TEST_SAMPLE_WALL_MILLIS");
    std::optional<std::string> previous = old ? std::optional<std::string>(old) : std::nullopt;
    Json::Array results(r);
    for (auto wall : {-1001ll, -1ll, 0ll, 1ll, 1790812800123ll}) {
        set_wall(wall);
        for (std::string_view mode : {"timestamp", "utc", "negative_value"}) {
            Json::Object item(r);
            item.emplace("wall_millis", Json(r, wall));
            item.emplace("mode", Json(r, mode));
            bool failed = false;
            Json value(r);
            try {
                Json::Array numbers(r);
                if (mode == "timestamp") {
                    numbers.emplace_back(Timestamp::now().as_millis());
                } else if (mode == "utc") {
                    auto utc = UtcDateTime::now();
                    numbers.emplace_back(utc.timestamp() * 1000 +
                                         utc.timestamp_subsec_nanos() / 1000000);
                } else {
                    auto utc = UtcDateTime::from_timestamp(-1, 999000000).value();
                    numbers.emplace_back(Timestamp(-1).as_millis());
                    numbers.emplace_back(utc.timestamp() * 1000 +
                                         utc.timestamp_subsec_nanos() / 1000000);
                }
                value = Json(r, numbers);
            } catch (const std::out_of_range& error) {
                if (std::string_view(error.what()) != "system time before Unix epoch") {
                    throw;
                }
                std::cerr << "temporal_boundary_caught wall=" << wall << " mode=" << mode << " "
                          << error.what() << '\n';
                failed = true;
            }
            item.emplace("failed", Json(r, failed));
            item.emplace("value", std::move(value));
            results.emplace_back(item);
        }
    }
    if (previous) {
        if (setenv("TEAQL_TEST_SAMPLE_WALL_MILLIS", previous->c_str(), 1) != 0) {
            throw std::runtime_error("Cannot restore the boundary wall clock");
        }
    } else if (unsetenv("TEAQL_TEST_SAMPLE_WALL_MILLIS") != 0) {
        throw std::runtime_error("Cannot restore the boundary wall clock environment");
    }
    return Json(r, results);
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto r = input_global.memory_resource();
        const auto* path = std::getenv("TEAQL_CONSTANT_TEMPORAL_CASES");
        if (!path) {
            throw std::runtime_error("Require complete current temporal inputs");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(r);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(r, input);
        if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.constant_temporal_cases.v1") {
            throw std::runtime_error("Invalid current temporal corpus");
        }
        auto boundary = boundaries(r);
        std::cout << "{\"input\":" << Json(r, input).dump(r)
                  << ",\"kind\":" << Json(r, std::string_view(TEAQL_CONSTANT_TEMPORAL_KIND)).dump(r)
                  << ",\"boundaries\":" << boundary.dump(r) << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (text(field(fixture, "kind")) != TEAQL_CONSTANT_TEMPORAL_KIND) {
                continue;
            }
            if (!first) {
                std::cout << ',';
            }
            first = false;
            set_wall(signed_number(field(field(fixture, "input"), "wall_millis")));
            GlobalContext global;
            auto destination = global.memory_resource();
            auto value = observe(global, field(fixture, "input"));
            Json::Object record(destination);
            record.emplace("id", Json(destination, field(fixture, "id")));
            record.emplace("value", std::move(value));
            std::cout << Json(destination, record).dump(destination);
        }
        std::cout << "]}\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
