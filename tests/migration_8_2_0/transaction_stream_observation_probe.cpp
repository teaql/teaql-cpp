#include <teaql/runtime/context.hpp>
#include <teaql/sql/executor.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <iostream>

using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view name) {
    return std::get<Json::Object>(value.data).find(name)->second;
}

bool flag(const Json& value, std::string_view name) {
    return std::get<bool>(field(value, name).data);
}

std::string_view text(const Json& value, std::string_view name) {
    return detail::model_string(field(value, name), name);
}

std::size_t number(const Json& value, std::string_view name) {
    return std::visit(
        [](const auto& item) -> std::size_t {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::integral<T> && !std::same_as<T, bool>) {
                return std::size_t(item);
            } else {
                throw std::invalid_argument("Expected an unsigned fixture number");
            }
        },
        field(value, name).data);
}

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

struct State {
    Memory memory;
    std::size_t rows = 0, provider_calls = 0, native_polls = 0, scope_starts = 0, scope_drops = 0;
    std::string_view outcome = "success", fault = "none";
    bool native_closed = false, active = false, release_before_finish = true,
         release_before_sink = true;
    Vector<bool> native_active;
    Vector<String> scope_finishes;
    Json::Array observations;

    explicit State(Memory memory)
        : memory(memory), native_active(memory), scope_finishes(memory), observations(memory) {}
};

struct Scope final : SqlStatementTelemetryScope {
    State& state;

    explicit Scope(State& state) : state(state) {}

    ~Scope() override {
        ++state.scope_drops;
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        return std::make_obj_using_allocator<SqlExecutionCorrelation>(
            Allocator(memory), "buffer_trace", "buffer_span");
    }

    void with_context(FunctionRef<void()> callback) const override {
        struct Restore {
            bool& active;
            bool old;

            ~Restore() {
                active = old;
            }
        } restore{state.active, state.active};

        state.active = true;
        callback();
    }

    void finish(SqlExecutionOutcome outcome) override {
        state.release_before_finish &= state.native_polls == 0 || state.native_closed;
        state.scope_finishes.emplace_back(as_str(outcome));
        if (state.fault == "finish") {
            throw std::runtime_error("Controlled statement finish fault");
        }
    }
};

struct Factory final : SqlStatementTelemetry {
    Memory memory;
    State& state;

    Factory(Memory memory, State& state) : memory(memory), state(state) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    ContextBox<SqlStatementTelemetryScope>&
    start(Memory destination, std::string_view, DataServiceOperation) const override {
        ++state.scope_starts;
        if (state.fault == "start") {
            throw std::runtime_error("Controlled statement start fault");
        }
        return detail::async_arena(destination)
            .make<ContextBox<SqlStatementTelemetryScope>>(std::in_place_type<Scope>, state);
    }
};

struct NativeWork {
    using allocator_type = Allocator;
    Memory memory;
    State& state;
    bool stopped = false;

    NativeWork(std::allocator_arg_t, Allocator allocator, State& state)
        : memory(allocator.resource()), state(state) {}

    std::optional<Result<Vector<CompactRow>, String>> poll(WakeSignal&) {
        ++state.native_polls;
        state.native_active.push_back(state.active);
        if (state.outcome == "pending") {
            return {};
        }
        if (state.outcome == "error") {
            return Result<Vector<CompactRow>, String>::err(memory,
                                                           String("NATIVE_FAILURE", memory));
        }
        Vector<CompactRow> rows(memory);
        for (std::size_t id = 1; id <= state.rows; ++id) {
            rows.emplace_back().insert("id", Value(memory, std::int64_t(id)));
        }
        return Result<Vector<CompactRow>, String>::ok(memory, std::move(rows));
    }

    void stop() noexcept {
        if (!std::exchange(stopped, true)) {
            state.native_closed = true;
        }
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }
};

struct Terminal {
    using allocator_type = Allocator;
    Memory memory;

    Terminal(std::allocator_arg_t, Allocator allocator) : memory(allocator.resource()) {}

    std::optional<Result<std::monostate, String>> poll(WakeSignal&) {
        return Result<std::monostate, String>::ok(memory, std::monostate{});
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

struct NativeTransaction final : SqlTransportTransaction<String> {
    State& state;

    NativeTransaction(Memory memory, State& state)
        : SqlTransportTransaction<String>(memory), state(state) {}

protected:
    DataServiceOperationResult<Rows, String>&
    fetch_all_compact_sql_transaction(Memory memory, const CompiledQuery&) override {
        ++state.provider_calls;
        return make_operation<Result<Rows, String>, NativeWork>(memory, state);
    }

    DataServiceOperationResult<std::uint64_t, String>&
    execute_sql_transaction(Memory, const CompiledQuery&) override {
        throw std::logic_error("Unexpected mutation");
    }

    DataServiceOperationResult<std::monostate, String>&
    commit_sql_transaction(Memory memory) override {
        return make_operation<Result<std::monostate, String>, Terminal>(memory);
    }

    DataServiceOperationResult<std::monostate, String>&
    rollback_sql_transaction(Memory memory) override {
        return make_operation<Result<std::monostate, String>, Terminal>(memory);
    }

    void cancel_sql_transaction() noexcept override {}
};

struct Dialect final : SqlDialect {
    DatabaseKind kind() const override {
        return DatabaseKind::Sqlite;
    }

    String quote_ident(Memory memory, std::string_view name) const override {
        return String(name, memory);
    }

    String placeholder(Memory memory, std::size_t) const override {
        return String("?", memory);
    }
};

struct Schema final : SchemaProvider {
    const EntityDescriptor& descriptor;

    explicit Schema(const EntityDescriptor& descriptor) : descriptor(descriptor) {}

    const EntityDescriptor* get_entity(std::string_view name) const override {
        return descriptor.name == name ? &descriptor : nullptr;
    }
};

struct Fixture {
    GlobalContext global;
    State state{global.memory_resource()};
    std::unique_ptr<UserContext> user_context = global.make_user_context();
    Dialect& dialect = global.make_resource<Dialect>();
    EntityDescriptor& entity = global.make<EntityDescriptor>("Probe");
    Schema& schema = global.make_resource<Schema>(entity);
    SqlExecutorState& cache = global.make<SqlExecutorState>();
    NativeTransaction& native =
        user_context->make_resource<NativeTransaction>(user_context->memory_resource(), state);
    SqlDataServiceTransaction<String>& transaction =
        user_context->make<SqlDataServiceTransaction<String>>(dialect, native, schema, cache);
    Factory& factory = global.make_resource<Factory>(global.memory_resource(), state);

    Fixture() {
        entity.table("probe").property("id", DataType::I64).id();
    }

    QueryRequest request(bool capture, bool known = true) {
        auto memory = user_context->memory_resource();
        SelectQuery query(std::allocator_arg, Allocator(memory), known ? "Probe" : "Missing");
        query.project("id")
            .comment("Read buffered transaction rows")
            .purpose("Observe delivered rows and resource release");
        return QueryRequest(std::allocator_arg, Allocator(memory), query, false, capture);
    }

    ExecutionObserver observer() {
        return ExecutionObserver(
            std::allocator_arg,
            Allocator(user_context->memory_resource()),
            [this](ExecutionMetadata value) {
                state.release_before_sink &= state.native_polls == 0 || state.native_closed;
                Json::Object observation(std::less<>{}, state.memory);
                observation.emplace(String("count", state.memory),
                                    value.result_count ? Json(state.memory, *value.result_count)
                                                       : Json(state.memory));
                observation.emplace(
                    String("outcome", state.memory),
                    value.sql_log.execution_outcome
                        ? Json(state.memory, as_str(*value.sql_log.execution_outcome))
                        : Json(state.memory));
                auto* telemetry = value.sql_log.telemetry.get();
                bool correlated = telemetry && telemetry->correlation &&
                                  telemetry->correlation->trace_id == "buffer_trace" &&
                                  telemetry->correlation->span_id == "buffer_span";
                observation.emplace(String("correlated", state.memory),
                                    Json(state.memory, correlated));
                state.observations.emplace_back(observation);
                if (state.fault == "sink") {
                    throw std::runtime_error("Controlled observer fault");
                }
            });
    }
};

using Error = SqlExecutorError<String>;

struct OpaqueCursor {
    using allocator_type = Allocator;
    Memory memory;
    bool yielded = false;

    OpaqueCursor(std::allocator_arg_t, Allocator allocator) : memory(allocator.resource()) {}

    std::optional<std::optional<Result<StreamChunk, Error>>> poll_next(WakeSignal&) {
        if (std::exchange(yielded, true)) {
            return std::optional<Result<StreamChunk, Error>>{};
        }
        StreamChunk chunk(std::allocator_arg, Allocator(memory), 0, true);
        chunk.rows.emplace_back().insert("id", Value(memory, std::int64_t{7}));
        return std::optional<Result<StreamChunk, Error>>(
            Result<StreamChunk, Error>::ok(memory, std::move(chunk)));
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

struct LegacyExecutor final : StreamQueryExecutor<Error> {
    DataServiceCapabilities capabilities() const override {
        DataServiceCapabilities result;
        result.query = true;
        return result;
    }

    QueryStream<Error>& query_stream(Memory memory, QueryRequest, std::size_t) override {
        return make_stream<Result<StreamChunk, Error>, OpaqueCursor>(memory);
    }
};

struct ForwardingExecutor final : StreamQueryExecutor<Error> {
    StreamQueryExecutor<Error>& delegate;

    explicit ForwardingExecutor(StreamQueryExecutor<Error>& delegate) : delegate(delegate) {}

    DataServiceCapabilities capabilities() const override {
        return delegate.capabilities();
    }

    QueryStream<Error>&
    query_stream(Memory memory, QueryRequest request, std::size_t size) override {
        return delegate.query_stream(memory, std::move(request), size);
    }

    QueryStream<Error>&
    query_stream_in_context(WakeSignal& wake,
                            Memory memory,
                            QueryRequest request,
                            std::size_t size,
                            std::optional<ExecutionObserver> observer) override {
        return delegate.query_stream_in_context(
            wake, memory, std::move(request), size, std::move(observer));
    }
};

QueryStream<Error>&
open_observed(Fixture& fixture, WakeSignal& root, StreamQueryExecutor<Error>& executor) {
    SqlStatementTelemetryActivation active(root, fixture.factory);
    return executor.query_stream_in_context(root,
                                            fixture.user_context->memory_resource(),
                                            fixture.request(true),
                                            2,
                                            fixture.observer());
}

auto poll_in_context(Fixture& fixture, WakeSignal& root, QueryStream<Error>& stream) {
    WakeSignal::Forward forwarding;
    forwarding.attach(stream.wake_signal(), root);
    SqlStatementTelemetryActivation active(root, fixture.factory);
    return stream.poll_next();
}

void check_cancelled_observation(Fixture& fixture, std::size_t count) {
    auto& state = fixture.state;
    check(state.observations.size() == 1, "Exactly one completion observer is required");
    const auto& observation = state.observations.front();
    check(number(observation, "count") == count && text(observation, "outcome") == "cancelled" &&
              flag(observation, "correlated"),
          "Cancelled diagnostics must retain delivered counts and physical correlation");
    check(state.scope_starts == 1 && state.scope_finishes.size() == 1 &&
              state.scope_finishes.front() == "cancelled" && state.scope_drops == 1,
          "Physical statement scope must finish and release once");
    check(state.release_before_finish && state.release_before_sink && !state.active,
          "Native work must stop before completion delivery and restore activation");
}

void check_legacy_extension() {
    Fixture fixture;
    auto& legacy = fixture.user_context->make_resource<LegacyExecutor>();
    WakeSignal root;
    auto& stream = open_observed(fixture, root, legacy);
    auto next = poll_in_context(fixture, root, stream);
    using Kind = StreamPoll<Result<StreamChunk, Error>>::Kind;
    check(next.kind == Kind::Item && bool(*next.item) && next.item->value().rows.size() == 1 &&
              next.item->value().rows.front().get("id")->try_i64() == 7,
          "Legacy streaming extension must preserve its business result");
    stream.cancel();
    check(fixture.state.scope_starts == 0 && fixture.state.observations.empty(),
          "Optional SPI defaults must not fabricate SQL observations for an opaque provider");
}

void check_forwarding_extension() {
    Fixture fixture;
    fixture.state.rows = 5;
    auto& extension = fixture.user_context->make_resource<ForwardingExecutor>(fixture.transaction);
    WakeSignal root;
    auto& stream = open_observed(fixture, root, extension);
    check(fixture.state.scope_starts == 1 && fixture.state.provider_calls == 0,
          "Contextual extension must forward statement capture without eager provider work");
    auto next = poll_in_context(fixture, root, stream);
    using Kind = StreamPoll<Result<StreamChunk, Error>>::Kind;
    check(next.kind == Kind::Item && bool(*next.item) && next.item->value().rows.size() == 2,
          "Forwarding extension must preserve normalized SQL chunks");
    stream.cancel();
    check_cancelled_observation(fixture, 2);
    check(fixture.state.native_polls == 1 && fixture.state.native_closed &&
              fixture.state.native_active.size() == 1 && fixture.state.native_active.front(),
          "Forwarded physical statement context must reach native polling");
}

void check_transaction_terminal(std::string_view mode, bool commit) {
    Fixture fixture;
    fixture.state.rows = 5;
    fixture.state.outcome = mode == "pending" ? "pending" : "success";
    WakeSignal root;
    auto& stream = open_observed(fixture, root, fixture.transaction);
    using Kind = StreamPoll<Result<StreamChunk, Error>>::Kind;
    if (mode != "unpolled") {
        for (unsigned step = 0; step < 8; ++step) {
            auto next = poll_in_context(fixture, root, stream);
            if (next.kind != Kind::Item || mode != "end") {
                break;
            }
            check(bool(*next.item), "Successful fixture stream must retain its typed rows");
        }
    }
    auto memory = fixture.user_context->memory_resource();
    if (mode != "end") {
        bool rejected = false;
        try {
            if (commit) {
                fixture.transaction.commit(memory);
            } else {
                fixture.transaction.rollback(memory);
            }
        } catch (const std::logic_error&) {
            rejected = true;
        }
        check(rejected && !fixture.transaction.consumed(),
              "A live stream borrow must reject terminal use without consuming the transaction");
        stream.cancel();
        check_cancelled_observation(fixture, mode == "partial" ? 2 : 0);
    }
    auto& terminal =
        commit ? fixture.transaction.commit(memory) : fixture.transaction.rollback(memory);
    auto* result = terminal.poll();
    check(result && bool(*result) && fixture.transaction.consumed(),
          "Released stream borrow must permit exactly one terminal transaction operation");
    bool rejected = false;
    try {
        fixture.transaction.query_stream(memory, fixture.request(false), 2);
    } catch (const std::logic_error&) {
        rejected = true;
    }
    check(rejected, "Consumed transaction must reject new stream work");
}

void check_context_close(bool polled) {
    Fixture fixture;
    fixture.state.outcome = "pending";
    WakeSignal root;
    auto& stream = open_observed(fixture, root, fixture.transaction);
    if (polled) {
        using Kind = StreamPoll<Result<StreamChunk, Error>>::Kind;
        check(poll_in_context(fixture, root, stream).kind == Kind::Pending,
              "Pending transaction fixture must not publish a result");
    }
    fixture.user_context->close();
    check_cancelled_observation(fixture, 0);
    check(fixture.state.native_polls == std::size_t(polled) &&
              fixture.state.native_closed == polled,
          "Context close must stop started native work before arena reclamation");
}

void check_extensions() {
    check_legacy_extension();
    check_forwarding_extension();
    for (auto mode : {"unpolled", "partial", "pending", "end"}) {
        for (bool commit : {false, true}) {
            check_transaction_terminal(mode, commit);
        }
    }
    check_context_close(false);
    check_context_close(true);
}

String observe(const Json& input, Memory output_memory) {
    Fixture fixture;
    auto& state = fixture.state;
    state.rows = number(input, "rows");
    state.outcome = text(input, "outcome");
    state.fault = text(input, "fault");
    auto memory = fixture.user_context->memory_resource();
    WakeSignal root;
    QueryStream<SqlExecutorError<String>>* stream;
    {
        std::optional<SqlStatementTelemetryActivation> active;
        if (flag(input, "factory")) {
            active.emplace(root, fixture.factory);
        }
        auto& api =
            static_cast<StreamQueryExecutor<SqlExecutorError<String>>&>(fixture.transaction);
        stream = &api.query_stream_in_context(
            root,
            memory,
            fixture.request(flag(input, "capture"), flag(input, "known")),
            number(input, "chunk"),
            flag(input, "observed") ? std::optional<ExecutionObserver>(fixture.observer())
                                    : std::optional<ExecutionObserver>{});
    }
    Json::Array chunks(state.memory), values(state.memory);
    std::size_t errors = 0;
    bool original_error = true, compile_error = false, pending = false;
    if (text(input, "consume") != "unpolled") {
        for (unsigned step = 0; step < 8; ++step) {
            auto next = [&] {
                WakeSignal::Forward forwarding;
                forwarding.attach(stream->wake_signal(), root);
                std::optional<SqlStatementTelemetryActivation> active;
                if (flag(input, "factory")) {
                    active.emplace(root, fixture.factory);
                }
                return stream->poll_next();
            }();
            using Kind = StreamPoll<Result<StreamChunk, SqlExecutorError<String>>>::Kind;
            if (next.kind == Kind::Pending) {
                pending = true;
                break;
            }
            if (next.kind == Kind::End) {
                break;
            }
            if (!*next.item) {
                ++errors;
                const auto& error = next.item->error();
                if (error.kind() == SqlExecutorError<String>::Kind::Transport) {
                    original_error &= error.transport_error() == "NATIVE_FAILURE";
                } else if (error.kind() == SqlExecutorError<String>::Kind::Compile) {
                    compile_error = true;
                } else {
                    original_error = false;
                }
                break;
            }
            chunks.emplace_back(next.item->value().rows.size());
            for (const auto& row : next.item->value().rows) {
                values.emplace_back(row.get("id")->try_i64().value());
            }
            if (text(input, "consume") == "once") {
                break;
            }
        }
    }
    stream->cancel();
    Json::Object result(std::less<>{}, state.memory);
    auto put = [&](std::string_view name, auto&& value) {
        result.emplace(String(name, state.memory), Json(state.memory, value));
    };
    put("provider_calls", state.provider_calls);
    put("native_polls", state.native_polls);
    put("native_closed", state.native_closed);
    Json::Array active(state.memory), finishes(state.memory);
    for (bool value : state.native_active) {
        active.emplace_back(value);
    }
    for (const auto& value : state.scope_finishes) {
        finishes.emplace_back(value);
    }
    put("native_active", active);
    put("scope_starts", state.scope_starts);
    put("scope_finishes", finishes);
    put("scope_drops", state.scope_drops);
    put("observations", state.observations);
    put("release_before_finish", state.release_before_finish);
    put("release_before_sink", state.release_before_sink);
    put("active_after", state.active);
    put("chunks", chunks);
    put("values", values);
    put("errors", errors);
    put("original_error", original_error);
    put("compile_error", compile_error);
    put("pending", pending);
    return Json(state.memory, result).dump(output_memory);
}
}

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--extensions") {
            auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
            check_extensions();
            std::pmr::set_default_resource(previous);
            std::cout << "TRANSACTION_STREAM_EXTENSION_TESTS 12/12\n";
            return 0;
        }
        check(argc == 1, "Unknown transaction stream probe arguments");
        GlobalContext input_context;
        std::string line;
        std::getline(std::cin, line);
        auto input = Json::parse(input_context.memory_resource(), line);
        check(bool(input), "Invalid input JSON");
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        auto output = observe(*input, input_context.memory_resource());
        std::pmr::set_default_resource(previous);
        std::cout << "TEAQL_PROBE_RESULT " << output << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
