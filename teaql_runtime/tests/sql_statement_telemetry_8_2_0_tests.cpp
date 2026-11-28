#include <teaql/data_service/statement_telemetry.hpp>
#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/provider_sqlite/dialect.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/sql/executor.hpp>
#include <sqlite3.h>
#include <charconv>
#include <iostream>
#include <thread>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

struct StatementState {
    unsigned starts = 0, finishes = 0, drops = 0, polls = 0;
    unsigned mode = 0;
    bool active = false, fail_start = false, fail_correlation = false, fail_finish = false;
    SqlExecutionOutcome outcome = SqlExecutionOutcome::Cancelled;
};

struct StatementScope final : SqlStatementTelemetryScope {
    StatementState& state;
    std::string_view identity;

    StatementScope(StatementState& state, std::string_view identity)
        : state(state), identity(identity) {}

    ~StatementScope() override {
        ++state.drops;
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        if (state.fail_correlation) {
            throw std::runtime_error("correlation adapter failure");
        }
        return std::make_obj_using_allocator<SqlExecutionCorrelation>(
            Allocator(memory), identity, identity);
    }

    void with_context(FunctionRef<void()> callback) const override {
        struct Restore {
            bool& active;
            bool previous;

            ~Restore() {
                active = previous;
            }
        } restore{state.active, state.active};

        state.active = true;
        if (state.mode == 1) {
            return;
        }
        if (state.mode == 2) {
            throw std::runtime_error("activation failed before callback");
        }
        callback();
        if (state.mode == 3) {
            throw std::runtime_error("activation failed after callback");
        }
        if (state.mode == 4) {
            callback();
        }
    }

    void finish(SqlExecutionOutcome outcome) override {
        ++state.finishes;
        state.outcome = outcome;
        if (state.fail_finish) {
            throw std::runtime_error("finish adapter failure");
        }
    }
};

struct StatementFactory final : SqlStatementTelemetry {
    using allocator_type = Allocator;
    Memory memory, output_memory = nullptr;
    StatementState& state;
    std::string_view identity;
    mutable ContextBox<SqlStatementTelemetryScope>* reused = nullptr;

    StatementFactory(std::allocator_arg_t,
                     Allocator allocator,
                     StatementState& state,
                     std::string_view identity)
        : memory(allocator.resource()), state(state), identity(identity) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    ContextBox<SqlStatementTelemetryScope>&
    start(Memory destination, std::string_view, DataServiceOperation) const override {
        ++state.starts;
        if (state.fail_start) {
            throw std::runtime_error("factory adapter failure");
        }
        if (reused) {
            return *reused;
        }
        return detail::async_arena(output_memory ? output_memory : destination)
            .make<ContextBox<SqlStatementTelemetryScope>>(
                std::in_place_type<StatementScope>, state, identity);
    }
};

void poll_bindings() {
    GlobalContext global;
    StatementState state;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& outer = global.make<StatementFactory>(state, "outer");
    auto& inner = user_context->make<StatementFactory>(state, "inner");
    WakeSignal root, child, leaf;
    WakeSignal::Forward child_link, leaf_link;
    child_link.attach(child, root);
    leaf_link.attach(leaf, child);
    auto current = [&] {
        auto* scope = start_sql_statement(leaf, memory, "sqlite", DataServiceOperation::Query);
        check(scope != nullptr, "A child poll must inherit the awaiting factory");
        auto correlation = sql_statement_correlation(memory, scope);
        check(correlation.has_value(), "An active statement supplies correlation");
        discard_sql_statement(scope);
        return std::move(correlation->trace_id);
    };
    for (unsigned poll = 0; poll < 2; ++poll) {
        {
            SqlStatementTelemetryActivation active(root, outer);
            check(current() == "outer", "Parent activation must be visible");
            try {
                SqlStatementTelemetryActivation nested(child, inner);
                check(current() == "inner", "Nearest nested activation wins");
                if (!poll) {
                    throw 17;
                }
            } catch (int value) {
                check(value == 17, "Business exception is preserved");
            }
            check(current() == "outer", "Exception or return restores the parent");
            auto ticket = root.ticket();
            std::thread worker([&] {
                leaf.notify();
            });
            worker.join();
            check(root.ticket() != ticket, "Native notification still forwards independently");
        }
        check(start_sql_statement(leaf, memory, "sqlite", DataServiceOperation::Query) == nullptr,
              "No factory may remain installed between polls");
    }
    {
        SqlStatementTelemetryActivation active(root, inner);
        auto before = state.starts;
        check(start_sql_statement(leaf,
                                  next_user_context->memory_resource(),
                                  "sqlite",
                                  DataServiceOperation::Query) == nullptr &&
                  state.starts == before,
              "A sibling Context cannot borrow a UserContext factory");
    }
    bool rejected = false;
    try {
        WakeSignal::Forward cycle;
        cycle.attach(root, leaf);
    } catch (const std::logic_error&) {
        rejected = true;
    }
    check(rejected, "Capability propagation must preserve cycle rejection");
    check(state.finishes == 0 && state.drops == state.starts,
          "Discard destroys every scope without inventing a terminal outcome");
}

void adapter_failures() {
    GlobalContext global;
    StatementState state;
    auto user_context = global.make_user_context();
    auto other_user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& factory = user_context->make<StatementFactory>(state, "fault-test");
    WakeSignal wake;
    SqlStatementTelemetryActivation active(wake, factory);
    for (unsigned mode = 0; mode <= 4; ++mode) {
        state.mode = mode;
        auto* scope = start_sql_statement(wake, memory, "sqlite", DataServiceOperation::Query);
        check(scope != nullptr, "Ordinary adapter start must succeed");
        auto before = state.polls;
        auto pending = poll_sql_statement(scope, [&]() -> std::optional<int> {
            ++state.polls;
            return {};
        });
        check(!pending && state.polls == before + (mode == 4 ? 2 : 1),
              "Pending is a completed poll; fallback must not repeat it");
        state.fail_finish = true;
        finish_sql_statement(scope, SqlExecutionOutcome::Success);
        finish_sql_statement(scope, SqlExecutionOutcome::Failure);
        check(!scope && state.outcome == SqlExecutionOutcome::Success,
              "Throwing finish is consumed exactly once");
    }
    state.mode = 0;
    state.fail_start = true;
    check(!start_sql_statement(wake, memory, "sqlite", DataServiceOperation::Query),
          "Factory exceptions must leave business execution available");
    state.fail_start = false;
    auto* scope = start_sql_statement(wake, memory, "sqlite", DataServiceOperation::Query);
    state.fail_correlation = true;
    check(!sql_statement_correlation(global.memory_resource(), scope),
          "Correlation failure is optional even during an explicit destination copy");
    state.fail_correlation = false;
    auto copy = sql_statement_correlation(global.memory_resource(), scope);
    check(copy && copy->memory_resource() == global.memory_resource(),
          "Retained correlation uses the explicit destination allocator");
    bool preserved = false;
    try {
        (void)poll_sql_statement(scope, [&]() -> int {
            throw 29;
        });
    } catch (int value) {
        preserved = value == 29;
    }
    check(preserved && !state.active, "Business failure survives activation and restores state");
    factory.reused = scope;
    check(!start_sql_statement(wake, memory, "sqlite", DataServiceOperation::Query) && scope->get(),
          "A claimed box cannot be stolen or destroyed by another statement");
    factory.reused = nullptr;
    discard_sql_statement(scope);
    auto drops = state.drops;
    factory.output_memory = other_user_context->memory_resource();
    check(!start_sql_statement(wake, memory, "sqlite", DataServiceOperation::Query) &&
              state.drops == drops + 1,
          "A fresh foreign-Context box is destroyed before rejecting it");
    check(state.finishes == 5 && state.drops == 7,
          "Fault paths must neither leak scopes nor manufacture completion");
}

struct SdkState {
    Memory memory;
    Vector<RuntimeOperation> operations;
    unsigned successes = 0, failures = 0, drops = 0;
    sqlite3* connection = nullptr;

    explicit SdkState(Memory memory) : memory(memory), operations(memory) {}
};

struct SdkScope final : RuntimeTelemetryScope {
    SdkState& state;
    unsigned id;

    explicit SdkScope(SdkState& state) : state(state), id(state.operations.size()) {}

    ~SdkScope() override {
        ++state.drops;
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        char digits[32];
        auto [end, error] = std::to_chars(digits, digits + sizeof(digits), id);
        check(error == std::errc{}, "Physical identity conversion");
        return std::make_obj_using_allocator<SqlExecutionCorrelation>(
            Allocator(memory), "physical-trace", std::string_view(digits, end));
    }

    void with_context(FunctionRef<void()> callback) const override {
        callback();
    }

    void check_native_cleanup() const {
        for (auto* statement = sqlite3_next_stmt(state.connection, nullptr); statement;
             statement = sqlite3_next_stmt(state.connection, statement)) {
            check(!sqlite3_stmt_busy(statement), "Native cursor closes before SDK completion");
        }
    }

    void success(const RuntimeAttributes&) override {
        check_native_cleanup();
        ++state.successes;
    }

    void failure(std::string_view) override {
        check_native_cleanup();
        ++state.failures;
    }
};

struct Sdk final : RuntimeTelemetry {
    SdkState& state;

    explicit Sdk(SdkState& state) : state(state) {}

    Memory memory_resource() const noexcept override {
        return state.memory;
    }

    bool records_sql_diagnostics() const override {
        return true;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& operation) const override {
        state.operations.emplace_back(operation);
        return detail::async_arena(memory).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<SdkScope>, state);
    }
};

struct Schema final : SchemaProvider {
    const EntityDescriptor& entity;

    explicit Schema(const EntityDescriptor& entity) : entity(entity) {}

    const EntityDescriptor* get_entity(std::string_view name) const override {
        return name == entity.name ? &entity : nullptr;
    }
};

QueryRequest request(Memory memory, bool capture = true) {
    SelectQuery query(std::allocator_arg, Allocator(memory), "StatementProbe");
    query.comment("Read physical statement fixtures").purpose("Verify scoped SQL diagnostics");
    return std::move(QueryRequest::from_query(memory, query, false, capture)).value();
}

void sqlite_statements() {
    GlobalContext global;
    SdkState state(global.memory_resource());
    auto& connection = global.make_resource<SqliteConnection>();
    state.connection = connection.native_handle();
    check(sqlite3_exec(state.connection,
                       "CREATE TABLE statement_probe(id INTEGER PRIMARY KEY, name TEXT);"
                       "INSERT INTO statement_probe VALUES(1,'first'),(2,'second')",
                       nullptr,
                       nullptr,
                       nullptr) == SQLITE_OK,
          "Actual SQLite fixture setup");
    auto& transport = global.make_resource<SqliteMutationExecutor>(connection);
    auto& dialect = global.make_resource<SqliteDialect>();
    auto& entity = global.make<EntityDescriptor>("StatementProbe");
    entity.table("statement_probe");
    entity.property("id", DataType::I64).id();
    entity.property("name", DataType::Text);
    auto& schema = global.make_resource<Schema>(entity);
    auto& cache = global.make<SqlExecutorState>();
    auto& executor =
        global.make<SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>>(
            dialect, transport, schema, cache);
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& sdk = global.make_resource<Sdk>(state);
    user_context->set_runtime_telemetry(global, sdk);
    auto* factory = user_context->sql_statement_factory();
    check(factory != nullptr, "Captured SQL can obtain an injected SDK factory");
    WakeSignal wake;
    auto execute = [&](auto& operation) -> const auto& {
        WakeSignal::Forward forwarding;
        forwarding.attach(operation.wake_signal(), wake);
        SqlStatementTelemetryActivation active(wake, *factory);
        auto* result = operation.poll();
        check(result != nullptr, "Fixture SQL should complete in one poll");
        return *result;
    };
    const auto& first = execute(executor.query(memory, request(memory)));
    check(first && first.value().rows.size() == 2 && first.value().metadata.sql_log.telemetry,
          "Actual query results retain their physical statement metadata");
    const auto& first_id = first.value().metadata.sql_log.telemetry->correlation->span_id;
    const auto& second = execute(executor.query(memory, request(memory)));
    check(second && second.value().metadata.sql_log.telemetry->correlation->span_id != first_id,
          "A cached SQL template must receive a fresh physical identity");
    auto before = state.operations.size();
    check(bool(execute(executor.query(memory, request(memory, false)))) &&
              state.operations.size() == before,
          "No-metadata SQL must not start physical telemetry");
    auto insert = [&](std::int64_t id) {
        InsertCommand command(std::allocator_arg, Allocator(memory), "StatementProbe");
        command.value("id", id).value("name", "write fixture");
        return MutationRequest(std::allocator_arg,
                               Allocator(memory),
                               std::move(command),
                               "Insert a physical statement fixture");
    };
    const auto& unobserved_write = execute(executor.mutate(memory, insert(3)));
    check(unobserved_write && !unobserved_write.value().metadata.sql_log.telemetry &&
              state.operations.size() == before,
          "A write without an observer retains the source's physical-capture opt-out");
    unsigned write_deliveries = 0;
    auto write_observer =
        ExecutionObserver(std::allocator_arg, Allocator(memory), [&](ExecutionMetadata) {
            ++write_deliveries;
        });
    const auto& written = execute(executor.mutate_observed(memory, insert(4), write_observer));
    check(written && written.value().affected_rows == 1 &&
              written.value().metadata.sql_log.telemetry && write_deliveries == 0,
          "Actual writes retain physical statement correlation");
    UpdateCommand update(std::allocator_arg, Allocator(memory), "StatementProbe", std::int64_t(1));
    update.value("name", "readback fixture");
    MutationRequest update_request(std::allocator_arg,
                                   Allocator(memory),
                                   std::move(update),
                                   "Update and verify a physical statement fixture");
    GuardedMutationRequest guarded(std::allocator_arg,
                                   Allocator(memory),
                                   update_request,
                                   Expr::eq(memory, "id", std::int64_t(1)));
    const auto& updated =
        execute(executor.mutate_guarded_observed(memory, std::move(guarded), write_observer));
    check(updated && updated.value().persisted_snapshot &&
              updated.value().metadata.statements.size() == 2 && write_deliveries == 0,
          "Readback returns its authoritative row and physical write/read diagnostics");
    const auto& statements = updated.value().metadata.statements;
    check(statements[0].sql_log.telemetry && statements[1].sql_log.telemetry &&
              statements[0].sql_log.telemetry->correlation->span_id !=
                  statements[1].sql_log.telemetry->correlation->span_id,
          "A mutation's write and SELECT keep distinct physical identities");
    unsigned observed = 0;
    auto observer =
        ExecutionObserver(std::allocator_arg, Allocator(memory), [&](ExecutionMetadata metadata) {
            check(state.successes + state.failures == state.operations.size(),
                  "The SDK finishes before terminal observer delivery");
            check(metadata.sql_log.telemetry && metadata.sql_log.telemetry->correlation,
                  "The cursor observer receives physical correlation");
            ++observed;
        });
    {
        SqlStatementTelemetryActivation active(wake, *factory);
        auto& stream = executor.query_stream_in_context(wake, memory, request(memory), 1, observer);
        std::size_t rows = 0;
        while (auto* item = stream.wait_next()) {
            check(bool(*item), "Actual SQLite stream chunk");
            rows += item->value().rows.size();
        }
        check(rows == 4 && observed == 1, "The cursor reports delivered rows once");
    }
    {
        SqlStatementTelemetryActivation active(wake, *factory);
        auto& stream = executor.query_stream_in_context(wake, memory, request(memory), 1, observer);
        check(stream.wait_next() != nullptr, "A partial cursor delivers its first chunk");
        stream.cancel();
        check(observed == 2 && state.failures == 1,
              "Cancelling a partial cursor completes its physical scope once");
    }
    check(state.operations.size() == 7 && state.successes == 6 && state.drops == 7,
          "Physical statements do not create duplicate local-operation scopes");
    for (const auto& operation : state.operations) {
        check(operation.name == "sqlite.statement", "Physical SDK operation identity");
    }
}
}

int main() {
    try {
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        poll_bindings();
        adapter_failures();
        sqlite_statements();
        std::pmr::set_default_resource(previous);
        std::cout << "Poll bindings, adapter failures and actual SQLite telemetry passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
