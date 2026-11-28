#include <teaql/data_service/statement_telemetry.hpp>

namespace teaql {
ContextBox<SqlStatementTelemetryScope>*
start_sql_statement(WakeSignal& wake,
                    Memory memory,
                    std::string_view backend,
                    DataServiceOperation operation) noexcept {
    try {
        auto* factory = wake.poll_context().find<SqlStatementTelemetry>(memory, true);
        if (!factory) {
            return nullptr;
        }
        detail::StatementCallbackPin active(memory);
        auto& scope = factory->start(memory, backend, operation);
        if (!scope.available()) {
            return nullptr;
        }
        if (scope.memory_resource() != memory) {
            detail::StatementCallbackPin foreign(scope.memory_resource());
            scope.reset();
            return nullptr;
        }
        scope.claim();
        return &scope;
    } catch (...) {
        return nullptr;
    }
}

std::optional<SqlExecutionCorrelation>
sql_statement_correlation(Memory memory, ContextBox<SqlStatementTelemetryScope>* scope) noexcept {
    try {
        if (scope) {
            detail::StatementCallbackPin owner(scope->memory_resource());
            detail::StatementCallbackPin destination(memory);
            if (auto* value = scope->get()) {
                return detail::clone_in(memory, value->correlation(memory));
            }
        }
    } catch (...) {
    }
    return {};
}

void finish_sql_statement(ContextBox<SqlStatementTelemetryScope>*& scope,
                          SqlExecutionOutcome outcome) noexcept {
    if (auto* owned = std::exchange(scope, nullptr)) {
        try {
            detail::StatementCallbackPin active(owned->memory_resource());
            try {
                if (auto* value = owned->get()) {
                    value->finish(outcome);
                }
            } catch (...) {
            }
            owned->reset();
        } catch (...) {
        }
    }
}

void discard_sql_statement(ContextBox<SqlStatementTelemetryScope>*& scope) noexcept {
    if (auto* owned = std::exchange(scope, nullptr)) {
        try {
            detail::StatementCallbackPin active(owned->memory_resource());
            owned->reset();
        } catch (...) {
        }
    }
}
}
