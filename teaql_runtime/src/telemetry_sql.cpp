#include <teaql/runtime/context.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/data_service/statement_telemetry.hpp>

namespace teaql {
namespace {
std::string_view statement_operation_name(DataServiceOperation operation) {
    switch (operation) {
    case DataServiceOperation::Query:
        return "query";
    case DataServiceOperation::Insert:
        return "insert";
    case DataServiceOperation::Update:
        return "update";
    case DataServiceOperation::Delete:
        return "delete";
    case DataServiceOperation::Recover:
        return "recover";
    case DataServiceOperation::Batch:
        return "batch";
    case DataServiceOperation::Schema:
        return "schema";
    }
    throw std::invalid_argument("Unknown SQL statement operation");
}

class RuntimeStatementScope final : public SqlStatementTelemetryScope {
public:
    explicit RuntimeStatementScope(FailOpenRuntimeTelemetryScope& scope) : scope_(scope) {}

    ~RuntimeStatementScope() override {
        scope_.close();
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        return scope_.correlation(memory);
    }

    void with_context(FunctionRef<void()> callback) const override {
        scope_.poll_with_context([&] {
            callback();
            return std::monostate{};
        });
    }

    void finish(SqlExecutionOutcome outcome) override {
        if (outcome == SqlExecutionOutcome::Success) {
            scope_.success(RuntimeAttributes(scope_.memory_resource()));
        } else {
            scope_.failure(outcome == SqlExecutionOutcome::Cancelled ? "sql_execution_cancelled"
                                                                     : "sql_execution_failure");
        }
    }

private:
    FailOpenRuntimeTelemetryScope& scope_;
};

class RuntimeStatementFactory final : public SqlStatementTelemetry {
public:
    using allocator_type = Allocator;

    RuntimeStatementFactory(std::allocator_arg_t,
                            Allocator allocator,
                            const ResourceBorrow<const RuntimeTelemetry>& telemetry)
        : telemetry_(std::allocator_arg, allocator, telemetry) {}

    Memory memory_resource() const noexcept override {
        return telemetry_.memory_resource();
    }

    ContextBox<SqlStatementTelemetryScope>&
    start(Memory memory, std::string_view backend, DataServiceOperation operation) const override {
        String name(backend, memory);
        name += ".statement";
        RuntimeOperation operation_info(std::allocator_arg, Allocator(memory), "provider", name);
        operation_info.attribute("teaql.provider.kind", backend)
            .attribute("teaql.provider.execution", "statement")
            .attribute("teaql.provider.operation", statement_operation_name(operation));
        auto& scope = start_runtime_operation(memory, telemetry_.get(), operation_info);
        try {
            return detail::resource_arena(memory).make<ContextBox<SqlStatementTelemetryScope>>(
                std::in_place_type<RuntimeStatementScope>, scope);
        } catch (...) {
            scope.close();
            throw;
        }
    }

private:
    ResourceBorrow<const RuntimeTelemetry> telemetry_;
};
}

const SqlStatementTelemetry* UserContext::sql_statement_factory() const {
    ensure_open();
    if (!records_sql_diagnostics()) {
        return nullptr;
    }
    (void)runtime_telemetry();
    return &make<RuntimeStatementFactory>(*runtime_telemetry_);
}
}
