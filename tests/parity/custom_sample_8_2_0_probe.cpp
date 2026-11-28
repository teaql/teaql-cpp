// Observe actual current generated application-owned sample hooks.
#include <cpp_custom_sample_8_2_0.hpp>
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include <cstdlib>
#include <fstream>
#include "fixture_value.hpp"
#include <teaql/core/query_debug.hpp>
#include <teaql/runtime/log_model_debug.hpp>
#include <teaql/runtime/mutation_policy_debug.hpp>
#include <sqlite3.h>
#include <iostream>
using namespace teaql;
namespace domain = cpp_custom_sample_8_2_0;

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

static void execute(Memory r, sqlite3* database, std::string_view query) {
    String text(query, r);
    if (sqlite3_exec(database, text.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

static Json snapshot(Memory r, sqlite3* database, bool candidates) {
    auto output = detail::model_json(r);
    const std::array candidate_names{"platform", "order_status", "person", "record"};
    const std::array catalog_names{"platform", "category"};
    auto names = candidates ? std::span<const char* const>(candidate_names)
                            : std::span<const char* const>(catalog_names);
    for (auto name : names) {
        String physical(name, r);
        physical += "_data";
        detail::model_put(output, name, table(r, database, physical));
    }
    detail::model_put(output, "ids", table(r, database, "teaql_id_space"));
    detail::model_put(output, "autocommit", sqlite3_get_autocommit(database) != 0);
    return output;
}

static String trace_string(Memory r, const TraceChain& trace) {
    String result(r);
    DebugWriter writer(result, {});
    writer.sequence(trace, DefaultDebugElement{});
    return result;
}

struct CandidateSampleDomain {
    using Executor = domain::DataServiceExecutor;
    using Schema = domain::LocalSchemaProvider;

    static RuntimeModule& module(UserContext& user_context, std::string_view mode) {
        return mode == "plain"      ? domain::module(user_context)
               : mode == "checker"  ? domain::moduleWithCheckers(user_context)
               : mode == "behavior" ? domain::moduleWithBehaviors(user_context)
                                    : domain::moduleWithBehaviorsAndCheckers(user_context);
    }

    static SampleDataFuture& sample(UserContext& user_context, SampleDataPlan plan) {
        return domain::generateSampleData(user_context, plan);
    }
};

struct SamplePolicy final : MutationPolicy {
    using allocator_type = Allocator;
    Vector<String>& plans;
    String target;

    SamplePolicy(std::allocator_arg_t, Allocator a, Vector<String>& plans, std::string_view target)
        : plans(plans), target(target, a.resource()) {}

    MutationPolicyIdentity identity(Memory r) const override {
        return MutationPolicyIdentity(
            std::allocator_arg, Allocator(r), "sample-policy", "1", "fingerprint");
    }

    MutationDecision review(Memory r, const UserContext&, const MutationPlan& plan) const override {
        // Use the previously qualified M4 explicit readonly compatibility view.
        for (const auto& operation : plan.operations) {
            (void)static_cast<const Record&>(operation.changed_values.fields);
        }
        plans.emplace_back(debug_string(r, plan));
        return plan.root_entity_type == target
                   ? MutationDecision::deny(r, "SAMPLE-DENIED", "fixture sample policy denial", {})
                   : MutationDecision::allow(r);
    }
};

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

struct CustomState final : SampleDataLogSink {
    using allocator_type = Allocator;
    mutable Json::Array calls;
    mutable Vector<String> messages;
    mutable Json::Array source_records, native_sources;
    String checker_mode, behavior_mode;
    bool active;

    CustomState(std::allocator_arg_t,
                Allocator a,
                std::string_view checker,
                std::string_view behavior,
                bool enabled)
        : calls(a.resource()), messages(a.resource()), source_records(a.resource()),
          native_sources(a.resource()), checker_mode(checker, a.resource()),
          behavior_mode(behavior, a.resource()), active(enabled) {}

    Memory memory_resource() const noexcept override {
        return calls.get_allocator().resource();
    }

    bool enabled(const UserContext&) const override {
        return active;
    }

    void info(const UserContext&, std::string_view message) const override {
        messages.emplace_back(message);
    }

    void on_record(const UserContext& user_context,
                   const SampleDataLogRecord& record) const override {
        if (record.memory_resource() != user_context.memory_resource()) {
            throw std::logic_error("Actual sample record has a foreign operation Context");
        }
        auto r = memory_resource();
        auto value = detail::model_json(r);
        detail::model_put(value, "level", record.level);
        detail::model_put(value, "target", record.target);
        detail::model_put(value, "message", record.message);
        source_records.emplace_back(std::move(value));
        auto source = detail::model_json(r);
        detail::model_put(source, "file", std::string_view(record.location.file_name()));
        detail::model_put(source, "function", std::string_view(record.location.function_name()));
        detail::model_put(source, "line", std::uint64_t(record.location.line()));
        detail::model_put(source, "column", std::uint64_t(record.location.column()));
        native_sources.emplace_back(std::move(source));
        info(user_context, record.message);
    }

    template <class Model>
    void check(std::string_view entity,
               Model& value,
               CheckObjectStatus status,
               const ObjectLocation& location,
               const CheckResults& results) const {
        auto r = memory_resource();
        auto call = detail::model_json(r);
        detail::model_put(call, "hook", "checker");
        detail::model_put(call, "entity", entity);
        detail::model_put(call, "id", value.id());
        detail::model_put(call, "name", value.name());
        detail::model_put(call,
                          "status",
                          status == CheckObjectStatus::Create   ? "Create"
                          : status == CheckObjectStatus::Update ? "Update"
                                                                : "Unknown");
        detail::model_put(call, "before", std::uint64_t(results.size()));
        detail::model_put(call, "location", location.model_path(r));
        calls.emplace_back(call);
    }
};

class PersonRules final : public domain::PersonCheckerLogic {
public:
    using allocator_type = Allocator;
    CustomState& state;

    PersonRules(std::allocator_arg_t, Allocator a, CustomState& state)
        : PersonCheckerLogic(std::allocator_arg, a), state(state) {}

    void checkAndFixPerson(const UserContext& user_context,
                           domain::Person& value,
                           CheckObjectStatus status,
                           const ObjectLocation& location,
                           CheckResults& results) const override {
        state.check("Person", value, status, location, results);
        if (state.checker_mode == "fix_person") {
            String name("fixed ", user_context.memory_resource());
            detail::sample_log_number(name, value.id());
            value.updateName(name).updatePhase("CUSTOM");
        }
        if (state.checker_mode == "reject_person" && value.id() == 3) {
            required(false, "custom_field", location, results);
        }
    }
};

class RecordRules final : public domain::RecordCheckerLogic {
public:
    using allocator_type = Allocator;
    CustomState& state;

    RecordRules(std::allocator_arg_t, Allocator a, CustomState& state)
        : RecordCheckerLogic(std::allocator_arg, a), state(state) {}

    void checkAndFixRecord(const UserContext&,
                           domain::Record& value,
                           CheckObjectStatus status,
                           const ObjectLocation& location,
                           CheckResults& results) const override {
        state.check("Record", value, status, location, results);
        if (state.checker_mode == "reject_record" && value.id() == 3) {
            required(false, "custom_field", location, results);
        }
    }
};

template <class Base>
class Behavior final : public Base {
public:
    using allocator_type = Allocator;
    CustomState& state;

    Behavior(std::allocator_arg_t, Allocator a, CustomState& state)
        : Base(std::allocator_arg, a), state(state) {}

    RuntimeHookResult
    before_select(Memory r, const UserContext&, SelectQuery& query) const override {
        auto call = detail::model_json(r);
        detail::model_put(call, "hook", "select");
        detail::model_put(call, "entity", query.entity);
        state.calls.emplace_back(call);
        if (query.entity == "OrderStatus") {
            if (state.behavior_mode == "reverse_constants") {
                query.order_by.emplace_back(OrderBy::desc(r, "id"));
            }
            if (state.behavior_mode == "deny_query") {
                return RuntimeHookResult::err(
                    r, RuntimeError::behavior(r, "fixture sample query denied"));
            }
        }
        return RuntimeHookResult::ok(r, {});
    }

    RuntimeHookResult
    before_insert(Memory r, const UserContext&, InsertCommand& command) const override {
        Json::Object values(r);
        for (const auto& [name, value] : command.values) {
            values.emplace(String(name, r), Json(r, debug_string(r, value)));
        }
        auto call = detail::model_json(r);
        detail::model_put(call, "hook", "insert");
        detail::model_put(call, "entity", command.entity);
        detail::model_put(call, "values", Json(r, values));
        state.calls.emplace_back(call);
        auto found = command.values.fields.find("id");
        auto id = found == command.values.fields.end() ? 0 : found->second.try_u64().value_or(0);
        if (id == 3 &&
            ((state.behavior_mode == "deny_insert_person" && command.entity == "Person") ||
             (state.behavior_mode == "deny_insert_record" && command.entity == "Record"))) {
            return RuntimeHookResult::err(
                r, RuntimeError::behavior(r, "fixture sample insert denied"));
        }
        return RuntimeHookResult::ok(r, {});
    }
};

template <class Domain>
static Json observe(UserContext& user_context, sqlite3* database, const Json& input) {
    auto r = user_context.memory_resource();
    auto mode = text(field(input, "module"));
    bool candidates = text(field(input, "fixture")) == "candidates";
    auto& clock = user_context.make<FixedBusinessClock>(
        UtcDateTime::from_timestamp(1'700'000'000, 0).value());
    user_context.set_business_clock(user_context, clock);
    user_context.disable_sql_log();
    auto schema_before = snapshot(r, database, candidates);
    const auto& schema = user_context.ensure_schema().wait();
    auto schema_stored = snapshot(r, database, candidates);
    if (!schema) {
        auto output = detail::model_json(r);
        detail::model_put(output, "schema_error", schema.error().to_string(r));
        detail::model_put(output, "schema_before", std::move(schema_before));
        detail::model_put(output, "schema_stored", std::move(schema_stored));
        detail::model_put(output, "prepared", Json(r));
        detail::model_put(output, "rounds", Json(r, Json::Array(r)));
        return output;
    }
    execute(r, database, "PRAGMA foreign_keys=OFF;");
    auto state = text(field(input, "state"));
    String constant(candidates ? "order_status_data" : "category_data", r);
    if (state == "missing_root") {
        execute(r, database, "DELETE FROM platform_data;");
    } else if (state == "missing_constant") {
        String statement("DELETE FROM ", r);
        statement += constant;
        statement += ";";
        execute(r, database, statement);
    } else if (state == "deleted_constant") {
        String statement("UPDATE ", r);
        statement += constant;
        statement += " SET version=-1;";
        execute(r, database, statement);
    } else if (state == "failed_constant_query") {
        String statement("DROP TABLE ", r);
        statement += constant;
        statement += ";";
        execute(r, database, statement);
    } else if (state != "normal") {
        throw std::logic_error("Invalid sample state");
    }
    if (auto* fault = optional(input, "fault")) {
        auto name = text(*fault);
        if (!candidates || (name != "person" && name != "record")) {
            throw std::logic_error("Invalid sample fault table");
        }
        String statement("CREATE TRIGGER sample_failure BEFORE INSERT ON ", r);
        statement += name;
        statement +=
            "_data WHEN NEW.id=3 BEGIN SELECT RAISE(ABORT,'sample catalog fixture failed'); END;";
        execute(r, database, statement);
    }
    execute(r, database, "PRAGMA foreign_keys=ON;");
    auto& custom = user_context.make<CustomState>(text(field(input, "checker")),
                                                  text(field(input, "behavior")),
                                                  std::get<bool>(field(input, "enabled").data));
    RuntimeModule& application_module = Domain::module(user_context, mode);
    if (custom.checker_mode != "none") {
        auto& person_logic = user_context.make<PersonRules>(custom);
        auto& person_checker = user_context.make<domain::PersonChecker>(person_logic);
        auto& person_adapter =
            user_context.make<TypedEntityChecker<domain::Person, domain::PersonChecker>>(
                user_context, person_checker);
        application_module.checker(user_context, person_adapter);
        auto& record_logic = user_context.make<RecordRules>(custom);
        auto& record_checker = user_context.make<domain::RecordChecker>(record_logic);
        auto& record_adapter =
            user_context.make<TypedEntityChecker<domain::Record, domain::RecordChecker>>(
                user_context, record_checker);
        application_module.checker(user_context, record_adapter);
    }
    if (custom.behavior_mode != "none") {
        application_module.entity_with_behavior<domain::Platform>(
            user_context, user_context.make<Behavior<domain::PlatformBehavior>>(custom));
        application_module.entity_with_behavior<domain::OrderStatus>(
            user_context, user_context.make<Behavior<domain::OrderStatusBehavior>>(custom));
        application_module.entity_with_behavior<domain::Person>(
            user_context, user_context.make<Behavior<domain::PersonBehavior>>(custom));
        application_module.entity_with_behavior<domain::Record>(
            user_context, user_context.make<Behavior<domain::RecordBehavior>>(custom));
    }
    application_module.apply_to(user_context);
    user_context.insert_resource(user_context, static_cast<SampleDataLogSink&>(custom));
    user_context.set_trace_id("sample");
    user_context.set_user_identifier("fixture");
    auto& plans = user_context.make<Vector<String>>();
    auto governance = text(field(input, "governance"));
    if (governance != "default") {
        auto target = governance == "deny_person"   ? "Person"
                      : governance == "deny_record" ? "Record"
                                                    : "";
        auto& policy = user_context.make<SamplePolicy>(plans, target);
        auto registry = user_context.make_ref<FunctionMutationPolicyRegistry>(
            [&policy, r](Memory target, std::string_view) -> std::optional<MutationPolicyBorrow> {
                return MutationPolicyBorrow(
                    std::allocator_arg, Allocator(target), policy, detail::resource_arena(r));
            });
        user_context.set_mutation_policy_registry(registry);
        if (governance == "approved") {
            auto approval = user_context.make_ref<FunctionMutationPolicyApprovalProvider>(
                [](Memory target, const MutationPolicyIdentity& identity)
                    -> std::optional<MutationPolicyApproval> {
                    return MutationPolicyApproval(std::allocator_arg,
                                                  Allocator(target),
                                                  identity,
                                                  "reviewer",
                                                  SystemTime::from_unix_seconds(0));
                });
            user_context.set_mutation_policy_approval_provider(approval);
        }
    }
    user_context.enable_all_sql_log();
    auto& sink = user_context.make<Sink>();
    user_context.set_custom_event_sink(user_context, sink);
    auto prepared = snapshot(r, database, candidates);
    Json::Array rounds(r);
    for (std::uint64_t i = 0; i < std::get<std::uint64_t>(field(input, "rounds").data); ++i) {
        user_context.clear_sql_logs();
        plans.clear();
        sink.records.clear();
        custom.calls.clear();
        custom.messages.clear();
        custom.source_records.clear();
        custom.native_sources.clear();
        auto before = snapshot(r, database, candidates);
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
        detail::model_put(round, "after", snapshot(r, database, candidates));
        detail::model_put(round, "logs", Json(r, logs));
        Json::Array reviewed(r);
        for (const auto& plan : plans) {
            reviewed.emplace_back(plan);
        }
        detail::model_put(round, "plans", Json(r, reviewed));
        detail::model_put(round, "audits", Json(r, sink.records));
        detail::model_put(round, "calls", Json(r, custom.calls));
        Json::Array messages(r);
        for (const auto& message : custom.messages) {
            messages.emplace_back(message);
        }
        detail::model_put(round, "messages", Json(r, messages));
        detail::model_put(round, "source_records", Json(r, custom.source_records));
        detail::model_put(round, "native_sources", Json(r, custom.native_sources));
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
        auto* path = std::getenv("TEAQL_CUSTOM_SAMPLE_CASES");
        if (!path) {
            throw std::runtime_error("Require complete current custom sample inputs");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(input_resource);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(input_resource, input);
        if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.custom_sample_cases.v1") {
            throw std::runtime_error("Invalid complete current custom sample corpus");
        }
        auto* family = std::getenv("TEAQL_CUSTOM_SAMPLE_FAMILY");
        if (!family ||
            (std::string_view(family) != "full" && std::string_view(family) != "focused")) {
            throw std::runtime_error("Require the ordered current custom sample family");
        }
        std::cout << "{\"input\":" << Json(input_resource, input).dump(input_resource)
                  << ",\"family\":"
                  << Json(input_resource, std::string_view(family)).dump(input_resource)
                  << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (text(field(fixture, "family")) != family) {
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
                auto& runtime_module = CandidateSampleDomain::module(
                    *user_context, text(field(field(fixture, "input"), "module")));
                auto& schema = user_context->make<domain::LocalSchemaProvider>();
                assemble_generated_sqlite_runtime<domain::DataServiceExecutor, false>(
                    *user_context, runtime_module, user_context->rebind_global(connection), schema);
                {
                    stage = "sample_and_hooks";
                    auto local = observe<CandidateSampleDomain>(
                        *user_context, database, field(fixture, "input"));
                    retained = Json(destination, local);
                }
                auto stats = user_context->allocation_stats();
                std::cerr << "custom_sample_summary case=" << text(field(fixture, "id"))
                          << " stage=" << stage << " user_peak=" << stats.peak_bytes
                          << " user_objects=" << stats.issued_objects
                          << " global_peak=" << global.allocation_stats().peak_bytes << '\n';
            } catch (const MemoryLimitError&) {
                auto stats = user_context->allocation_stats();
                std::cerr << "custom_sample_budget case=" << text(field(fixture, "id"))
                          << " stage=" << stage << " user_peak=" << stats.peak_bytes
                          << " user_objects=" << stats.issued_objects
                          << " global_peak=" << global.allocation_stats().peak_bytes << '\n';
                throw;
            }
            user_context.reset();
            if (global.live_user_bytes() != baseline) {
                throw std::logic_error(
                    "Custom sample observer retained a closed operation Context");
            }
            detail::model_put(retained, "after_close", snapshot(destination, database, true));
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
