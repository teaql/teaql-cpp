#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/detail/runtime_logging.hpp>
#include <teaql/runtime/detail/runtime_log_events.hpp>
#include <teaql/runtime/event.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <limits>

namespace teaql::detail {
std::string_view runtime_trace_kind(TraceKind kind, bool diagnostic) {
    constexpr std::string_view names[]{"Operation",
                                       "Request",
                                       "Relation",
                                       "Entity",
                                       "Provider",
                                       "Sql",
                                       "Comment",
                                       "Purpose",
                                       "AuditReason"};
    constexpr std::string_view diagnostic_names[]{"operation",
                                                  "request",
                                                  "relation",
                                                  "entity",
                                                  "provider",
                                                  "sql",
                                                  "comment",
                                                  "purpose",
                                                  "audit_reason"};
    auto index = static_cast<unsigned>(kind);
    if (index >= std::size(names)) {
        throw std::invalid_argument("Unknown runtime trace kind");
    }
    return diagnostic ? diagnostic_names[index] : names[index];
}

Json runtime_trace(Memory memory, std::span<const TraceNode> trace, bool diagnostic) {
    Json::Array nodes(memory);
    for (const auto& node : trace) {
        auto value = model_json(memory);
        model_put(value, "kind", runtime_trace_kind(node.kind, diagnostic));
        model_put(value, "name", node.entity_type);
        model_put(value, "detail", node.comment);
        nodes.emplace_back(std::move(value));
    }
    return Json(memory, std::move(nodes));
}

std::uint64_t runtime_elapsed_us(LogDuration duration) {
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    const auto fraction = duration.nanos / 1000;
    if (duration.seconds > maximum / 1000000 ||
        (duration.seconds == maximum / 1000000 && fraction > maximum % 1000000)) {
        throw std::overflow_error("Elapsed microseconds exceed the JSON integer range");
    }
    return duration.seconds * 1000000 + fraction;
}

std::int64_t runtime_diagnostic_elapsed_us(LogDuration duration) noexcept {
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    if (duration.seconds > static_cast<std::uint64_t>(maximum) / 1000000) {
        return maximum;
    }
    const auto value = duration.seconds * 1000000 + duration.nanos / 1000;
    return value > static_cast<std::uint64_t>(maximum) ? maximum : static_cast<std::int64_t>(value);
}
}

namespace teaql {
bool RuntimeLogger::sql(Memory memory, const SqlLogEntry& entry) const noexcept {
    try {
        auto safe = detail::sql_entry_projection(memory, entry, false);
        const auto outcome = safe.log_context.execution_outcome
                                 ? as_str(*safe.log_context.execution_outcome)
                                 : "unknown";
        auto fields = detail::model_json(memory);
        detail::model_put(fields, "category", "SQL");
        detail::model_put(fields, "outcome", outcome);
        detail::model_put(fields, "sql", safe.debug_sql);
        auto put_optional = [&](std::string_view key, const std::optional<String>& value) {
            detail::model_put(fields, key, value ? Json(memory, *value) : Json(memory));
        };
        put_optional("comment", safe.comment);
        put_optional("purpose", safe.purpose);
        put_optional("audit_reason", safe.audit_reason);
        put_optional("omission_reason", safe.log_context.omission_reason);
        detail::model_put(fields, "trace_chain", detail::runtime_trace(memory, safe.trace_chain));
        detail::model_put(fields, "trace_path", detail::runtime_trace(memory, safe.trace_path));
        detail::model_put(fields,
                          "result_count",
                          safe.result_count ? Json(memory, std::uint64_t(*safe.result_count))
                                            : Json(memory));
        detail::model_put(fields,
                          "affected_rows",
                          safe.affected_rows ? Json(memory, *safe.affected_rows) : Json(memory));
        detail::model_put(fields, "elapsed_us", detail::runtime_elapsed_us(safe.elapsed));
        if (safe.log_context.telemetry && safe.log_context.telemetry->correlation) {
            detail::model_put(
                fields, "trace_id", safe.log_context.telemetry->correlation->trace_id);
        }
        String event("sql.", memory);
        event += outcome;
        return write(memory,
                     outcome == "failure" || outcome == "cancelled" ? "ERROR" : "INFO",
                     event,
                     "TeaQL SQL execution",
                     fields);
    } catch (...) {
        detail::runtime_logging_failure(memory, "teaql", "log_write_failed");
        return false;
    }
}

bool RuntimeLogger::audit(Memory memory, const SafeAuditEvent& event) const noexcept {
    try {
        auto fields = detail::model_json(memory);
        detail::model_put(fields, "category", "AUDIT");
        detail::model_put(fields, "outcome", "success");
        detail::model_put(fields, "entity", event.entity);
        detail::model_put(
            fields, "entity_id", event.entity_id ? Json(memory, *event.entity_id) : Json(memory));
        detail::model_put(fields, "trace_chain", detail::runtime_trace(memory, event.trace_chain));
        Json::Array changes(memory);
        for (const auto& field : event.fields) {
            auto value = detail::model_json(memory);
            detail::model_put(value, "field", field.name);
            detail::model_put(
                value, "value", field.value ? Json(memory, *field.value) : Json(memory));
            detail::model_put(value, "masked", field.masked);
            detail::model_put(value, "truncated", field.truncated);
            changes.emplace_back(std::move(value));
        }
        detail::model_put(fields, "fields", std::move(changes));
        return write(memory, "INFO", "audit.event", "TeaQL audit event", fields);
    } catch (...) {
        detail::runtime_logging_failure(memory, "teaql", "log_write_failed");
        return false;
    }
}
}
