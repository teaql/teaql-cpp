#pragma once
#include <teaql/data_service/types.hpp>
#include <teaql/async/operation.hpp>
#include <teaql/memory/context_box.hpp>
#include <teaql/memory/function_ref.hpp>

namespace teaql {
class SqlStatementTelemetryScope {
public:
    virtual ~SqlStatementTelemetryScope() = default;
    virtual std::optional<SqlExecutionCorrelation> correlation(Memory) const = 0;
    virtual void with_context(FunctionRef<void()> callback) const = 0;
    virtual void finish(SqlExecutionOutcome) = 0;
};

class SqlStatementTelemetry {
public:
    virtual ~SqlStatementTelemetry() = default;
    virtual Memory memory_resource() const noexcept = 0;
    virtual ContextBox<SqlStatementTelemetryScope>&
    start(Memory, std::string_view backend, DataServiceOperation) const = 0;
};

class SqlStatementTelemetryActivation final {
public:
    SqlStatementTelemetryActivation(WakeSignal& wake,
                                    const SqlStatementTelemetry& factory,
                                    bool allow_closing = false)
        : binding_(wake.poll_context(), factory.memory_resource(), factory, allow_closing) {}

private:
    PollContext::Binding binding_;
};

namespace detail {
class StatementCallbackPin final {
public:
    explicit StatementCallbackPin(Memory memory) {
        auto* arena = dynamic_cast<Arena*>(memory);
        if (!arena || arena->closed()) {
            throw std::logic_error("Statement telemetry requires a live Context arena");
        }
        arena->check_thread();
        if (!arena->closing()) {
            pin_.attach(*arena, nullptr, [](void*) noexcept {
                std::terminate();
            });
        }
    }

private:
    Arena::Quiescence pin_;
};
}

ContextBox<SqlStatementTelemetryScope>*
start_sql_statement(WakeSignal&, Memory, std::string_view backend, DataServiceOperation) noexcept;
std::optional<SqlExecutionCorrelation>
sql_statement_correlation(Memory, ContextBox<SqlStatementTelemetryScope>*) noexcept;
void finish_sql_statement(ContextBox<SqlStatementTelemetryScope>*&, SqlExecutionOutcome) noexcept;
void discard_sql_statement(ContextBox<SqlStatementTelemetryScope>*&) noexcept;

template <class Poll>
auto poll_sql_statement(ContextBox<SqlStatementTelemetryScope>* scope, Poll&& poll) {
    if (!scope) {
        return poll();
    }
    detail::StatementCallbackPin active(scope->memory_resource());
    return detail::poll_with_optional_context(scope->get(), std::forward<Poll>(poll));
}
}
