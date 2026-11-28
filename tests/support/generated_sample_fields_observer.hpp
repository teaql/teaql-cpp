// Shared observer for the complete current temporal and optional-JSON fixtures.
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sqlite3.h>
#include <thread>

using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view key) {
    const auto& object = std::get<Json::Object>(value.data);
    auto found = object.find(key);
    if (found == object.end()) {
        throw std::runtime_error("Missing sample fixture field");
    }
    return found->second;
}

std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

constexpr std::string_view sample_schema =
    "CREATE TABLE platform_data(id INTEGER PRIMARY KEY,name TEXT,version INTEGER);"
    "CREATE TABLE sample_record_data(id INTEGER PRIMARY KEY,platform INTEGER,label TEXT,quantity INTEGER,zero_bound INTEGER,negative_max INTEGER,signed_max INTEGER,wide_max INTEGER,negative_bound TEXT,amount NUMERIC(19,7),height REAL,optional_count INTEGER,active BOOLEAN,disabled BOOLEAN,optional_active BOOLEAN,day DATE,optional_day DATE,recorded_at INTEGER,optional_recorded_at INTEGER,clock_text TEXT,optional_clock_text TEXT,ratio REAL,payload TEXT,version INTEGER);"
    "CREATE TABLE sample_link_data(id INTEGER PRIMARY KEY,first_record INTEGER,second_record INTEGER,name TEXT,version INTEGER);";

void execute(sqlite3* database, const char* sql) {
    if (sqlite3_exec(database, sql, nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

Statement prepare(sqlite3* database, const char* sql) {
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    return Statement(statement, sqlite3_finalize);
}

Json snapshot(Memory r, sqlite3* database) {
    auto out = detail::model_json(r);
    for (auto table : {"platform_data", "sample_record_data", "sample_link_data"}) {
        String query("SELECT * FROM ", r);
        query.append(table);
        query.append(" LIMIT 0");
        auto columns = prepare(database, query.c_str());
        query.assign("SELECT json_object(");
        for (int index = 0; index < sqlite3_column_count(columns.get()); ++index) {
            if (index != 0) {
                query.push_back(',');
            }
            auto name = sqlite3_column_name(columns.get(), index);
            query.push_back('\'');
            query.append(name);
            query.append("',\"");
            query.append(name);
            query.push_back('"');
        }
        columns.reset();
        query.append(") FROM ");
        query.append(table);
        query.append(" ORDER BY id");
        auto statement = prepare(database, query.c_str());
        Json::Array rows(r);
        int status = SQLITE_OK;
        while ((status = sqlite3_step(statement.get())) == SQLITE_ROW) {
            auto value = Json::parse(r,
                                     std::string_view(reinterpret_cast<const char*>(
                                         sqlite3_column_text(statement.get(), 0))));
            if (!value) {
                throw std::runtime_error("Invalid physical sample row JSON");
            }
            rows.emplace_back(std::move(*value));
        }
        if (status != SQLITE_DONE) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        detail::model_put(out, table, rows);
    }
    detail::model_put(out, "autocommit", sqlite3_get_autocommit(database) != 0);
    return out;
}

Json observe(GlobalContext& global, Memory destination, const Json& fixture) {
    const auto& input = field(fixture, "input");
    auto clock_text = std::to_string(std::get<std::uint64_t>(field(input, "wall_millis").data));
    // This synchronous test process changes its clock before creating the next Context.
    if (setenv("TEAQL_TEST_SAMPLE_WALL_MILLIS", clock_text.c_str(), 1) != 0) {
        throw std::runtime_error("Cannot select the test process clock");
    }
    auto wall = Timestamp::now().millis;
    auto system_wall = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    auto monotonic = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    auto monotonic_advances =
        std::chrono::steady_clock::now() - monotonic >= std::chrono::milliseconds(1);
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto& config = user_context->make<domain::ServiceRuntimeConfig>(":memory:");
    auto executor = require_value(domain::serviceRuntime(*user_context, config));
    auto* database = user_context->get(executor).transport.connection().native_handle();
    user_context->with_active_root("Platform", 1);
    user_context->disable_sql_log();
    auto& business_clock = user_context->make<FixedBusinessClock>(
        UtcDateTime::from_timestamp(1'700'000'000, 0).value());
    user_context->set_business_clock(*user_context, business_clock);
    String schema(sample_schema, r);
    if (std::string_view(TEAQL_SAMPLE_FIELDS_KIND) == "temporal") {
        schema.erase(schema.find(",payload TEXT"), std::string_view(",payload TEXT").size());
    }
    execute(database, schema.c_str());
    if (std::get<bool>(field(input, "root").data)) {
        execute(database, "INSERT INTO platform_data VALUES(1,'existing root',1);");
    }
    Json::Array rounds(r);
    auto scale =
        text(field(input, "scale")) == "Tiny" ? SampleDataScale::Tiny : SampleDataScale::Small;
    auto seed = std::get<std::uint64_t>(field(input, "seed").data);
    for (std::uint64_t index = 0; index < std::get<std::uint64_t>(field(input, "rounds").data);
         ++index) {
        auto round = detail::model_json(r);
        detail::model_put(round, "before", snapshot(r, database));
        const auto& result = domain::generateSampleData(*user_context, {scale, seed}).wait();
        auto report = detail::model_json(r);
        if (result) {
            auto generated = detail::model_json(r);
            for (const auto& [name, count] : result.value().generated) {
                detail::model_put(generated, name, Json(r, std::uint64_t(count)));
            }
            Json::Array skipped(r);
            for (const auto& skip : result.value().skipped) {
                auto item = detail::model_json(r);
                detail::model_put(item, "entity", skip.entity);
                detail::model_put(item, "reason", skip.reason);
                skipped.emplace_back(std::move(item));
            }
            detail::model_put(report, "generated", generated);
            detail::model_put(report, "skipped", skipped);
            detail::model_put(report, "error", Json(r));
        } else {
            detail::model_put(report, "error", result.error().to_string(r));
        }
        detail::model_put(round, "report", report);
        detail::model_put(round, "after", snapshot(r, database));
        rounds.emplace_back(std::move(round));
    }
    auto value = detail::model_json(r);
    detail::model_put(value, "wall_millis", Json(r, wall));
    detail::model_put(value, "system_wall_millis", Json(r, static_cast<std::int64_t>(system_wall)));
    detail::model_put(value, "monotonic_advances", monotonic_advances);
    detail::model_put(value, "rounds", rounds);
    auto out = detail::model_json(r);
    detail::model_put(out, "id", field(fixture, "id"));
    detail::model_put(out, "value", value);
    return Json(destination, out);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    ContextLimits limits;
    limits.user.max_bytes = 1024ull * 1024 * 1024;
    limits.max_live_user_bytes = 2 * limits.user.max_bytes;
    GlobalContext global(std::pmr::new_delete_resource(), 4096, limits);
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_SAMPLE_FIELDS_CASES");
    if (!path) {
        throw std::runtime_error("Require complete current sample-field inputs");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.generated_sample_fields_cases.v1") {
        throw std::runtime_error("Invalid current sample-field corpus");
    }
    Json::Array cases(r);
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        if (text(field(field(fixture, "input"), "kind")) == TEAQL_SAMPLE_FIELDS_KIND) {
            cases.emplace_back(observe(global, r, fixture));
        }
    }
    auto out = detail::model_json(r);
    detail::model_put(out, "input", input);
    detail::model_put(out, "kind", TEAQL_SAMPLE_FIELDS_KIND);
    detail::model_put(out, "cases", cases);
    std::cout << out.dump(r) << '\n';
}
