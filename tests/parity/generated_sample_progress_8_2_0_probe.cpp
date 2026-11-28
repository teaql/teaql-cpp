// Current inherited sample and Info observation, using unchanged generated APIs.
#include <cpp_sample_progress_8_2_0.hpp>
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include <cstdlib>
#include <fstream>
#include <teaql/core/query_debug.hpp>
#include <teaql/runtime/log_model_debug.hpp>
#include <sqlite3.h>
#include <charconv>
#include <iostream>
using namespace teaql;
using namespace cpp_sample_progress_8_2_0;

static const Json& field(const Json& value, std::string_view key) {
    const auto& object = std::get<Json::Object>(value.data);
    auto found = object.find(key);
    if (found == object.end()) {
        throw std::runtime_error("Missing sample progress field");
    }
    return found->second;
}

static const Json* optional(const Json& value, std::string_view key) {
    const auto& object = std::get<Json::Object>(value.data);
    auto found = object.find(key);
    return found == object.end() ? nullptr : &found->second;
}

static std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

static Json take_array(Memory r, Json::Array&& values) {
    if (values.get_allocator().resource() != r) {
        throw std::logic_error("Observer array move requires the same Context");
    }
    Json result(r);
    result.data = std::move(values);
    return result;
}

static Json take_object(Memory r, Json::Object&& values) {
    if (values.get_allocator().resource() != r) {
        throw std::logic_error("Observer object move requires the same Context");
    }
    Json result(r);
    result.data = std::move(values);
    return result;
}

// Observation transport only: emit the complete tree without allocating a second
// large JSON string in the measured operation Context.
static void write_quoted(std::ostream& output, std::string_view value) {
    constexpr char hex[] = "0123456789abcdef";
    output.put('"');
    for (unsigned char character : value) {
        switch (character) {
        case '"':
            output << "\\\"";
            break;
        case '\\':
            output << "\\\\";
            break;
        default:
            if (character < 32) {
                output << "\\u00" << hex[character >> 4] << hex[character & 15];
            } else {
                output.put(static_cast<char>(character));
            }
        }
    }
    output.put('"');
}

static void write_json(std::ostream& output, const Json& value) {
    std::visit(
        [&](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, std::monostate>) {
                output << "null";
            } else if constexpr (std::same_as<T, bool>) {
                output << (item ? "true" : "false");
            } else if constexpr (std::same_as<T, String>) {
                write_quoted(output, item);
            } else if constexpr (std::same_as<T, Json::Array>) {
                output.put('[');
                bool first = true;
                for (const auto& child : item) {
                    if (!first) {
                        output.put(',');
                    }
                    first = false;
                    write_json(output, child);
                }
                output.put(']');
            } else if constexpr (std::same_as<T, Json::Object>) {
                output.put('{');
                bool first = true;
                for (const auto& [key, child] : item) {
                    if (!first) {
                        output.put(',');
                    }
                    first = false;
                    write_quoted(output, key);
                    output.put(':');
                    write_json(output, child);
                }
                output.put('}');
            } else if constexpr (std::same_as<T, double>) {
                // Reuse runtime float spelling, including its explicit .0.
                output << value.dump(value.memory_resource());
            } else {
                char buffer[64];
                auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), item);
                if (error != std::errc{}) {
                    throw std::runtime_error("Observation number formatting failed");
                }
                output.write(buffer, end - buffer);
            }
        },
        value.data);
    if (!output) {
        throw std::runtime_error("Observation JSON output failed");
    }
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
        rows.emplace_back(take_object(r, std::move(row)));
    }
    if (status != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    return take_array(r, std::move(rows));
}

static void execute(sqlite3* database, std::string_view query) {
    std::string text(query);
    if (sqlite3_exec(database, text.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

static Json snapshot(Memory r, sqlite3* database) {
    auto output = detail::model_json(r);
    for (auto pair : {std::pair{"platform", "platform_data"},
                      std::pair{"school", "school_data"},
                      std::pair{"academy", "academy_data"},
                      std::pair{"research", "research_academy_data"},
                      std::pair{"ids", "teaql_id_space"}}) {
        detail::model_put(output, pair.first, table(r, database, pair.second));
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

static Json observe(UserContext& user_context,
                    const Json& input,
                    const char*& stage,
                    std::size_t& sample_peak) {
    auto r = user_context.memory_resource();
    auto mode = text(field(input, "module"));
    auto& runtime_module = mode == "plain"      ? module(user_context)
                           : mode == "checker"  ? moduleWithCheckers(user_context)
                           : mode == "behavior" ? moduleWithBehaviors(user_context)
                                                : moduleWithBehaviorsAndCheckers(user_context);
    auto connection = user_context.make_resource_ref<SqliteConnection>();
    auto& schema_provider = user_context.make<LocalSchemaProvider>();
    assemble_generated_sqlite_runtime<cpp_sample_progress_8_2_0::DataServiceExecutor>(
        user_context, runtime_module, connection, schema_provider);
    user_context.disable_sql_log();
    stage = "schema";
    const auto& schema = user_context.ensure_schema().wait();
    if (!schema) {
        auto output = detail::model_json(r);
        detail::model_put(output, "schema_error", schema.error().to_string(r));
        return output;
    }
    auto* database = user_context.get(connection).native_handle();
    auto root = text(field(input, "root"));
    if (root == "missing") {
        execute(database, "DELETE FROM platform_data;");
    }
    if (root == "modified") {
        execute(database, "UPDATE platform_data SET name='application root',version=4 WHERE id=1;");
    }
    if (auto* fault = optional(input, "fault")) {
        auto name = text(*fault);
        if (name != "school" && name != "academy" && name != "research_academy") {
            throw std::logic_error("Invalid sample fault table");
        }
        std::string query =
            "CREATE TRIGGER sample_failure BEFORE INSERT ON " + std::string(name) +
            "_data WHEN NEW.id=3 BEGIN SELECT RAISE(ABORT,'sample fixture write failed'); END;";
        execute(database, query);
    }
    user_context.enable_all_sql_log();
    Json::Array rounds(r);
    for (std::uint64_t i = 0; i < std::get<std::uint64_t>(field(input, "rounds").data); ++i) {
        user_context.clear_sql_logs();
        auto before = snapshot(r, database);
        auto scale = text(field(input, "scale")) == "Small"    ? SampleDataScale::Small
                     : text(field(input, "scale")) == "Medium" ? SampleDataScale::Medium
                                                               : SampleDataScale::Tiny;
        stage = "sample";
        const auto& result =
            generateSampleData(user_context,
                               {scale, std::get<std::uint64_t>(field(input, "seed").data)})
                .wait();
        sample_peak = std::max(sample_peak, user_context.allocation_stats().peak_bytes);
        stage = "report_and_sql_collection";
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
                skipped.emplace_back(std::move(item));
            }
            detail::model_put(report, "generated", take_object(r, std::move(counts)));
            detail::model_put(report, "skipped", take_array(r, std::move(skipped)));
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
            detail::model_put(item, "params", take_array(r, std::move(params)));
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
            logs.emplace_back(std::move(item));
        }
        auto round = detail::model_json(r);
        detail::model_put(round, "before", std::move(before));
        detail::model_put(round, "report", std::move(report));
        detail::model_put(round, "after", snapshot(r, database));
        detail::model_put(round, "logs", take_array(r, std::move(logs)));
        rounds.emplace_back(std::move(round));
    }
    auto output = detail::model_json(r);
    detail::model_put(output, "schema_error", Json(r));
    detail::model_put(output, "rounds", take_array(r, std::move(rounds)));
    return output;
}

class Collector final : public SampleDataLogSink {
public:
    using allocator_type = Allocator;

    Collector(std::allocator_arg_t, Allocator a, bool enabled)
        : messages(a.resource()), active(enabled) {}

    Memory memory_resource() const noexcept override {
        return messages.get_allocator().resource();
    }

    bool enabled(const UserContext&) const override {
        return active;
    }

    void info(const UserContext&, std::string_view message) const override {
        messages.emplace_back(message);
    }

    mutable Vector<String> messages;
    bool active;
};

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto input_resource = input_global.memory_resource();
        const auto* path = std::getenv("TEAQL_GENERATED_SAMPLE_PROGRESS_CASES");
        if (!path) {
            throw std::runtime_error("Require complete inherited sample/progress inputs");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(input_resource);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(input_resource, input);
        if (!corpus ||
            text(field(*corpus, "schema")) != "teaql.cpp.generated_sample_progress_cases.v1") {
            throw std::runtime_error("Invalid current sample progress corpus");
        }
        std::cout << "{\"input\":" << Json(input_resource, input).dump(input_resource)
                  << ",\"cases\":[";
        bool first = true;
        const auto* focused_case = std::getenv("TEAQL_SAMPLE_PROGRESS_FOCUS");
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (focused_case && text(field(fixture, "id")) != focused_case) {
                continue;
            }
            if (!first) {
                std::cout << ',';
            }
            first = false;
            ContextLimits limits;
            limits.user.max_bytes = 2ull * 1024 * 1024 * 1024;
            limits.max_live_user_bytes = limits.user.max_bytes;
            GlobalContext global(std::pmr::new_delete_resource(), 4096, limits);
            auto user_context = global.make_user_context();
            const char* stage = "collect";
            std::size_t sample_peak = 0;
            try {
                auto r = user_context->memory_resource();
                const auto& stimulus = field(fixture, "input");
                const auto* enabled = optional(stimulus, "enabled");
                auto& sink =
                    user_context->make<Collector>(enabled && std::get<bool>(enabled->data));
                user_context->insert_resource(*user_context, static_cast<SampleDataLogSink&>(sink));
                auto outcome = observe(*user_context, stimulus, stage, sample_peak);
                auto value = detail::model_json(r);
                detail::model_put(value, "outcome", std::move(outcome));
                Json::Array messages(r);
                for (const auto& message : sink.messages) {
                    messages.emplace_back(message);
                }
                detail::model_put(value, "messages", take_array(r, std::move(messages)));
                auto record = detail::model_json(r);
                detail::model_put(record, "id", field(fixture, "id"));
                detail::model_put(record, "value", std::move(value));
                stage = "serialize";
                write_json(std::cout, record);
                auto user_stats = user_context->allocation_stats();
                std::cerr << "sample_probe_summary case=" << text(field(fixture, "id"))
                          << " sample_peak=" << sample_peak
                          << " user_peak=" << user_stats.peak_bytes
                          << " global_peak=" << global.allocation_stats().peak_bytes
                          << " user_objects=" << user_stats.issued_objects << '\n';
            } catch (const MemoryLimitError&) {
                auto user_stats = user_context->allocation_stats();
                auto global_stats = global.allocation_stats();
                std::cerr << "sample_probe_budget case=" << text(field(fixture, "id"))
                          << " stage=" << stage << " sample_peak=" << sample_peak
                          << " user_peak=" << user_stats.peak_bytes
                          << " global_peak=" << global_stats.peak_bytes
                          << " user_objects=" << user_stats.issued_objects << '\n';
                throw;
            }
            user_context.reset();
            if (global.live_user_bytes() != 0) {
                throw std::logic_error("Sample progress retained User Context memory");
            }
        }
        if (focused_case && first) {
            throw std::runtime_error("Unknown focused sample diagnostic case");
        }
        std::cout << "]}\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
