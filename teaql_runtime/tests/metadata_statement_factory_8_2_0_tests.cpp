#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/provider_sqlite/dialect.hpp>
#include <teaql/sql/executor.hpp>
#include <sqlite3.h>
#include <iostream>

using namespace teaql;

namespace {
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

struct State {
    Memory memory;
    Vector<String> calls, identities, logged_identities;
    Vector<const SqlStatementTelemetry*> poll_factories;
    unsigned constructed = 0, polls = 0, cancelled = 0, finished = 0;
    unsigned starts = 0, stops = 0, records = 0;
    bool pending = true, failure = false, panic = false, observer = false;
    WakeSignal* record_wake = nullptr;
    const SqlStatementTelemetry* expected_record_factory = nullptr;

    explicit State(Memory memory)
        : memory(memory), calls(memory), identities(memory), logged_identities(memory),
          poll_factories(memory) {}
};

struct StatementScope final : SqlStatementTelemetryScope {
    State& state;
    std::string_view identity;

    StatementScope(State& state, std::string_view identity) : state(state), identity(identity) {}

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        return std::make_obj_using_allocator<SqlExecutionCorrelation>(
            Allocator(memory), identity, identity);
    }

    void with_context(FunctionRef<void()> callback) const override {
        callback();
    }

    void finish(SqlExecutionOutcome) override {
        ++state.stops;
    }
};

struct Factory final : SqlStatementTelemetry {
    using allocator_type = Allocator;
    Memory memory;
    State& state;
    String identity;

    Factory(std::allocator_arg_t, Allocator allocator, State& state, std::string_view identity)
        : memory(allocator.resource()), state(state), identity(identity, memory) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    ContextBox<SqlStatementTelemetryScope>&
    start(Memory destination, std::string_view, DataServiceOperation) const override {
        ++state.starts;
        state.identities.emplace_back(identity);
        return detail::async_arena(destination)
            .make<ContextBox<SqlStatementTelemetryScope>>(
                std::in_place_type<StatementScope>, state, std::string_view(identity));
    }
};

struct Store final : MetadataStore {
    using allocator_type = Allocator;
    Memory memory;
    State& state;
    const SqlStatementTelemetry* selected = nullptr;
    const EntityDescriptor* descriptor = nullptr;
    mutable unsigned selections = 0;
    bool observer_enabled = false, throw_selection = false;

    Store(std::allocator_arg_t, Allocator allocator, State& state)
        : memory(allocator.resource()), state(state) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    const EntityDescriptor* entity(std::string_view name) const override {
        return descriptor && descriptor->name == name ? descriptor : nullptr;
    }

    Vector<const EntityDescriptor*> all_entities(Memory destination) const override {
        Vector<const EntityDescriptor*> result(destination);
        if (descriptor) {
            result.push_back(descriptor);
        }
        return result;
    }

    const SqlStatementTelemetry* sql_statement_telemetry() const override {
        ++selections;
        state.calls.emplace_back("factory");
        if (throw_selection) {
            throw std::runtime_error("factory selection failure");
        }
        return selected;
    }

    std::optional<ExecutionObserver>
    mutation_diagnostic_observer(Memory destination) const override {
        state.calls.emplace_back("observer");
        return observer_enabled ? MetadataStore::mutation_diagnostic_observer(destination)
                                : std::optional<ExecutionObserver>{};
    }

    void record_metadata_log(const ExecutionMetadata& metadata) const override {
        ++state.records;
        if (state.record_wake) {
            check(state.record_wake->poll_context().find<SqlStatementTelemetry>(memory) ==
                      state.expected_record_factory,
                  "The metadata factory is restored before result logging");
        }
        if (metadata.sql_log.telemetry && metadata.sql_log.telemetry->correlation) {
            state.logged_identities.emplace_back(metadata.sql_log.telemetry->correlation->span_id);
        }
    }
};

struct SdkScope final : RuntimeTelemetryScope {
    void success(const RuntimeAttributes&) override {}

    void failure(std::string_view) override {}
};

struct Sdk final : RuntimeTelemetry {
    Memory memory;
    bool diagnostics = false, noop = false, throw_diagnostics = false;

    explicit Sdk(Memory memory) : memory(memory) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    bool records_sql_diagnostics() const override {
        if (throw_diagnostics) {
            throw 97;
        }
        return diagnostics;
    }

    bool is_noop() const override {
        return noop;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory destination,
                                             const RuntimeOperation&) const override {
        return detail::async_arena(destination)
            .make<ContextBox<RuntimeTelemetryScope>>(std::in_place_type<SdkScope>);
    }
};

using MutationOutput = Result<MutationResult, unsigned>;

struct MutationWork {
    using allocator_type = Allocator;
    Memory memory;
    State& state;
    bool stopped = false;

    MutationWork(std::allocator_arg_t, Allocator allocator, State& state)
        : memory(allocator.resource()), state(state) {}

    std::optional<MutationOutput> poll(WakeSignal& wake) {
        ++state.polls;
        state.calls.emplace_back("poll");
        state.poll_factories.push_back(wake.poll_context().find<SqlStatementTelemetry>(memory));
        if (state.pending) {
            return {};
        }
        if (state.panic) {
            throw 73;
        }
        auto* scope = start_sql_statement(wake, memory, "fixture", DataServiceOperation::Insert);
        finish_sql_statement(
            scope, state.failure ? SqlExecutionOutcome::Failure : SqlExecutionOutcome::Success);
        if (state.failure) {
            return MutationOutput::err(memory, 71);
        }
        ExecutionMetadata metadata(
            std::allocator_arg, Allocator(memory), DataServiceOperation::Insert);
        return MutationOutput::ok(
            memory, MutationResult(std::allocator_arg, Allocator(memory), 1, std::move(metadata)));
    }

    void finish_and_wait() noexcept {
        if (!std::exchange(stopped, true)) {
            ++state.finished;
        }
    }

    void cancel_and_wait() noexcept {
        if (!std::exchange(stopped, true)) {
            ++state.cancelled;
        }
    }
};

struct QueryWork {
    using allocator_type = Allocator;
    Memory memory;
    State& state;

    QueryWork(std::allocator_arg_t, Allocator allocator, State& state)
        : memory(allocator.resource()), state(state) {}

    std::optional<Result<QueryResult, unsigned>> poll(WakeSignal& wake) {
        state.poll_factories.push_back(wake.poll_context().find<SqlStatementTelemetry>(memory));
        return Result<QueryResult, unsigned>::ok(
            memory,
            QueryResult(std::allocator_arg,
                        Allocator(memory),
                        ExecutionMetadata::unrecorded_query(memory, 0)));
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

struct Executor final : QueryExecutor<unsigned>, MutationExecutor<unsigned> {
    State& state;

    explicit Executor(State& state) : state(state) {}

    DataServiceCapabilities capabilities() const override {
        return {};
    }

    DataServiceOperationResult<QueryResult, unsigned>& query(Memory memory, QueryRequest) override {
        return make_operation<Result<QueryResult, unsigned>, QueryWork>(memory, state);
    }

    DataServiceOperationResult<MutationResult, unsigned>& mutate(Memory memory,
                                                                 MutationRequest request) override {
        return mutate_observed(memory, std::move(request), {});
    }

    DataServiceOperationResult<MutationResult, unsigned>& mutate_observed(
        Memory memory, MutationRequest, std::optional<ExecutionObserver> observer) override {
        state.calls.emplace_back("construct");
        ++state.constructed;
        state.observer = observer.has_value();
        return make_operation<MutationOutput, MutationWork>(memory, state);
    }
};

struct Fixture {
    GlobalContext global;
    State state{global.memory_resource()};
    std::unique_ptr<UserContext> user_context = global.make_user_context();
    Store& store = user_context->make<Store>(state);
    Executor& executor = user_context->make_resource<Executor>(state);
    Factory& alpha = global.make<Factory>(state, "alpha");
    Factory& beta = user_context->make<Factory>(state, "beta");
    detail::RuntimeDataService<Store, Executor>& service;

    Fixture()
        : service(user_context->make<detail::RuntimeDataService<Store, Executor>>(
              store,
              ResourceBorrow<Executor>(std::allocator_arg,
                                       Allocator(user_context->memory_resource()),
                                       executor,
                                       detail::resource_arena(user_context->memory_resource())))) {
        service.with_mutation_intent(MutationIntent::create(user_context->memory_resource(),
                                                            "Verify metadata factory delegation")
                                         .value());
        store.selected = &alpha;
    }

    InsertCommand command() {
        InsertCommand result(
            std::allocator_arg, Allocator(user_context->memory_resource()), "Probe");
        result.value("id", std::uint64_t{1});
        return result;
    }
};

void metadata() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& store = user_context->make<detail::UserContextMetadata>(*user_context);
    auto& sdk = global.make_resource<Sdk>(global.memory_resource());
    user_context->set_runtime_telemetry(global, sdk);
    for (bool noop : {false, true}) {
        for (bool diagnostics : {false, true}) {
            for (bool select : {false, true}) {
                for (bool mutation : {false, true}) {
                    sdk.noop = noop;
                    sdk.diagnostics = diagnostics;
                    user_context->set_sql_log_options({.select = select, .mutation = mutation});
                    check(store.capture_query_debug() == (select || diagnostics) &&
                              store.capture_execution_metadata() == (select || diagnostics),
                          "Metadata reads current select and SDK diagnostic flags");
                    check(store.query_diagnostic_observer(memory).has_value() ==
                                  (select || diagnostics) &&
                              store.mutation_diagnostic_observer(memory).has_value() ==
                                  (mutation || diagnostics),
                          "Observer presence uses independent current query/mutation gates");
                    check(
                        bool(store.sql_statement_telemetry()) == diagnostics,
                        "Factory capability follows SQL diagnostics independently of noop and log flags");
                }
            }
        }
    }
    auto& defaults = user_context->make<InMemoryMetadataStore>();
    sdk.throw_diagnostics = true;
    user_context->set_sql_log_options({.select = false, .mutation = false});
    check(!store.capture_execution_metadata() && !store.capture_query_debug() &&
              !store.sql_statement_telemetry() && !store.query_diagnostic_observer(memory) &&
              !store.mutation_diagnostic_observer(memory),
          "An SDK diagnostics callback failure behaves as an unavailable optional capability");
    check(!defaults.sql_statement_telemetry(),
          "Ordinary metadata stores retain the default absence");
    auto borrowed = user_context->make_ref<detail::UserContextMetadata>(*user_context);
    user_context->close();
    bool rejected = false;
    try {
        (void)user_context->get(borrowed);
    } catch (const ReferenceError&) {
        rejected = true;
    }
    check(rejected, "A metadata view does not extend Context lifetime");
}

void mutation() {
    Fixture fixture;
    auto& work = fixture.service.insert(fixture.command());
    fixture.state.record_wake = &work.wake_signal();
    check(fixture.store.selections == 0 && fixture.state.constructed == 0,
          "The generic mutation is lazy until first poll");
    check(!work.poll(), "A provider can suspend");
    fixture.store.selected = &fixture.beta;
    check(!work.poll(), "The same operation can suspend again");
    fixture.state.pending = false;
    check(work.wait() && work.wait().value() == 1, "The provider result is retained");
    check(fixture.store.selections == 1 && fixture.state.poll_factories.size() == 3,
          "One physical command selects its factory once");
    for (auto* factory : fixture.state.poll_factories) {
        check(factory == &fixture.alpha, "Pending resumes retain the first-poll selection");
    }
    check(fixture.state.calls[0] == "observer" && fixture.state.calls[1] == "construct" &&
              fixture.state.calls[2] == "factory",
          "The factory is selected after provider operation construction");
    check(fixture.state.records == 1 &&
              !work.wake_signal().poll_context().find<SqlStatementTelemetry>(
                  fixture.user_context->memory_resource()),
          "Factory activation is restored after completion");

    Fixture ambient;
    ambient.store.selected = nullptr;
    ambient.state.pending = false;
    auto& inherited = ambient.service.insert(ambient.command());
    ambient.state.record_wake = &inherited.wake_signal();
    ambient.state.expected_record_factory = &ambient.beta;
    {
        SqlStatementTelemetryActivation active(inherited.wake_signal(), ambient.beta);
        check(bool(inherited.wait()), "Absent metadata factory preserves ambient execution");
    }
    check(ambient.state.poll_factories[0] == &ambient.beta,
          "Default absence does not mask an ambient factory");

    Fixture deferred;
    auto& deferred_work = deferred.service.insert(deferred.command());
    deferred.store.selected = &deferred.beta;
    deferred.state.pending = false;
    check(deferred_work.wait() && deferred.state.poll_factories.size() == 1 &&
              deferred.state.poll_factories[0] == &deferred.beta,
          "A factory change before the first poll takes effect without reconstructing the request");

    Fixture query;
    SelectQuery select(
        std::allocator_arg, Allocator(query.user_context->memory_resource()), "Probe");
    select.comment("Inspect base query boundary")
        .purpose("Retain the source factory selection boundary");
    check(bool(query.service.fetch_smart_list(select).wait()) && query.store.selections == 0 &&
              query.state.poll_factories.size() == 1 && !query.state.poll_factories[0],
          "Generic base queries do not select a metadata mutation factory");
}

void batch() {
    Fixture fixture;
    auto memory = fixture.user_context->memory_resource();
    BatchInsertCommand command(std::allocator_arg, Allocator(memory), "Probe");
    for (std::uint64_t id : {1, 2}) {
        command.batch_values.emplace_back().fields.emplace(String("id", memory), Value(memory, id));
    }
    auto& work = fixture.service.batch_insert(command);
    fixture.state.record_wake = &work.wake_signal();
    check(!work.poll(), "The first batch command can remain Pending");
    fixture.store.selected = &fixture.beta;
    fixture.state.pending = false;
    check(work.wait() && work.wait().value() == 2 && fixture.store.selections == 2,
          "Every physical batch command selects its own factory");
    check(fixture.state.poll_factories.size() == 3 &&
              fixture.state.poll_factories[0] == &fixture.alpha &&
              fixture.state.poll_factories[1] == &fixture.alpha &&
              fixture.state.poll_factories[2] == &fixture.beta,
          "A changed factory takes effect for the next command, not a suspended command");
}

void lifecycle() {
    {
        Fixture fixture;
        fixture.store.throw_selection = true;
        auto& work = fixture.service.insert(fixture.command());
        bool original = false;
        try {
            work.poll();
        } catch (const std::runtime_error& error) {
            original = std::string_view(error.what()) == "factory selection failure";
        }
        check(
            original && fixture.state.constructed == 1 && fixture.state.cancelled == 1 &&
                fixture.state.polls == 0,
            "A metadata callback exception preserves its identity and stops unpolled provider work");
    }
    for (bool panic : {false, true}) {
        Fixture fixture;
        fixture.state.pending = false;
        fixture.state.failure = !panic;
        fixture.state.panic = panic;
        auto& work = fixture.service.insert(fixture.command());
        if (panic) {
            bool original = false;
            try {
                work.poll();
            } catch (int value) {
                original = value == 73;
            }
            check(original && fixture.state.cancelled == 1,
                  "A provider panic retains its identity and cleanup");
        } else {
            auto& result = work.wait();
            check(!result && result.error().executor_error() == 71,
                  "The original typed provider error survives factory activation");
        }
        check(!work.wake_signal().poll_context().find<SqlStatementTelemetry>(
                  fixture.user_context->memory_resource()),
              "Failure restores the activation stack");
    }
    {
        Fixture fixture;
        auto& work = fixture.service.insert(fixture.command());
        work.cancel();
        check(!fixture.state.constructed && !fixture.store.selections,
              "Unpolled cancellation performs no provider or factory work");
    }
    {
        Fixture fixture;
        auto& work = fixture.service.insert(fixture.command());
        check(!work.poll(), "Context close has pending native work");
        fixture.user_context->close();
        check(fixture.state.cancelled == 1, "Context close cancels pending provider work once");
    }
    {
        Fixture fixture;
        auto other_user_context = fixture.global.make_user_context();
        auto& foreign = other_user_context->make<Factory>(fixture.state, "foreign");
        fixture.store.selected = &foreign;
        auto& work = fixture.service.insert(fixture.command());
        bool rejected = false;
        try {
            work.poll();
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        check(rejected && fixture.state.constructed == 1 && fixture.state.cancelled == 1 &&
                  fixture.state.polls == 0,
              "A sibling factory is rejected and unpolled work is stopped");
    }
    {
        Fixture fixture;
        auto memory = fixture.user_context->memory_resource();
        detail::RuntimeDataService<Store, Executor> service(
            std::allocator_arg,
            Allocator(memory),
            fixture.store,
            ResourceBorrow<Executor>(std::allocator_arg,
                                     Allocator(memory),
                                     fixture.executor,
                                     detail::resource_arena(memory)));
        check(!service.insert(fixture.command()).wait() && fixture.state.constructed == 0 &&
                  fixture.store.selections == 0 && fixture.state.calls.empty(),
              "Missing intent fails before observer, provider or factory callbacks");
    }
}

struct Schema final : SchemaProvider {
    const EntityDescriptor& descriptor;

    explicit Schema(const EntityDescriptor& descriptor) : descriptor(descriptor) {}

    const EntityDescriptor* get_entity(std::string_view name) const override {
        return descriptor.name == name ? &descriptor : nullptr;
    }
};

void sqlite() {
    GlobalContext global;
    State state(global.memory_resource());
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& connection = global.make_resource<SqliteConnection>();
    check(sqlite3_exec(connection.native_handle(),
                       "CREATE TABLE probe(id INTEGER PRIMARY KEY)",
                       nullptr,
                       nullptr,
                       nullptr) == SQLITE_OK,
          "Initialize actual SQLite storage");
    auto& transport = global.make_resource<SqliteMutationExecutor>(connection);
    auto& dialect = global.make_resource<SqliteDialect>();
    auto& entity = global.make<EntityDescriptor>("Probe");
    entity.table("probe").property("id", DataType::I64).id();
    auto& schema = global.make_resource<Schema>(entity);
    auto& cache = global.make<SqlExecutorState>();
    using SqlExecutor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;
    auto& executor = global.make<SqlExecutor>(dialect, transport, schema, cache);
    auto& factory = global.make<Factory>(state, "sqlite-custom");
    auto& store = user_context->make<Store>(state);
    store.selected = &factory;
    store.descriptor = &entity;
    store.observer_enabled = true;
    auto& service = user_context->make<detail::RuntimeDataService<Store, SqlExecutor>>(
        store,
        ResourceBorrow<SqlExecutor>(std::allocator_arg,
                                    Allocator(memory),
                                    executor,
                                    detail::resource_arena(global.memory_resource())));
    service.with_mutation_intent(
        MutationIntent::create(memory, "Insert with a custom metadata factory").value());
    InsertCommand command(std::allocator_arg, Allocator(memory), "Probe");
    command.value("id", std::int64_t{9});
    auto& mutation = service.insert(command);
    state.record_wake = &mutation.wake_signal();
    check(
        mutation.wait() && mutation.wait().value() == 1 && state.starts == 1 && state.stops == 1 &&
            state.logged_identities.size() == 1 && state.logged_identities[0] == "sqlite-custom",
        "A custom MetadataStore supplies physical SQLite mutation correlation without a UserContext SDK");
    state.record_wake = nullptr;
    SelectQuery query(std::allocator_arg, Allocator(memory), "Probe");
    query.comment("Read the inserted row")
        .purpose("Verify persistence and the independent query boundary");
    auto& rows = service.fetch_smart_list(query).wait();
    check(rows && rows.value().len() == 1 && state.starts == 1 && store.selections == 1,
          "The actual write persists and a base query does not invent a mutation factory scope");
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "Select one metadata factory contract");
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        std::string_view mode(argv[1]);
        if (mode == "metadata") {
            metadata();
        } else if (mode == "mutation") {
            mutation();
        } else if (mode == "batch") {
            batch();
        } else if (mode == "lifecycle") {
            lifecycle();
        } else if (mode == "sqlite") {
            sqlite();
        } else {
            throw std::invalid_argument("Unknown metadata factory contract");
        }
        std::pmr::set_default_resource(previous);
        std::cout << "Metadata statement factory passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
