#pragma once
#include <teaql/runtime/context.hpp>
#include <teaql/data_service/statement_telemetry.hpp>

namespace teaql::detail {
struct GeneratedExecutionOwner {};

inline bool generated_execution_owned(const UserContext& user_context, const WakeSignal& wake) {
    auto owner = wake.poll_context().identity<GeneratedExecutionOwner>();
    return owner && *owner == user_context.scope_identity();
}

class GeneratedExecutionActivation final {
public:
    GeneratedExecutionActivation(WakeSignal& wake,
                                 std::uint64_t owner,
                                 const SqlStatementTelemetry* factory,
                                 bool allow_closing = false)
        : owner_(wake.poll_context(), std::type_identity<GeneratedExecutionOwner>{}, owner) {
        if (factory) {
            statement_.emplace(wake, *factory, allow_closing);
        }
    }

private:
    PollContext::IdentityBinding owner_;
    std::optional<SqlStatementTelemetryActivation> statement_;
};
}
