#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/runtime/module.hpp>
#include <teaql/runtime/detail/runtime_log_events.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../parity/fixture_value.hpp"
#include <filesystem>
#include <iostream>
#include <cstdlib>

namespace {
bool flag(const Json& input, std::string_view key) {
    return std::get<bool>(field(input, key).data);
}

ExecutionMetadata metadata(Memory memory, const Json& input) {
    ExecutionMetadata result(std::allocator_arg,
                             Allocator(memory),
                             static_cast<DataServiceOperation>(detail::model_integer<unsigned>(
                                 field(input, "operation"), "operation")));
    result.backend = "sqlite";
    result.parameterized_query.emplace("SELECT ?, ?, ?", memory);
    result.debug_query.emplace("UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY", memory);
    result.params.emplace_back(Value(memory, std::uint64_t(17)));
    result.params.emplace_back(Value(memory, "PRIVATE-BUSINESS"));
    result.params.emplace_back(Value(memory, "PASSWORD-CANARY"));
    result.comment.emplace("root PRIVATE-BUSINESS PASSWORD-CANARY", memory);
    result.trace_chain.emplace_back(TraceKind::Comment, "Probe", "shadow comment");
    result.trace_chain.emplace_back(TraceKind::Purpose, "Probe", "purpose PRIVATE-BUSINESS");
    if (flag(input, "lineage")) {
        result.trace_chain.emplace_back(
            TraceKind::AuditReason, "Probe", "lineage PRIVATE-BUSINESS PASSWORD-CANARY");
    }
    if (flag(input, "ancestry")) {
        result.sql_log.request_trace_chain.emplace_back(
            TraceKind::Request, "Probe", "root request PRIVATE-BUSINESS");
    }
    result.sql_log.generated_sql = true;
    result.sql_log.parameter_policies = {SqlParameterLogPolicy::Plain,
                                         SqlParameterLogPolicy::Masked,
                                         SqlParameterLogPolicy::Credential};
    auto outcome = text(field(input, "outcome"));
    if (outcome != "unknown") {
        result.sql_log.execution_outcome = outcome == "success"   ? SqlExecutionOutcome::Success
                                           : outcome == "failure" ? SqlExecutionOutcome::Failure
                                                                  : SqlExecutionOutcome::Cancelled;
    }
    auto& state = result.sql_log.ensure_telemetry();
    if (flag(input, "correlation")) {
        state.correlation.emplace(std::allocator_arg,
                                  Allocator(memory),
                                  "0123456789abcdef0123456789abcdef",
                                  "0123456789abcdef");
    }
    state.mutation_lineage.emplace_back(TraceKind::AuditReason, "Probe", "stale lineage");
    result.started_at = SystemTime(std::chrono::nanoseconds(0));
    result.ended_at = SystemTime(std::chrono::nanoseconds(1000001500));
    result.result_count = 3;
    return result;
}

struct Diagnostics final : RuntimeTelemetry {
    using allocator_type = Allocator;
    mutable Vector<RuntimeDiagnosticEvent> events;
    bool enabled;

    Diagnostics(std::allocator_arg_t, Allocator allocator, bool enabled)
        : events(allocator.resource()), enabled(enabled) {}

    Memory memory_resource() const noexcept override {
        return events.get_allocator().resource();
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& operation) const override {
        auto noop =
            std::make_obj_using_allocator<NoopRuntimeTelemetry>(Allocator(memory_resource()));
        return noop.start(memory, operation);
    }

    bool records_sql_diagnostics() const override {
        return enabled;
    }

    void record_diagnostic(const RuntimeDiagnosticEvent& event) const override {
        events.emplace_back(event);
    }
};

struct Audit final : SafeAuditEventSink {
    using allocator_type = Allocator;
    mutable Vector<SafeAuditEvent> events;
    bool reject;

    Audit(std::allocator_arg_t, Allocator allocator, bool reject)
        : events(allocator.resource()), reject(reject) {}

    Memory memory_resource() const noexcept {
        return events.get_allocator().resource();
    }

    Result<std::monostate, RuntimeError>
    on_safe_event(Memory memory, const UserContext&, const SafeAuditEvent& event) const override {
        events.emplace_back(event);
        if (reject) {
            return Result<std::monostate, RuntimeError>::err(
                memory, RuntimeError::transaction(memory, "PRIVATE-CUSTOM-SINK-ERROR"));
        }
        return Result<std::monostate, RuntimeError>::ok(memory, {});
    }
};

Json run(GlobalContext& global, const Json& input) {
    auto owner = global.memory_resource();
    std::filesystem::path root(text(field(input, "working_directory")));
    setenv("TEAQL_LOG_ENDPOINT", "off", 1);
    setenv("TEAQL_LOG_FORMAT", "debug", 1);
    for (const char* key : {"TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
                            "TEAQL_SQL_DEBUG_ENDPOINT",
                            "TEAQL_AUDIT_DEBUG_ENDPOINT",
                            "TEAQL_AUDIT_LOG",
                            "TEAQL_SQL_LOG",
                            "TEAQL_AUDIT_LOG_ENTITIES",
                            "TEAQL_SQL_LOG_TABLES"}) {
        unsetenv(key);
    }
    if (flag(input, "debug")) {
        setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
               "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
               1);
        setenv("TEAQL_AUDIT_LOG", "_full_with_payload", 1);
        const auto debug = (root / "sensitive.log").string();
        setenv("TEAQL_AUDIT_DEBUG_ENDPOINT", debug.c_str(), 1);
    }
    RuntimeLoggingOptions options(std::allocator_arg, Allocator(owner));
    options.working_directory.emplace(root.native(), owner);
    options.log_format.emplace(text(field(input, "format")), owner);
    options.environment.emplace(owner);
    options.environment->emplace(String("TEAQL_LOG_ENDPOINT", owner), String("runtime.log", owner));
    auto& logger = global.make_resource<RuntimeLogger>(options);
    auto user_context = global.make_user_context(logger);
    auto memory = user_context->memory_resource();
    auto& diagnostics = global.make_resource<Diagnostics>(flag(input, "diagnostics"));
    auto& audit = global.make_resource<Audit>(flag(input, "reject"));
    auto& buffer = user_context->make<UnifiedLogBuffer>();
    user_context->insert_resource(*user_context, buffer);
    user_context->set_runtime_telemetry(global, diagnostics);
    if (!flag(input, "logging")) {
        user_context->disable_sql_log();
    }
    if (flag(input, "failure")) {
        std::filesystem::remove(root / "runtime.log");
        std::filesystem::create_directory(root / "runtime.log");
    }
    bool ok = true;
    if (text(field(input, "mode")) == "sql") {
        auto source = metadata(memory, input);
        user_context->record_metadata_log(source);
    } else {
        auto& module = global.make<RuntimeModule>();
        EntityDescriptor descriptor(std::allocator_arg, Allocator(owner), "Customer");
        descriptor.audit_mask_fields.emplace_back("name");
        module.descriptor(std::move(descriptor)).apply_to(*user_context);
        user_context->set_custom_event_sink(global, audit);
        Record values(memory);
        values.emplace(String("id", memory), Value(memory, std::uint64_t(42)));
        values.emplace(String("name", memory), Value(memory, "PRIVATE-AUDIT-BUSINESS"));
        values.emplace(String("address", memory), Value(memory, "1 Runtime Road"));
        values.emplace(String("password", memory), Value(memory, "PASSWORD-CANARY"));
        auto event = RawAuditEvent::created(memory, "Customer", values);
        event.trace_chain.emplace_back(
            TraceKind::AuditReason, "Customer", "change PRIVATE-AUDIT-BUSINESS PASSWORD-CANARY");
        ok = bool(user_context->send_event(event));
    }
    auto result = detail::model_json(memory);
    detail::model_put(result, "ok", ok);
    detail::model_put(result, "log_count", std::uint64_t(user_context->sql_logs().size()));
    Json::Array unified(memory), diagnostic_values(memory), custom(memory);
    for (const auto& event : buffer.entries) {
        unified.emplace_back(detail::runtime_trace(memory, event.trace_chain));
    }
    for (const auto& event : diagnostics.events) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "trace_id", event.correlation.trace_id);
        detail::model_put(value, "span_id", event.correlation.span_id);
        auto attributes = detail::model_json(memory);
        for (const auto& [key, attribute] : event.attributes) {
            std::visit(
                [&](const auto& item) {
                    detail::model_put(attributes, key, item);
                },
                attribute.data);
        }
        detail::model_put(value, "attributes", std::move(attributes));
        diagnostic_values.emplace_back(std::move(value));
    }
    for (const auto& event : audit.events) {
        for (const auto& field : event.fields) {
            auto value = detail::model_json(memory);
            detail::model_put(value, "field", field.name);
            detail::model_put(
                value, "value", field.value ? Json(memory, *field.value) : Json(memory));
            detail::model_put(value, "masked", field.masked);
            detail::model_put(value, "truncated", field.truncated);
            custom.emplace_back(std::move(value));
        }
    }
    detail::model_put(result, "unified", std::move(unified));
    detail::model_put(result, "diagnostics", std::move(diagnostic_values));
    detail::model_put(result, "custom", std::move(custom));
    return detail::clone_in(owner, result);
}
}

int main() {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        GlobalContext global;
        std::string line;
        std::getline(std::cin, line);
        auto input = Json::parse(global.memory_resource(), line);
        if (!input) {
            throw std::invalid_argument("An admitted routing input is required");
        }
        auto result = run(global, *input);
        std::cout << "TEAQL_PROBE_RESULT " << result.dump(global.memory_resource()) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
