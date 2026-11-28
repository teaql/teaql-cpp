// Shared current configured-type observer; generated domain APIs remain untouched.
#include <teaql/core/query_debug.hpp>
#include <teaql/runtime/log_model_debug.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>
using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view key) {
    const auto& object = std::get<Json::Object>(value.data);
    auto found = object.find(key);
    if (found == object.end()) {
        throw std::runtime_error("Missing sample-type fixture field");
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

static void execute(sqlite3* database, std::string_view query) {
    std::string text(query);
    if (sqlite3_exec(database, text.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

static Json snapshot(Memory r, sqlite3* database) {
    auto output = detail::model_json(r);
    for (auto name : {"platform_data", "priority_data", "sample_item_data"}) {
        auto data = table(r, database, name);
        auto entry = detail::model_json(r);
        auto present = !std::holds_alternative<std::monostate>(data.data);
        detail::model_put(entry, "present", present);
        if (present) {
            detail::model_put(entry, "rows", data);
        } else {
            detail::model_put(entry, "rows", Json(r, Json::Array(r)));
        }
        detail::model_put(output, name, entry);
    }
    detail::model_put(output, "autocommit", sqlite3_get_autocommit(database) != 0);
    return output;
}

static String trace_string(Memory r, const TraceChain& trace) {
    String result(r);
    DebugWriter writer(result, {});
    writer.sequence(trace, DefaultDebugElement{});
    return result;
}

struct CurrentDomain {
    using Executor = domain::DataServiceExecutor;
    using Schema = domain::LocalSchemaProvider;

    static RuntimeModule& module(UserContext& user_context, std::string_view mode) {
        if (mode == "plain") {
            return domain::module(user_context);
        }
        if (mode == "checker") {
            return domain::moduleWithCheckers(user_context);
        }
        if (mode == "behavior") {
            return domain::moduleWithBehaviors(user_context);
        }
        if (mode == "combined") {
            return domain::moduleWithBehaviorsAndCheckers(user_context);
        }
        throw std::runtime_error("Unknown sample-type module factory");
    }

    static SampleDataFuture& sample(UserContext& user_context, SampleDataPlan plan) {
        return domain::generateSampleData(user_context, plan);
    }
};

template <class Domain>
static Json observe(UserContext& user_context, const Json& input) {
    auto r = user_context.memory_resource();
    auto mode = text(field(input, "module"));
    auto& runtime_module = Domain::module(user_context, mode);
    auto connection = user_context.make_resource_ref<SqliteConnection>();
    auto& schema_provider = user_context.make<typename Domain::Schema>();
    assemble_generated_sqlite_runtime<typename Domain::Executor, false>(
        user_context, runtime_module, connection, schema_provider);
    auto& clock = user_context.make<FixedBusinessClock>(
        UtcDateTime::from_timestamp(1'700'000'000, 0).value());
    user_context.set_business_clock(user_context, clock);
    user_context.disable_sql_log();
    auto* database = user_context.get(connection).native_handle();
    const auto& schema = user_context.ensure_schema().wait();
    auto schema_stored = snapshot(r, database);
    if (!schema) {
        auto output = detail::model_json(r);
        detail::model_put(output, "schema_error", schema.error().to_string(r));
        detail::model_put(output, "schema_stored", schema_stored);
        detail::model_put(output, "rounds", Json(r, Json::Array(r)));
        return output;
    }
    auto root = text(field(input, "root"));
    if (root == "missing") {
        execute(database,
                "PRAGMA foreign_keys=OFF; DELETE FROM platform_data; PRAGMA foreign_keys=ON;");
    }
    if (std::get<bool>(field(input, "fault").data)) {
        execute(
            database,
            "CREATE TRIGGER sample_failure BEFORE INSERT ON sample_item_data WHEN NEW.id=3 BEGIN SELECT RAISE(ABORT,'sample type fixture failed'); END;");
    }
    user_context.enable_all_sql_log();
    Json::Array rounds(r);
    for (std::uint64_t i = 0; i < std::get<std::uint64_t>(field(input, "rounds").data); ++i) {
        user_context.clear_sql_logs();
        auto before = snapshot(r, database);
        auto scale =
            text(field(input, "scale")) == "Small" ? SampleDataScale::Small : SampleDataScale::Tiny;
        const auto& result =
            Domain::sample(user_context,
                           {scale, std::get<std::uint64_t>(field(input, "seed").data)})
                .wait();
        auto report = detail::model_json(r);
        if (result) {
            Json::Object counts(r);
            for (const auto& [name, count] : result.value().generated) {
                counts.emplace(String(name, r), Json(r, std::uint64_t(count)));
            }
            Json::Array skipped(r);
            for (const auto& skip : result.value().skipped) {
                auto item = detail::model_json(r);
                detail::model_put(item, "entity", skip.entity);
                detail::model_put(item, "reason", skip.reason);
                skipped.emplace_back(item);
            }
            detail::model_put(report, "generated", Json(r, counts));
            detail::model_put(report, "skipped", Json(r, skipped));
            detail::model_put(report, "error", Json(r));
        } else {
            detail::model_put(report, "error", result.error().to_string(r));
        }
        Json::Array logs(r);
        for (const auto& e : user_context.sql_logs()) {
            auto item = detail::model_json(r);
            detail::model_put(item, "context", debug_string(r, e.log_context));
            detail::model_put(item, "operation", debug_string(r, e.operation));
            detail::model_put(item, "sql", e.sql);
            Json::Array params(r);
            for (const auto& v : e.params) {
                params.emplace_back(debug_string(r, v));
            }
            detail::model_put(item, "params", Json(r, params));
            detail::model_put(item, "comment", e.comment ? Json(r, *e.comment) : Json(r));
            detail::model_put(item, "purpose", e.purpose ? Json(r, *e.purpose) : Json(r));
            detail::model_put(
                item, "audit_reason", e.audit_reason ? Json(r, *e.audit_reason) : Json(r));
            detail::model_put(item, "trace", trace_string(r, e.trace_path));
            detail::model_put(item, "trace_chain", trace_string(r, e.trace_chain));
            detail::model_put(item, "debug_sql", e.debug_sql);
            detail::model_put(item, "pretty_sql", e.pretty_sql);
            detail::model_put(item,
                              "result_count",
                              e.result_count ? Json(r, std::uint64_t(*e.result_count)) : Json(r));
            detail::model_put(
                item, "result_type", e.result_type ? Json(r, *e.result_type) : Json(r));
            detail::model_put(
                item, "affected_rows", e.affected_rows ? Json(r, *e.affected_rows) : Json(r));
            detail::model_put(item, "summary", e.result_summary);
            logs.emplace_back(item);
        }
        auto round = detail::model_json(r);
        detail::model_put(round, "before", before);
        detail::model_put(round, "report", report);
        detail::model_put(round, "after", snapshot(r, database));
        detail::model_put(round, "logs", Json(r, logs));
        rounds.emplace_back(round);
    }
    auto output = detail::model_json(r);
    detail::model_put(output, "schema_error", Json(r));
    detail::model_put(output, "schema_stored", schema_stored);
    detail::model_put(output, "rounds", Json(r, rounds));
    return output;
}

}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    ContextLimits limits;
    limits.user.max_bytes = 512ull * 1024 * 1024;
    limits.max_live_user_bytes = 2 * limits.user.max_bytes;
    GlobalContext global(std::pmr::new_delete_resource(), 4096, limits);
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_SAMPLE_TYPES_CASES");
    if (!path) {
        throw std::runtime_error("Require complete current configured-type inputs");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.generated_sample_types_cases.v1") {
        throw std::runtime_error("Invalid current configured-type corpus");
    }
    std::cout << "{\"input\":" << Json(r, input).dump(r)
              << ",\"kind\":" << Json(r, std::string_view(TEAQL_SAMPLE_TYPES_KIND)).dump(r)
              << ",\"cases\":[";
    bool first = true;
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        if (text(field(field(fixture, "input"), "case")) != TEAQL_SAMPLE_TYPES_KIND) {
            continue;
        }
        if (!first) {
            std::cout << ',';
        }
        first = false;
        auto before = global.live_user_bytes();
        auto case_user_context = global.make_user_context();
        {
            auto case_resource = case_user_context->memory_resource();
            auto value = observe<CurrentDomain>(*case_user_context, field(fixture, "input"));
            auto record = detail::model_json(case_resource);
            detail::model_put(record, "id", field(fixture, "id"));
            detail::model_put(record, "value", value);
            std::cout << record.dump(case_resource);
        }
        case_user_context.reset();
        if (global.live_user_bytes() != before) {
            throw std::runtime_error("The sample observer retained case Context memory");
        }
    }
    std::cout << "]}\n";
}
