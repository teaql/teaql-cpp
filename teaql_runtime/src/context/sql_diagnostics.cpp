#include <teaql/runtime/context.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/runtime/detail/runtime_log_events.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <limits>

namespace teaql {
bool UserContext::records_sql_diagnostics() const {
    ensure_open();
    Arena::Quiescence active;
    if (!memory_.closing()) {
        active.attach(const_cast<detail::ContextArena&>(memory_), nullptr, [](void*) noexcept {
            std::terminate();
        });
    }
    try {
        return runtime_telemetry().records_sql_diagnostics();
    } catch (...) {
        return false;
    }
}

void UserContext::export_sql_diagnostic(const SqlLogEntry& entry) const {
    if (!entry.log_context.telemetry || !entry.log_context.telemetry->correlation) {
        return;
    }
    try {
        auto memory = memory_resource();
        auto event = std::make_obj_using_allocator<RuntimeDiagnosticEvent>(
            Allocator(memory), *entry.log_context.telemetry->correlation);
        auto put = [&](std::string_view key, auto&& value) {
            event.attributes.emplace(String(key, memory),
                                     std::make_obj_using_allocator<RuntimeAttributeValue>(
                                         Allocator(memory), std::forward<decltype(value)>(value)));
        };
        put("teaql.sql.debug", std::string_view(entry.debug_sql));
        put("teaql.sql.log_mode", entry.log_context.omission_reason ? "omitted" : "masked");
        constexpr std::string_view operations[]{"select", "insert", "update", "delete", "recover"};
        put("teaql.sql.operation", operations[static_cast<unsigned>(entry.operation)]);
        put("teaql.sql.outcome",
            entry.log_context.execution_outcome ? as_str(*entry.log_context.execution_outcome)
                                                : "unknown");
        put("teaql.sql.elapsed_us", detail::runtime_diagnostic_elapsed_us(entry.elapsed));
        put("teaql.intent.comment",
            entry.comment        ? std::string_view(*entry.comment)
            : entry.audit_reason ? std::string_view(*entry.audit_reason)
                                 : std::string_view{});
        put("teaql.intent.purpose",
            entry.purpose ? std::string_view(*entry.purpose) : std::string_view{});
        auto trace = [&](std::string_view key, std::span<const TraceNode> nodes) {
            auto value = detail::runtime_trace(memory, nodes, true).dump(memory);
            put(key, std::string_view(value));
        };
        trace("teaql.trace_chain", entry.trace_chain);
        trace("teaql.trace_path", entry.trace_path);
        trace("teaql.mutation_lineage", entry.log_context.telemetry->mutation_lineage);
        if (entry.log_context.request_tree) {
            auto tree =
                QueryRequestTraceNode::to_json_value(memory, *entry.log_context.request_tree)
                    .dump(memory);
            put("teaql.request_tree", std::string_view(tree));
        }
        if (entry.result_count) {
            put("teaql.sql.result_count", *entry.result_count);
        }
        if (entry.affected_rows) {
            put("teaql.sql.affected_rows",
                static_cast<std::int64_t>(std::min(
                    *entry.affected_rows,
                    static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))));
        }
        runtime_telemetry().record_diagnostic(event);
    } catch (...) {
        // A telemetry sink cannot replace the original execution outcome.
    }
}
}
