#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/runtime/detail/runtime_log_events.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../parity/fixture_value.hpp"
#include <cstdlib>
#include <iostream>

namespace {
bool flag(const Json& input, std::string_view key) {
    return std::get<bool>(field(input, key).data);
}

ExecutionMetadata metadata(Memory memory, std::string_view scenario, bool correlation) {
    auto result = ExecutionMetadata::unrecorded_query(memory, 3);
    result.backend = "sqlite";
    result.parameterized_query.emplace("SELECT ?, ?, ?", memory);
    result.debug_query.emplace("UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY", memory);
    for (auto value : {"PUBLIC-VALUE", "PRIVATE-BUSINESS", "PASSWORD-CANARY"}) {
        result.params.emplace_back(Value(memory, value));
    }
    constexpr std::string_view intent = "intent PUBLIC-VALUE PRIVATE-BUSINESS PASSWORD-CANARY";
    result.comment.emplace(intent, memory);
    result.trace_chain.emplace_back(TraceKind::Comment, "Probe", "descendant shadow");
    result.trace_chain.emplace_back(TraceKind::Purpose, "Probe", intent);
    result.trace_chain.emplace_back(TraceKind::AuditReason, "Probe", intent);
    result.sql_log.request_trace_chain.emplace_back(TraceKind::Request, "Probe", intent);
    result.sql_log.request_tree.emplace(memory);
    result.sql_log.request_tree->emplace_back(0,
                                              std::nullopt,
                                              TraceKind::Request,
                                              "scope PRIVATE-BUSINESS",
                                              intent,
                                              "read_PUBLIC-VALUE_PRIVATE-BUSINESS_PASSWORD-CANARY");
    result.sql_log.request_tree->emplace_back(
        1, 0, TraceKind::Relation, "children", "nested PASSWORD-CANARY", std::nullopt);
    result.sql_log.generated_sql = true;
    result.sql_log.database_kind.emplace("sqlite", memory);
    result.sql_log.parameter_policies = {SqlParameterLogPolicy::Plain,
                                         SqlParameterLogPolicy::Masked,
                                         SqlParameterLogPolicy::Credential};
    result.sql_log.execution_outcome = SqlExecutionOutcome::Success;
    auto& state = result.sql_log.ensure_telemetry();
    if (correlation) {
        state.correlation.emplace(std::allocator_arg,
                                  Allocator(memory),
                                  "0123456789abcdef0123456789abcdef",
                                  "0123456789abcdef");
    }
    state.mutation_lineage.emplace_back(TraceKind::AuditReason, "Probe", "stale lineage");
    result.started_at = SystemTime{};
    result.ended_at = SystemTime(std::chrono::nanoseconds(1000001500));
    if (scenario == "unknown_policy") {
        result.sql_log.parameter_policies.clear();
    } else if (scenario == "short_policy") {
        result.sql_log.parameter_policies.pop_back();
    } else if (scenario == "long_policy") {
        result.sql_log.parameter_policies.push_back(SqlParameterLogPolicy::Plain);
    } else if (scenario == "short_mask") {
        result.sql_log.masked_parameters = {false};
    } else if (scenario == "raw_safe") {
        result.sql_log.generated_sql = false;
    } else if (scenario == "raw_literal") {
        result.sql_log.generated_sql = false;
        result.parameterized_query =
            String("SELECT 'PUBLIC-VALUE', ?, ?, ? -- PASSWORD-CANARY", memory);
    } else if (scenario == "previous_omission") {
        result.sql_log.omission_reason.emplace("untrusted PASSWORD-CANARY", memory);
    } else if (scenario == "missing_bind") {
        result.parameterized_query = String("SELECT ?, ?, ?, ?", memory);
    } else if (scenario == "unused_bind") {
        result.parameterized_query = String("SELECT ?, ?", memory);
    } else if (scenario == "unknown_dialect") {
        result.sql_log.database_kind = String("opaque", memory);
    } else if (scenario == "unicode") {
        result.params[1] = Value(memory, "\u79d8\u5bc6\U0001f511");
        result.comment = String("intent \u79d8\u5bc6\U0001f511 PASSWORD-CANARY", memory);
    } else if (scenario == "nested_credential") {
        auto value = detail::model_json(memory);
        detail::model_put(value, "password", "NESTED-CREDENTIAL");
        detail::model_put(value, "label", "PUBLIC-VALUE");
        result.params[0] = Value(memory, value);
    } else if (scenario == "reverse_time") {
        result.started_at = SystemTime(std::chrono::seconds(3));
        result.ended_at = SystemTime{};
    } else if (scenario == "huge_time") {
        result.ended_at = SystemTime::from_unix_seconds(10000000000000);
    } else if (scenario == "result_max") {
        result.result_count = std::numeric_limits<std::size_t>::max();
    } else if (scenario == "affected_max") {
        result.result_count.reset();
        result.affected_rows = std::numeric_limits<std::uint64_t>::max();
        result.operation = DataServiceOperation::Update;
    } else if (scenario == "failure") {
        result.sql_log.execution_outcome = SqlExecutionOutcome::Failure;
    } else if (scenario == "cancelled") {
        result.sql_log.execution_outcome = SqlExecutionOutcome::Cancelled;
    } else if (scenario == "batch_children") {
        result.statements.emplace_back(metadata(memory, "baseline", correlation));
        result.statements.emplace_back(metadata(memory, "failure", correlation));
    } else if (scenario == "no_metadata") {
        result.result_count.reset();
        result.sql_log.execution_outcome.reset();
        result.sql_log.request_tree.reset();
    }
    return result;
}

Json parameters(Memory memory, std::span<const Value> values) {
    Json::Array result(memory);
    for (const auto& value : values) {
        result.emplace_back(value.to_json_value(memory));
    }
    return Json(memory, result);
}

Json tree(Memory memory, const SqlLogContext& context) {
    return context.request_tree
               ? QueryRequestTraceNode::to_json_value(memory, *context.request_tree)
               : Json(memory);
}

Json lineage(Memory memory, const SqlLogContext& context) {
    return context.telemetry
               ? detail::runtime_trace(memory, context.telemetry->mutation_lineage, true)
               : Json(memory);
}

Json source_snapshot(Memory memory, const ExecutionMetadata& source) {
    auto result = detail::model_json(memory);
    detail::model_put(result, "params", parameters(memory, source.params));
    detail::model_put(result, "tree", tree(memory, source.sql_log));
    detail::model_put(result, "lineage", lineage(memory, source.sql_log));
    detail::model_put(result, "trace", detail::runtime_trace(memory, source.trace_chain, true));
    detail::model_put(
        result, "comment", source.comment ? Json(memory, *source.comment) : Json(memory));
    detail::model_put(
        result, "debug", source.debug_query ? Json(memory, *source.debug_query) : Json(memory));
    Json::Array children(memory);
    for (const auto& child : source.statements) {
        children.emplace_back(source_snapshot(memory, child));
    }
    detail::model_put(result, "children", Json(memory, children));
    return result;
}

Json entry(Memory memory, const SqlLogEntry& source) {
    auto result = detail::model_json(memory);
    detail::model_put(result, "sql", source.sql);
    detail::model_put(result, "debug", source.debug_sql);
    detail::model_put(result, "pretty", source.pretty_sql);
    detail::model_put(result, "params", parameters(memory, source.params));
    auto optional_text = [&](std::string_view key, const std::optional<String>& value) {
        detail::model_put(result, key, value ? Json(memory, *value) : Json(memory));
    };
    optional_text("comment", source.comment);
    optional_text("purpose", source.purpose);
    optional_text("audit_reason", source.audit_reason);
    detail::model_put(result, "trace", detail::runtime_trace(memory, source.trace_chain, true));
    detail::model_put(result, "path", detail::runtime_trace(memory, source.trace_path, true));
    detail::model_put(result, "tree", tree(memory, source.log_context));
    detail::model_put(result, "lineage", lineage(memory, source.log_context));
    optional_text("mode", source.log_context.mode);
    optional_text("omission", source.log_context.omission_reason);
    Json::Array masks(memory);
    for (bool value : source.log_context.masked_parameters) {
        masks.emplace_back(value);
    }
    detail::model_put(result, "masks", Json(memory, masks));
    detail::model_put(result,
                      "result_count",
                      source.result_count ? Json(memory, *source.result_count) : Json(memory));
    detail::model_put(result,
                      "affected_rows",
                      source.affected_rows ? Json(memory, *source.affected_rows) : Json(memory));
    detail::model_put(result, "summary", source.result_summary);
    detail::model_put(result, "elapsed_us", detail::runtime_diagnostic_elapsed_us(source.elapsed));
    return result;
}

struct Diagnostics final : RuntimeTelemetry {
    using allocator_type = Allocator;
    mutable Vector<RuntimeDiagnosticEvent> events;
    bool enabled;
    String scenario;

    Diagnostics(std::allocator_arg_t, Allocator allocator, bool enabled, std::string_view scenario)
        : events(allocator.resource()), enabled(enabled), scenario(scenario, allocator.resource()) {
    }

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
        if (scenario == "capability_fault") {
            throw std::runtime_error("Controlled capability fault");
        }
        return enabled;
    }

    void record_diagnostic(const RuntimeDiagnosticEvent& event) const override {
        if (scenario == "sink_fault") {
            throw std::runtime_error("Controlled sink fault");
        }
        events.emplace_back(event);
    }
};

Json observe(GlobalContext& global, const Json& input) {
    auto owner = global.memory_resource();
    auto scenario = text(field(input, "scenario"));
    for (auto key : {"TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
                     "TEAQL_SQL_DEBUG_ENDPOINT",
                     "TEAQL_AUDIT_DEBUG_ENDPOINT"}) {
        unsetenv(key);
    }
    setenv("TEAQL_LOG_ENDPOINT", "off", 1);
    if (scenario == "debug_opt_in") {
        setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
               "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
               1);
    }
    RuntimeLoggingOptions options(std::allocator_arg, Allocator(owner));
    options.environment.emplace(owner);
    options.environment->emplace(String("TEAQL_LOG_ENDPOINT", owner), String("off", owner));
    auto& logger = global.make_resource<RuntimeLogger>(options);
    auto& diagnostics = global.make_resource<Diagnostics>(flag(input, "diagnostics"), scenario);
    auto user_context = global.make_user_context(logger);
    auto memory = user_context->memory_resource();
    user_context->set_runtime_telemetry(global, diagnostics);
    auto& buffer = user_context->make<UnifiedLogBuffer>();
    user_context->insert_resource(*user_context, buffer);
    if (!flag(input, "logging")) {
        user_context->disable_sql_log();
    }
    auto source = metadata(memory, scenario, flag(input, "correlation"));
    auto before = source_snapshot(memory, source);
    user_context->record_metadata_log(source);
    auto result = detail::model_json(memory);
    detail::model_put(result, "ok", true);
    detail::model_put(result, "source_unchanged", before == source_snapshot(memory, source));
    Json::Array logs(memory), unified(memory), events(memory);
    for (const auto& value : user_context->sql_logs()) {
        logs.emplace_back(entry(memory, value));
    }
    for (const auto& value : buffer.entries) {
        const auto* sql = std::get_if<SqlLogEntry>(&value.payload);
        if (!sql) {
            throw std::runtime_error("Unexpected non-SQL buffer entry");
        }
        unified.emplace_back(entry(memory, *sql));
    }
    for (const auto& value : diagnostics.events) {
        auto event = detail::model_json(memory);
        detail::model_put(event, "trace_id", value.correlation.trace_id);
        detail::model_put(event, "span_id", value.correlation.span_id);
        auto attributes = detail::model_json(memory);
        for (const auto& [key, attribute] : value.attributes) {
            std::visit(
                [&](const auto& item) {
                    detail::model_put(attributes, key, item);
                },
                attribute.data);
        }
        detail::model_put(event, "attributes", std::move(attributes));
        events.emplace_back(std::move(event));
    }
    detail::model_put(result, "logs", Json(memory, logs));
    detail::model_put(result, "unified", Json(memory, unified));
    detail::model_put(result, "diagnostics", Json(memory, events));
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
            throw std::invalid_argument("Invalid diagnostic privacy input");
        }
        auto result = observe(global, *input);
        std::cout << "TEAQL_PROBE_RESULT " << result.dump(global.memory_resource()) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
