#pragma once
#include <teaql/core/trace.hpp>
#include <teaql/memory/clone.hpp>
#include <teaql/memory/scoped.hpp>

namespace teaql {
struct SqlExecutionCorrelation {
    using allocator_type = Allocator;
    String trace_id, span_id;

    SqlExecutionCorrelation(std::allocator_arg_t,
                            Allocator allocator,
                            std::string_view trace,
                            std::string_view span)
        : trace_id(trace, allocator.resource()), span_id(span, allocator.resource()) {}

    SqlExecutionCorrelation(std::allocator_arg_t,
                            Allocator allocator,
                            const SqlExecutionCorrelation& other)
        : SqlExecutionCorrelation(std::allocator_arg, allocator, other.trace_id, other.span_id) {}

    SqlExecutionCorrelation(std::allocator_arg_t,
                            Allocator allocator,
                            SqlExecutionCorrelation&& other)
        : SqlExecutionCorrelation(detail::move_to(allocator.resource(), std::move(other))) {}

    SqlExecutionCorrelation(const SqlExecutionCorrelation&) = delete;
    SqlExecutionCorrelation(SqlExecutionCorrelation&&) noexcept = default;

    SqlExecutionCorrelation& operator=(SqlExecutionCorrelation&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const noexcept {
        return trace_id.get_allocator().resource();
    }

    bool operator==(const SqlExecutionCorrelation&) const = default;
};

struct SqlTelemetryState {
    using allocator_type = Allocator;
    std::optional<SqlExecutionCorrelation> correlation;
    TraceChain mutation_lineage;

    SqlTelemetryState(std::allocator_arg_t, Allocator allocator)
        : mutation_lineage(allocator.resource()) {}

    SqlTelemetryState(std::allocator_arg_t, Allocator allocator, const SqlTelemetryState& other)
        : correlation(detail::clone_in(allocator.resource(), other.correlation)),
          mutation_lineage(other.mutation_lineage, allocator.resource()) {}

    SqlTelemetryState(std::allocator_arg_t, Allocator allocator, SqlTelemetryState&& other)
        : SqlTelemetryState(detail::move_to(allocator.resource(), std::move(other))) {}

    SqlTelemetryState(const SqlTelemetryState&) = delete;
    SqlTelemetryState(SqlTelemetryState&&) noexcept = default;

    SqlTelemetryState& operator=(SqlTelemetryState&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const noexcept {
        return mutation_lineage.get_allocator().resource();
    }

    bool operator==(const SqlTelemetryState&) const = default;
};
}
