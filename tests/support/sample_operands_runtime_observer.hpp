// Observe unchanged generated operand APIs; runtime owners execute every operation.
#pragma once
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include <teaql/runtime/log_model_debug.hpp>
#include "../parity/fixture_value.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;

namespace {
Json table(Memory r, sqlite3* database, std::string_view name) {
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(
            database,
            "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?)",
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
    if (sqlite3_column_int64(raw, 0) == 0) {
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
        auto row = detail::model_json(r);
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
            case SQLITE_TEXT:
                value = Json(
                    r,
                    std::string_view(reinterpret_cast<const char*>(sqlite3_column_text(raw, index)),
                                     static_cast<std::size_t>(sqlite3_column_bytes(raw, index))));
                break;
            default:
                throw std::runtime_error("Unexpected operand SQLite storage class");
            }
            detail::model_put(row, sqlite3_column_name(raw, index), std::move(value));
        }
        rows.emplace_back(std::move(row));
    }
    if (status != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    return Json(r, std::move(rows));
}

Json physical(Memory r, sqlite3* database) {
    auto out = detail::model_json(r);
    for (auto name : {"platform_data", "item_data", "child_data", "teaql_id_space"}) {
        detail::model_put(out, name, table(r, database, name));
    }
    detail::model_put(out, "autocommit", sqlite3_get_autocommit(database) != 0);
    return out;
}

void fixture_sql(sqlite3* database, std::string_view query) {
    std::string owned(query);
    if (sqlite3_exec(database, owned.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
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
        records.emplace_back(std::move(item));
        return Result<std::monostate, RuntimeError>::ok(r, {});
    }

    mutable Json::Array records;
};

String trace_string(Memory r, const TraceChain& trace) {
    String out(r);
    DebugWriter writer(out, {});
    writer.sequence(trace, DefaultDebugElement{});
    return out;
}

Json logs(UserContext& user_context) {
    auto r = user_context.memory_resource();
    Json::Array out(r);
    for (const auto& entry : user_context.sql_logs()) {
        auto item = detail::model_json(r);
        detail::model_put(item, "context", debug_string(r, entry.log_context));
        detail::model_put(item, "operation", debug_string(r, entry.operation));
        detail::model_put(item, "sql", entry.sql);
        Json::Array params(r);
        for (const auto& value : entry.params) {
            params.emplace_back(debug_string(r, value));
        }
        detail::model_put(item, "params", std::move(params));
        detail::model_put(item, "comment", optional_value(r, entry.comment));
        detail::model_put(item, "purpose", optional_value(r, entry.purpose));
        detail::model_put(item, "audit_reason", optional_value(r, entry.audit_reason));
        detail::model_put(item, "trace", trace_string(r, entry.trace_path));
        detail::model_put(item, "trace_chain", trace_string(r, entry.trace_chain));
        detail::model_put(item, "debug_sql", entry.debug_sql);
        detail::model_put(item, "pretty_sql", entry.pretty_sql);
        detail::model_put(item, "result_count", optional_value(r, entry.result_count));
        detail::model_put(item, "result_type", optional_value(r, entry.result_type));
        detail::model_put(item, "affected_rows", optional_value(r, entry.affected_rows));
        detail::model_put(item, "summary", entry.result_summary);
        out.emplace_back(std::move(item));
    }
    return Json(r, std::move(out));
}

template <class T>
Json evaluated(UserContext& user_context, const ExpressionEvaluation<T>& result) {
    auto r = user_context.memory_resource();
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", result.isOk());
    detail::model_put(out,
                      "value",
                      result.isOk() && result.value()
                          ? domain::generated_detail::encode(r, *result.value()).to_json_value(r)
                          : Json(r));
    detail::model_put(out, "wire", result.isErr() ? result.error().to_wire(r).to_json(r) : Json(r));
    detail::model_put(
        out, "human", result.isErr() ? Json(r, result.error().to_string(r)) : Json(r));
    return out;
}

struct ItemOps {
    using Model = domain::Item;

    static auto query(UserContext& user_context) {
        auto Q = user_context.queries<domain::query_factory>();
        return Q.items();
    }

    static auto minimal(UserContext& user_context) {
        auto Q = user_context.queries<domain::query_factory>();
        return Q.itemsMinimal();
    }

    static auto expression(const Model& entity) {
        return domain::E::item(entity);
    }

    static void secret(Model&, std::string_view) {}

    static Json secret_expression(UserContext& user_context, const Model&) {
        return Json(user_context.memory_resource());
    }
};

struct ChildOps {
    using Model = domain::Child;

    static auto query(UserContext& user_context) {
        auto Q = user_context.queries<domain::query_factory>();
        return Q.children();
    }

    static auto minimal(UserContext& user_context) {
        auto Q = user_context.queries<domain::query_factory>();
        return Q.childrenMinimal();
    }

    static auto expression(const Model& entity) {
        return domain::E::child(entity);
    }

    static void secret(Model& entity, std::string_view text) {
        entity.updateSecret(text);
    }

    static Json secret_expression(UserContext& user_context, const Model& entity) {
        return evaluated(user_context, expression(entity).getSecret().tryEval());
    }
};

template <class Ops>
Json read_views(UserContext& user_context, std::uint64_t id) {
    auto r = user_context.memory_resource();
    auto views = detail::model_json(r);
    for (bool minimal : {false, true}) {
        auto query = minimal ? Ops::minimal(user_context) : Ops::query(user_context);
        if (minimal) {
            query.selectIntegerText();
        }
        auto before = user_context.sql_logs().size();
        const auto& result = query.withIdIs(id)
                                 .comment("Read an operand entity projection")
                                 .purpose("Verify actual typed Q E and loaded state")
                                 .executeForOne(user_context)
                                 .wait();
        auto statements = user_context.sql_logs().size() - before;
        auto out = detail::model_json(r);
        Json values(r), expressions(r);
        std::size_t e_statements = 0;
        if (result && result.value()) {
            const auto& entity = *result.value();
            auto scalars = std::move(detail::clone_in(r, entity)).into_values();
            values = detail::model_json(r);
            for (const auto& [key, value] : scalars.fields) {
                detail::model_put(values, key, value.to_json_value(r));
            }
            before = user_context.sql_logs().size();
            expressions = detail::model_json(r);
            detail::model_put(
                expressions,
                "integer_text",
                evaluated(user_context, Ops::expression(entity).getIntegerText().tryEval()));
            detail::model_put(
                expressions,
                "bool_text",
                evaluated(user_context, Ops::expression(entity).getBoolText().tryEval()));
            detail::model_put(
                expressions,
                "decimal_text",
                evaluated(user_context, Ops::expression(entity).getDecimalText().tryEval()));
            detail::model_put(
                expressions,
                "float_text",
                evaluated(user_context, Ops::expression(entity).getFloatText().tryEval()));
            detail::model_put(
                expressions,
                "string_text",
                evaluated(user_context, Ops::expression(entity).getStringText().tryEval()));
            detail::model_put(
                expressions,
                "ordinary",
                evaluated(user_context, Ops::expression(entity).getOrdinary().tryEval()));
            detail::model_put(expressions, "secret", Ops::secret_expression(user_context, entity));
            e_statements = user_context.sql_logs().size() - before;
        }
        detail::model_put(out, "error", result ? Json(r) : Json(r, result.error().to_string(r)));
        detail::model_put(out, "values", std::move(values));
        detail::model_put(out, "expressions", std::move(expressions));
        detail::model_put(out, "query_statements", std::uint64_t(statements));
        detail::model_put(out, "e_statements", std::uint64_t(e_statements));
        detail::model_put(views, minimal ? "minimal" : "full", std::move(out));
    }
    return views;
}

template <class Model>
void fill_values(Model& entity, Memory r, std::string_view value) {
    entity.updateIntegerText(17)
        .updateBoolText(true)
        .updateDecimalText(Decimal::from_i64(17))
        .updateFloatText(1.25f);
    if constexpr (TEAQL_SAMPLE_OPERANDS_OPTIONAL != 0) {
        entity.updateStringText(std::optional<String>{String(value, r)});
    } else {
        entity.updateStringText(value);
    }
}

template <class Ops>
Json typed_operation(UserContext& user_context, const Json& input, const Json& corpus) {
    auto r = user_context.memory_resource();
    auto& entity = Ops::query(user_context)
                       .comment("Create an operand entity")
                       .purpose("Verify generated typed mutations and audit operands")
                       .newEntity(user_context);
    auto payload = text(field(input, "payload"));
    auto value = text(field(corpus, payload == "unicode" ? "unicode_payload" : "ascii_payload"));
    if constexpr (TEAQL_SAMPLE_OPERANDS_OPTIONAL != 0) {
        if (payload == "nullable") {
            entity.updateIntegerText(std::nullopt)
                .updateBoolText(std::nullopt)
                .updateDecimalText(std::nullopt)
                .updateFloatText(std::nullopt)
                .updateStringText(std::nullopt);
        } else {
            fill_values(entity, r, value);
        }
    } else {
        fill_values(entity, r, value);
    }
    if constexpr (TEAQL_SAMPLE_OPERANDS_JSON != 0) {
        if (payload == "nullable") {
            entity.updateOrdinary(std::nullopt);
        } else {
            auto json = detail::model_json(r);
            detail::model_put(json, "ok", true);
            detail::model_put(json, "n", std::int64_t(17));
            detail::model_put(json, "text", value);
            entity.updateOrdinary(std::optional<Json>{std::move(json)});
        }
    } else if constexpr (TEAQL_SAMPLE_OPERANDS_OPTIONAL != 0) {
        if (payload == "nullable") {
            entity.updateOrdinary(std::nullopt);
        } else {
            entity.updateOrdinary(17);
        }
    } else {
        entity.updateOrdinary(17);
    }
    Ops::secret(entity, value);
    auto id = entity.id();
    const auto& saved = domain::AuditedSaveExt<typename Ops::Model>::save(
                            std::move(entity).audit_as("Write actual operand values"), user_context)
                            .wait();
    auto outcome = detail::model_json(r);
    detail::model_put(outcome, "ok", bool(saved));
    detail::model_put(outcome, "error", saved ? Json(r) : Json(r, saved.error().to_string(r)));
    detail::model_put(outcome, "id", id);
    auto out = detail::model_json(r);
    detail::model_put(out, "outcome", std::move(outcome));
    detail::model_put(out, "views", read_views<Ops>(user_context, id));
    return out;
}

RuntimeModule& module(UserContext& user_context, std::string_view name) {
    if (name == "plain") {
        return domain::module(user_context);
    }
    if (name == "checker") {
        return domain::moduleWithCheckers(user_context);
    }
    if (name == "behavior") {
        return domain::moduleWithBehaviors(user_context);
    }
    if (name == "combined") {
        return domain::moduleWithBehaviorsAndCheckers(user_context);
    }
    throw std::runtime_error("Unknown operand module factory");
}

Json observe(UserContext& user_context,
             sqlite3* database,
             const Json& fixture,
             const Json& corpus,
             const char*& stage) {
    auto r = user_context.memory_resource();
    const auto& input = field(fixture, "input");
    auto& clock = user_context.make<FixedBusinessClock>(
        UtcDateTime::from_timestamp(1'700'000'000, 0).value());
    user_context.set_business_clock(user_context, clock);
    user_context.disable_sql_log();
    stage = "schema";
    const auto& schema = user_context.ensure_schema().wait();
    auto out = detail::model_json(r);
    detail::model_put(out, "schema_error", schema ? Json(r) : Json(r, schema.error().to_string(r)));
    detail::model_put(out, "schema_stored", physical(r, database));
    Json::Array operations(r);
    if (!schema) {
        detail::model_put(out, "operations", std::move(operations));
        return out;
    }
    auto& sink = user_context.make<Sink>();
    user_context.set_custom_event_sink(user_context, sink);
    if (std::get<bool>(field(input, "logging").data)) {
        user_context.enable_all_sql_log();
    }
    auto sample = text(field(fixture, "family")) == "sample";
    if (sample) {
        auto root = text(field(input, "root"));
        if (root == "missing") {
            fixture_sql(
                database,
                "PRAGMA foreign_keys=OFF; DELETE FROM platform_data; PRAGMA foreign_keys=ON;");
        } else if (root == "query_error") {
            fixture_sql(
                database,
                "PRAGMA foreign_keys=OFF; DROP TABLE platform_data; PRAGMA foreign_keys=ON;");
        } else if (root != "present") {
            throw std::runtime_error("Unknown operand root fixture");
        }
        const auto& target = field(input, "fault_model");
        if (!std::holds_alternative<std::monostate>(target.data)) {
            if (text(target) != "item") {
                throw std::runtime_error("Unknown operand sample trigger");
            }
            fixture_sql(database,
                        "CREATE TRIGGER operand_failure BEFORE INSERT ON item_data WHEN NEW.id=" +
                            std::to_string(std::get<std::uint64_t>(field(input, "fail_at").data)) +
                            " BEGIN SELECT RAISE(ABORT,'operand fixture write failed'); END;");
        }
    } else {
        auto& ids = user_context.make<AtomicCounterIdGenerator>(1000);
        user_context.set_internal_id_generator(user_context, ids);
        if (std::get<bool>(field(input, "fault").data)) {
            auto table_name = text(field(input, "entity")) == "Child" ? "child_data" : "item_data";
            fixture_sql(
                database,
                "CREATE TRIGGER operand_failure BEFORE INSERT ON " + std::string(table_name) +
                    " WHEN NEW.id=1001 BEGIN SELECT RAISE(ABORT,'operand fixture write failed'); END;");
        }
    }
    auto rounds = sample ? std::get<std::uint64_t>(field(input, "rounds").data) : 1;
    for (std::uint64_t index = 0; index < rounds; ++index) {
        user_context.clear_sql_logs();
        sink.records.clear();
        auto before = physical(r, database);
        stage = sample ? "sample" : "typed";
        Json value(r);
        if (sample) {
            auto scale = text(field(input, "scale")) == "Small" ? SampleDataScale::Small
                                                                : SampleDataScale::Tiny;
            const auto& result =
                domain::generateSampleData(
                    user_context, {scale, std::get<std::uint64_t>(field(input, "seed").data)})
                    .wait();
            value = detail::model_json(r);
            detail::model_put(
                value, "error", result ? Json(r) : Json(r, result.error().to_string(r)));
            if (result) {
                auto counts = detail::model_json(r);
                for (const auto& [name, count] : result.value().generated) {
                    detail::model_put(counts, name, std::uint64_t(count));
                }
                Json::Array skipped(r);
                for (const auto& skip : result.value().skipped) {
                    auto item = detail::model_json(r);
                    detail::model_put(item, "entity", skip.entity);
                    detail::model_put(item, "reason", skip.reason);
                    skipped.emplace_back(std::move(item));
                }
                detail::model_put(value, "generated", std::move(counts));
                detail::model_put(value, "skipped", std::move(skipped));
            }
        } else if (text(field(input, "entity")) == "Child") {
            value = typed_operation<ChildOps>(user_context, input, corpus);
        } else {
            value = typed_operation<ItemOps>(user_context, input, corpus);
        }
        stage = "collect";
        auto operation = detail::model_json(r);
        detail::model_put(operation, "before", std::move(before));
        detail::model_put(operation, "value", std::move(value));
        detail::model_put(operation, "after", physical(r, database));
        detail::model_put(operation, "audits", Json(r, sink.records));
        detail::model_put(operation, "logs", logs(user_context));
        operations.emplace_back(std::move(operation));
    }
    detail::model_put(out, "operations", std::move(operations));
    return out;
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto input_resource = input_global.memory_resource();
        auto* path = std::getenv("TEAQL_SAMPLE_OPERANDS_CASES");
        if (!path) {
            throw std::runtime_error("Require complete current operand inputs");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(input_resource);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(input_resource, input);
        if (!corpus ||
            text(field(*corpus, "schema")) != "teaql.cpp.sample_operands_runtime_cases.v1") {
            throw std::runtime_error("Invalid complete current operand corpus");
        }
        std::cout << "{\"input\":" << Json(input_resource, input).dump(input_resource)
                  << ",\"kind\":"
                  << Json(input_resource, std::string_view(TEAQL_SAMPLE_OPERANDS_KIND))
                         .dump(input_resource)
                  << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (text(field(fixture, "kind")) != TEAQL_SAMPLE_OPERANDS_KIND) {
                continue;
            }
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
            const char* stage = "assembly";
            Json retained(destination);
            try {
                auto& runtime_module =
                    module(*user_context, text(field(field(fixture, "input"), "module")));
                auto& schema = user_context->make<domain::LocalSchemaProvider>();
                assemble_generated_sqlite_runtime<domain::DataServiceExecutor, false>(
                    *user_context, runtime_module, user_context->rebind_global(connection), schema);
                {
                    auto local = observe(*user_context, database, fixture, *corpus, stage);
                    retained = Json(destination, local);
                }
                auto stats = user_context->allocation_stats();
                std::cerr << "sample_operand_summary case=" << text(field(fixture, "id"))
                          << " stage=" << stage << " user_peak=" << stats.peak_bytes
                          << " user_objects=" << stats.issued_objects
                          << " global_peak=" << global.allocation_stats().peak_bytes << '\n';
            } catch (const MemoryLimitError&) {
                auto stats = user_context->allocation_stats();
                std::cerr << "sample_operand_budget case=" << text(field(fixture, "id"))
                          << " stage=" << stage << " user_peak=" << stats.peak_bytes
                          << " user_objects=" << stats.issued_objects
                          << " global_peak=" << global.allocation_stats().peak_bytes << '\n';
                throw;
            }
            user_context.reset();
            if (global.live_user_bytes() != baseline) {
                throw std::logic_error("Operand observer retained a closed operation Context");
            }
            detail::model_put(retained, "after_close", physical(destination, database));
            auto record = detail::model_json(destination);
            detail::model_put(record, "id", Json(destination, field(fixture, "id")));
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
