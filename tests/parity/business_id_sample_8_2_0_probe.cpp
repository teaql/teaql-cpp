#include <cpp_business_id_variants_8_2_0.hpp>
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include "fixture_value.hpp"
#include <teaql/core/query_debug.hpp>
#include <teaql/runtime/log_model_debug.hpp>
#include <teaql/runtime/mutation_policy_debug.hpp>
#include <sqlite3.h>
#include <cstdlib>
#include <fstream>
#include <iostream>
using namespace cpp_business_id_variants_8_2_0;
namespace domain = cpp_business_id_variants_8_2_0;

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
    for (auto pair : {std::pair{"tenant", "tenant_data"},
                      std::pair{"receipt", "receipt_data"},
                      std::pair{"ticket", "ticket_data"},
                      std::pair{"ids", "teaql_id_space"},
                      std::pair{"allocations", "teaql_business_id_space"}}) {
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

template <class T>
Json optional_value(Memory r, const std::optional<T>& value) {
    return value ? Json(r, *value) : Json(r);
}

std::string_view kind(RawAuditEventKind value) {
    switch (value) {
    case RawAuditEventKind::Created:
        return "Created";
    case RawAuditEventKind::Updated:
        return "Updated";
    case RawAuditEventKind::Deleted:
        return "Deleted";
    case RawAuditEventKind::Recovered:
        return "Recovered";
    case RawAuditEventKind::SchemaCreated:
        return "SchemaCreated";
    case RawAuditEventKind::SchemaVerified:
        return "SchemaVerified";
    case RawAuditEventKind::FieldAdded:
        return "FieldAdded";
    case RawAuditEventKind::DataSeeded:
        return "DataSeeded";
    }
    throw std::runtime_error("Unknown operand audit kind");
}

std::string_view kind(TraceKind value) {
    switch (value) {
    case TraceKind::Operation:
        return "Operation";
    case TraceKind::Request:
        return "Request";
    case TraceKind::Relation:
        return "Relation";
    case TraceKind::Entity:
        return "Entity";
    case TraceKind::Provider:
        return "Provider";
    case TraceKind::Sql:
        return "Sql";
    case TraceKind::Comment:
        return "Comment";
    case TraceKind::Purpose:
        return "Purpose";
    case TraceKind::AuditReason:
        return "AuditReason";
    }
    throw std::runtime_error("Unknown operand trace kind");
}

class Sink final : public SafeAuditEventSink {
public:
    using allocator_type = Allocator;

    Sink(std::allocator_arg_t, Allocator a) : records(a.resource()) {}

    Memory memory_resource() const {
        return records.get_allocator().resource();
    }

    Result<std::monostate, RuntimeError>
    on_safe_event(Memory r, const UserContext&, const SafeAuditEvent& event) const override {
        Json::Array fields(r), trace(r);
        for (const auto& field : event.fields) {
            auto item = detail::model_json(r);
            detail::model_put(item, "name", field.name);
            detail::model_put(item, "value", optional_value(r, field.value));
            detail::model_put(item, "masked", field.masked);
            detail::model_put(item, "truncated", field.truncated);
            detail::model_put(item, "raw_length", optional_value(r, field.raw_length));
            detail::model_put(item, "output_length", optional_value(r, field.output_length));
            detail::model_put(item, "mask_reason", optional_value(r, field.mask_reason));
            detail::model_put(item, "truncate_reason", optional_value(r, field.truncate_reason));
            fields.emplace_back(std::move(item));
        }
        for (const auto& frame : event.trace_chain) {
            auto item = detail::model_json(r);
            detail::model_put(item, "kind", kind(frame.kind));
            detail::model_put(item, "entity", frame.entity_type);
            detail::model_put(item, "id", optional_value(r, frame.entity_id));
            detail::model_put(item, "comment", frame.comment);
            trace.emplace_back(std::move(item));
        }
        auto item = detail::model_json(r);
        detail::model_put(item, "kind", kind(event.kind));
        detail::model_put(item, "entity", event.entity);
        detail::model_put(item, "id", optional_value(r, event.entity_id));
        detail::model_put(item, "fields", std::move(fields));
        detail::model_put(item, "trace", std::move(trace));
        detail::model_put(item,
                          "governance",
                          event.mutation_governance
                              ? Json(r, debug_string(r, *event.mutation_governance))
                              : Json(r));
        Json bootstrap(r);
        if (event.bootstrap_audit) {
            auto value = detail::model_json(r);
            const auto& identity = *event.bootstrap_audit;
            detail::model_put(value, "actor", identity.actor);
            detail::model_put(value, "category", identity.category);
            detail::model_put(value, "reason", identity.reason);
            detail::model_put(value,
                              "version",
                              identity.resulting_version ? Json(r, *identity.resulting_version)
                                                         : Json(r));
            bootstrap = std::move(value);
        }
        detail::model_put(item, "bootstrap", std::move(bootstrap));
        records.emplace_back(std::move(item));
        return Result<std::monostate, RuntimeError>::ok(r, {});
    }

    mutable Json::Array records;
};

struct Info final : SampleDataLogSink {
    using allocator_type = Allocator;
    mutable Vector<String> messages;
    mutable Json::Array source_records, native_sources;

    Info(std::allocator_arg_t, Allocator a)
        : messages(a.resource()), source_records(a.resource()), native_sources(a.resource()) {}

    Memory memory_resource() const noexcept override {
        return source_records.get_allocator().resource();
    }

    void info(const UserContext&, std::string_view message) const override {
        messages.emplace_back(message);
    }

    void on_record(const UserContext& user_context,
                   const SampleDataLogRecord& record) const override {
        if (record.memory_resource() != user_context.memory_resource()) {
            throw std::logic_error("A sample Info record must belong to the executing Context");
        }
        auto r = memory_resource();
        auto value = detail::model_json(r);
        detail::model_put(value, "level", record.level);
        detail::model_put(value, "target", record.target);
        detail::model_put(value, "message", record.message);
        source_records.emplace_back(std::move(value));
        auto location = detail::model_json(r);
        detail::model_put(location, "file", std::string_view(record.location.file_name()));
        detail::model_put(location, "function", std::string_view(record.location.function_name()));
        detail::model_put(location, "line", std::uint64_t(record.location.line()));
        detail::model_put(location, "column", std::uint64_t(record.location.column()));
        native_sources.emplace_back(std::move(location));
        info(user_context, record.message);
    }
};

static Json observe(UserContext& user_context, sqlite3* database, const Json& input) {
    auto r = user_context.memory_resource();
    auto& info = user_context.make<Info>();
    user_context.insert_resource(user_context, static_cast<SampleDataLogSink&>(info));
    auto& audits = user_context.make<Sink>();
    user_context.set_custom_event_sink(user_context, audits);
    if (std::get<bool>(field(input, "key").data)) {
        std::array<std::uint8_t, 32> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            bytes[i] = static_cast<std::uint8_t>(i);
        }
        auto key = BusinessIdEncodingKey::create(r, 1, bytes);
        auto& provider = user_context.make<StaticBusinessIdKeyProvider>(require_value(key));
        require_value(user_context.set_business_id_key_provider(user_context, provider));
    }
    auto& clock = user_context.make<FixedBusinessClock>(
        UtcDateTime::from_timestamp(1'700'000'000, 0).value());
    user_context.set_business_clock(user_context, clock);
    user_context.disable_sql_log();
    auto schema_before = snapshot(r, database);
    const auto& schema = user_context.ensure_schema().wait();
    auto schema_stored = snapshot(r, database);
    if (!schema) {
        auto output = detail::model_json(r);
        detail::model_put(output, "schema_error", schema.error().to_string(r));
        detail::model_put(output, "schema_before", std::move(schema_before));
        detail::model_put(output, "schema_stored", std::move(schema_stored));
        detail::model_put(output, "prepared", Json(r));
        detail::model_put(output, "rounds", Json(r, Json::Array(r)));
        return output;
    }
    auto root = text(field(input, "root"));
    if (root == "missing") {
        execute(database, "DELETE FROM tenant_data;");
    }
    if (auto* fault = optional(input, "fault")) {
        auto name = text(*fault);
        if (name != "receipt" && name != "ticket") {
            throw std::logic_error("Invalid sample fault table");
        }
        std::string query =
            "CREATE TRIGGER sample_failure BEFORE INSERT ON " + std::string(name) +
            "_data WHEN NEW.id=3 BEGIN SELECT RAISE(ABORT,'sample Business-ID fixture failed'); END;";
        execute(database, query);
    }
    auto prepared = snapshot(r, database);
    user_context.enable_all_sql_log();
    Json::Array rounds(r);
    for (std::uint64_t i = 0; i < std::get<std::uint64_t>(field(input, "rounds").data); ++i) {
        user_context.clear_sql_logs();
        info.messages.clear();
        info.source_records.clear();
        info.native_sources.clear();
        audits.records.clear();
        auto before = snapshot(r, database);
        auto scale =
            text(field(input, "scale")) == "Small" ? SampleDataScale::Small : SampleDataScale::Tiny;
        const auto& result =
            generateSampleData(user_context,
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
        Json::Array messages(r), evidence(r);
        for (const auto& message : info.messages) {
            messages.emplace_back(message);
        }
        for (const auto& entry : user_context.last_fix_evidence()) {
            auto value = detail::model_json(r);
            detail::model_put(value, "entity", entry.entity_type);
            detail::model_put(value, "path", entry.model_path);
            detail::model_put(
                value, "source", entry.source == FixEvidenceSource::Context ? "Context" : "Clock");
            detail::model_put(value, "label", entry.source_label);
            evidence.emplace_back(std::move(value));
        }
        detail::model_put(round, "messages", messages);
        detail::model_put(round, "source_records", info.source_records);
        detail::model_put(round, "native_sources", info.native_sources);
        detail::model_put(round, "audits", audits.records);
        detail::model_put(round, "fix_evidence", evidence);
        rounds.emplace_back(round);
    }
    auto output = detail::model_json(r);
    detail::model_put(output, "schema_error", Json(r));
    detail::model_put(output, "schema_before", std::move(schema_before));
    detail::model_put(output, "schema_stored", std::move(schema_stored));
    detail::model_put(output, "prepared", std::move(prepared));
    detail::model_put(output, "rounds", Json(r, rounds));
    return output;
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto input_resource = input_global.memory_resource();
        const auto* path = std::getenv("TEAQL_BUSINESS_ID_SAMPLE_CASES");
        if (!path) {
            throw std::runtime_error("Require the full Business-ID sample corpus");
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            throw std::runtime_error("Read the full Business-ID sample corpus");
        }
        String input(input_resource);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(input_resource, input);
        if (!corpus) {
            throw std::runtime_error("Require valid Business-ID sample JSON");
        }
        const auto& diagnostics = field(*corpus, "observation_context");
        std::cout << "{\"input\":" << Json(input_resource, input).dump(input_resource)
                  << ",\"family\":\"full\",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (!first) {
                std::cout << ',';
            }
            first = false;
            ContextLimits limits;
            limits.user.max_bytes = 512ull * 1024 * 1024;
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
            user_context->set_trace_id(text(field(diagnostics, "trace_id")));
            user_context->set_user_identifier(text(field(diagnostics, "user_identifier")));
            const auto& config = field(fixture, "input");
            auto mode = text(field(config, "module"));
            auto& runtime_module = mode == "plain"     ? module(*user_context)
                                   : mode == "checker" ? moduleWithCheckers(*user_context)
                                   : mode == "behavior"
                                       ? moduleWithBehaviors(*user_context)
                                       : moduleWithBehaviorsAndCheckers(*user_context);
            auto& schema = user_context->make<LocalSchemaProvider>();
            assemble_generated_sqlite_runtime<domain::DataServiceExecutor, true>(
                *user_context, runtime_module, user_context->rebind_global(connection), schema);
            Json retained(destination);
            try {
                auto local = observe(*user_context, database, config);
                retained = Json(destination, local);
            } catch (const MemoryLimitError&) {
                auto stats = user_context->allocation_stats();
                std::cerr << "business_sample_budget case=" << text(field(fixture, "id"))
                          << " user_peak=" << stats.peak_bytes
                          << " user_objects=" << stats.issued_objects << '\n';
                throw;
            }
            auto stats = user_context->allocation_stats();
            std::cerr << "business_sample_summary case=" << text(field(fixture, "id"))
                      << " user_peak=" << stats.peak_bytes
                      << " user_objects=" << stats.issued_objects
                      << " global_peak=" << global.allocation_stats().peak_bytes << '\n';
            user_context.reset();
            if (global.live_user_bytes() != baseline) {
                throw std::runtime_error(
                    "A closed sample Context must release every User arena block");
            }
            detail::model_put(retained, "after_close", snapshot(destination, database));
            auto record = detail::model_json(destination);
            detail::model_put(record, "id", field(fixture, "id"));
            detail::model_put(record, "value", std::move(retained));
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
