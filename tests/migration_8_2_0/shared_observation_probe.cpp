#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/generated_observation.hpp>
#include <teaql/runtime/generated_stream_observation.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <iostream>

using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view name) {
    return std::get<Json::Object>(value.data).at(String(name, value.memory_resource()));
}

bool flag(const Json& value, std::string_view name) {
    return std::get<bool>(field(value, name).data);
}

std::string_view text(const Json& value, std::string_view name) {
    return detail::model_string(field(value, name), name);
}

template <class T>
void put(Json::Object& object, std::string_view key, T&& value) {
    auto memory = object.get_allocator().resource();
    object.emplace(String(key, memory), Json(memory, std::forward<T>(value)));
}

Json attributes(Memory memory, const RuntimeAttributes& values) {
    Json::Object object(std::less<>{}, memory);
    for (const auto& [name, value] : values) {
        std::visit(
            [&](const auto& item) {
                put(object, name, item);
            },
            value.data);
    }
    return Json(memory, object);
}

struct State {
    Memory memory;
    bool noop;
    Vector<bool> diagnostics;
    std::size_t reads = 0;
    String active;
    Json::Array starts, terminals, drops, work_polls, work_stops, provider_calls;
    Json::Array provider_polls, provider_stops;

    State(Memory memory, const Json& input)
        : memory(memory), noop(flag(input, "noop")), diagnostics(memory), active(memory),
          starts(memory), terminals(memory), drops(memory), work_polls(memory), work_stops(memory),
          provider_calls(memory), provider_polls(memory), provider_stops(memory) {
        for (const auto& value : std::get<Json::Array>(field(input, "diagnostics").data)) {
            diagnostics.push_back(std::get<bool>(value.data));
        }
    }
};

struct Scope final : RuntimeTelemetryScope {
    using allocator_type = Allocator;
    State& state;
    std::size_t id;
    String name;

    Scope(std::allocator_arg_t,
          Allocator allocator,
          State& state,
          std::size_t id,
          std::string_view name)
        : state(state), id(id), name(name, allocator.resource()) {}

    ~Scope() override {
        state.drops.emplace_back(id);
    }

    void with_context(FunctionRef<void()> callback) const override {
        struct Restore {
            State& state;
            String previous;

            ~Restore() {
                state.active = std::move(previous);
            }
        } restore{state, String(state.active, state.memory)};

        state.active = name;
        callback();
    }

    void complete(const char* error, const RuntimeAttributes& values) {
        Json::Object event(std::less<>{}, state.memory);
        put(event, "id", id);
        if (error) {
            put(event, "error", error);
        } else {
            event.emplace(String("error", state.memory), Json(state.memory));
        }
        put(event, "attributes", attributes(state.memory, values));
        state.terminals.emplace_back(event);
    }

    void success(const RuntimeAttributes& values) override {
        complete(nullptr, values);
    }

    void failure(std::string_view error) override {
        String owned(error, state.memory);
        complete(owned.c_str(), RuntimeAttributes(state.memory));
    }

    void failure_with_attributes(std::string_view error, const RuntimeAttributes& values) override {
        String owned(error, state.memory);
        complete(owned.c_str(), values);
    }
};

struct Sdk final : RuntimeTelemetry {
    State& state;
    bool other;

    Sdk(State& state, bool other) : state(state), other(other) {}

    Memory memory_resource() const noexcept override {
        return state.memory;
    }

    bool is_noop() const override {
        return !other && state.noop;
    }

    bool records_sql_diagnostics() const override {
        auto index = std::min(state.reads++, state.diagnostics.size() - 1);
        return state.diagnostics[index];
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& op) const override {
        auto id = state.starts.size();
        Json::Object event(std::less<>{}, state.memory);
        put(event, "id", id);
        put(event, "family", op.family);
        put(event, "name", op.name);
        put(event, "attributes", attributes(state.memory, op.attributes));
        put(event, "parent", state.active);
        state.starts.emplace_back(event);
        return detail::async_arena(memory).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<Scope>, state, id, std::string_view(op.name));
    }
};

struct Provider final : QueryExecutor<String>, MutationExecutor<String> {
    using allocator_type = Allocator;
    Memory memory;
    State& state;
    bool pause;
    String outcome;

    Provider(std::allocator_arg_t,
             Allocator allocator,
             State& state,
             bool pause,
             std::string_view outcome)
        : memory(allocator.resource()), state(state), pause(pause), outcome(outcome, memory) {}

    Memory memory_resource() const {
        return memory;
    }

    DataServiceCapabilities capabilities() const override {
        return {};
    }

    struct Work {
        using allocator_type = Allocator;
        Memory memory;
        Provider& provider;
        bool pause, stopped = false;

        Work(std::allocator_arg_t, Allocator allocator, Provider& provider)
            : memory(allocator.resource()), provider(provider), pause(provider.pause) {}

        std::optional<Result<QueryResult, String>> poll(WakeSignal& wake) {
            provider.state.provider_polls.emplace_back(provider.state.active);
            if (std::exchange(pause, false)) {
                wake.notify();
                return {};
            }
            if (provider.outcome == "panic") {
                throw 71;
            }
            if (provider.outcome == "error") {
                return Result<QueryResult, String>::err(
                    memory, String("PRIVATE-OBSERVATION-ERROR", memory));
            }
            QueryResult result(std::allocator_arg,
                               Allocator(memory),
                               ExecutionMetadata::unrecorded_query(memory, 2));
            for (std::uint64_t id : {1, 2}) {
                result.rows.emplace_back().insert("id", Value(memory, id));
            }
            return Result<QueryResult, String>::ok(memory, std::move(result));
        }

        void stop() noexcept {
            if (!std::exchange(stopped, true)) {
                provider.state.provider_stops.emplace_back(provider.state.active);
            }
        }

        void finish_and_wait() noexcept {
            stop();
        }

        void cancel_and_wait() noexcept {
            stop();
        }
    };

    DataServiceOperationResult<QueryResult, String>& query(Memory destination,
                                                           QueryRequest request) override {
        Json::Object event(std::less<>{}, state.memory);
        put(event, "active", state.active);
        put(event, "capture", request.capture_execution_metadata);
        put(event, "debug", request.capture_debug_query);
        state.provider_calls.emplace_back(event);
        return make_operation<Result<QueryResult, String>, Work>(destination, *this);
    }

    DataServiceOperationResult<MutationResult, String>& mutate(Memory, MutationRequest) override {
        throw std::logic_error("Unexpected mutation");
    }
};

using RequestOutput = Result<Vector<CompactRow>, DataServiceError<String>>;

AsyncOperation<RequestOutput>& request(UserContext& user_context) {
    auto memory = user_context.memory_resource();
    SelectQuery query(std::allocator_arg, Allocator(memory), "Probe");
    query.comment("Observe public request").purpose("Compare logical execution ownership");
    auto service = user_context.entity_data_service<Provider>("Probe");
    if (!service) {
        throw std::runtime_error("Public fixture service is unavailable");
    }
    PurposedSelectQuery purposed(
        std::allocator_arg, Allocator(memory), query, "Compare logical execution ownership");
    return service.value().get().fetch_all_owned(std::move(purposed));
}

void child(UserContext& user_context,
           WakeSignal& wake,
           AsyncOperation<RequestOutput>* prebuilt = nullptr) {
    auto& operation = prebuilt ? *prebuilt : request(user_context);
    WakeSignal::Forward forwarding;
    forwarding.attach(operation.wake_signal(), wake);
    auto* result = operation.poll();
    if (!result || !*result || result->value().size() != 2) {
        throw std::logic_error("Nested fixture must complete through the public data service");
    }
}

struct ListWork {
    using allocator_type = Allocator;
    using Output = Result<SmartList<std::uint64_t>, String>;
    Memory memory;
    State& state;
    UserContext& user_context;
    UserContext& other_user_context;
    AsyncOperation<RequestOutput>& prebuilt;
    String nested, outcome;
    bool pause, stopped = false;

    ListWork(std::allocator_arg_t,
             Allocator allocator,
             State& state,
             UserContext& user_context,
             UserContext& other_user_context,
             AsyncOperation<RequestOutput>& prebuilt,
             const Json& input)
        : memory(allocator.resource()), state(state), user_context(user_context),
          other_user_context(other_user_context), prebuilt(prebuilt),
          nested(text(input, "nested"), memory), outcome(text(input, "outcome"), memory),
          pause(flag(input, "pause")) {}

    std::optional<Output> poll(WakeSignal& wake) {
        state.work_polls.emplace_back(state.active);
        if (std::exchange(pause, false)) {
            wake.notify();
            return {};
        }
        if (nested == "same" || nested == "prebuilt") {
            child(user_context, wake, nested == "prebuilt" ? &prebuilt : nullptr);
        } else if (nested == "other") {
            child(other_user_context, wake);
        }
        if (outcome == "panic") {
            throw 71;
        }
        if (outcome == "error") {
            return Output::err(memory, String("PRIVATE-OBSERVATION-ERROR", memory));
        }
        SmartList<std::uint64_t> list(std::allocator_arg, Allocator(memory));
        list.data = {1, 2};
        list.total_count = 1000;
        return Output::ok(memory, std::move(list));
    }

    void stop() noexcept {
        if (!std::exchange(stopped, true)) {
            state.work_stops.emplace_back(state.active);
        }
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }
};

struct Cursor {
    using allocator_type = Allocator;
    using Item = Result<std::uint64_t, String>;
    Memory memory;
    State& state;
    UserContext& user_context;
    UserContext& other_user_context;
    String nested, outcome;
    bool pause, stopped = false;
    std::uint64_t index = 0;

    Cursor(std::allocator_arg_t,
           Allocator allocator,
           State& state,
           UserContext& user_context,
           UserContext& other_user_context,
           const Json& input)
        : memory(allocator.resource()), state(state), user_context(user_context),
          other_user_context(other_user_context), nested(text(input, "nested"), memory),
          outcome(text(input, "outcome"), memory), pause(flag(input, "pause")) {}

    std::optional<std::optional<Item>> poll_next(WakeSignal& wake) {
        state.work_polls.emplace_back(state.active);
        if (std::exchange(pause, false)) {
            wake.notify();
            return {};
        }
        if (index == 0 && nested != "none") {
            child(nested == "other" ? other_user_context : user_context, wake);
        }
        ++index;
        if (index == 2 && outcome == "panic") {
            throw 71;
        }
        if (index == 2 && outcome == "error") {
            return std::optional<Item>(
                Item::err(memory, String("PRIVATE-OBSERVATION-ERROR", memory)));
        }
        if (index > 2) {
            return std::optional<Item>{};
        }
        return std::optional<Item>(Item::ok(memory, index));
    }

    void stop() noexcept {
        if (!std::exchange(stopped, true)) {
            state.work_stops.emplace_back(state.active);
        }
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }
};

std::unique_ptr<UserContext>
context(GlobalContext& global, State& state, bool other, bool pause, std::string_view outcome) {
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& sdk = global.make_resource<Sdk>(state, other);
    user_context->set_runtime_telemetry(global, sdk);
    user_context->set_sql_log_options({.select = false, .mutation = false});
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "Probe");
    descriptor.property("id", DataType::U64).id();
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    auto& provider = user_context->make<Provider>(state, pause, outcome);
    user_context->insert_resource(*user_context, provider);
    return user_context;
}

String observe(const Json& input, Memory destination) {
    GlobalContext global;
    State state(global.memory_resource(), input);
    auto kind = text(input, "kind"), consume = text(input, "consume");
    auto user_context = context(global,
                                state,
                                false,
                                kind == "request" && flag(input, "pause"),
                                kind == "request" ? text(input, "outcome") : "success");
    auto other_user_context = context(global, state, true, false, "success");
    auto memory = user_context->memory_resource();
    Json::Object before(std::less<>{}, state.memory);
    Json::Array values(state.memory);
    bool returned_error = false, panic = false, pending = false, restored = true;
    auto constructed = [&] {
        put(before, "starts", state.starts.size());
        put(before, "diagnostics_reads", state.reads);
        if (flag(input, "flip")) {
            state.noop = !state.noop;
        }
    };
    try {
        if (kind == "stream") {
            auto& source = make_stream<Cursor::Item, Cursor>(
                memory, state, *user_context, *other_user_context, input);
            auto& stream = user_context->observe_generated_stream("Probe", source);
            constructed();
            if (consume != "unpolled") {
                while (true) {
                    auto next = stream.poll_next();
                    restored &= state.active.empty();
                    using Kind = StreamPoll<Cursor::Item>::Kind;
                    if (next.kind == Kind::Pending) {
                        pending = true;
                        if (consume == "cancel_pending") {
                            break;
                        }
                    } else if (next.kind == Kind::End) {
                        break;
                    } else {
                        auto item = stream.take_item();
                        if (!item) {
                            returned_error = item.error() == "PRIVATE-OBSERVATION-ERROR";
                            break;
                        }
                        values.emplace_back(item.value());
                        if (consume == "one") {
                            break;
                        }
                    }
                }
            }
            stream.cancel();
        } else if (kind == "list") {
            auto& prebuilt = request(*user_context);
            auto& body = make_operation<ListWork::Output, ListWork>(
                memory, state, *user_context, *other_user_context, prebuilt, input);
            auto& list = user_context->observe_generated_list("Probe", body);
            constructed();
            if (consume != "unpolled") {
                while (true) {
                    auto* result = list.poll();
                    restored &= state.active.empty();
                    if (result) {
                        if (*result) {
                            for (auto id : result->value().data) {
                                values.emplace_back(id);
                            }
                        } else {
                            returned_error = result->error() == "PRIVATE-OBSERVATION-ERROR";
                        }
                        break;
                    }
                    pending = true;
                    if (consume == "cancel_pending") {
                        break;
                    }
                }
            }
            list.cancel();
        } else {
            auto& operation = request(*user_context);
            constructed();
            if (consume != "unpolled") {
                while (true) {
                    auto* result = operation.poll();
                    restored &= state.active.empty();
                    if (result) {
                        if (*result) {
                            for (const auto& row : result->value()) {
                                values.emplace_back(*row.get("id")->try_u64());
                            }
                        } else {
                            returned_error =
                                result->error().kind() ==
                                    DataServiceError<String>::Kind::Executor &&
                                result->error().executor_error() == "PRIVATE-OBSERVATION-ERROR";
                        }
                        break;
                    }
                    pending = true;
                    if (consume == "cancel_pending") {
                        break;
                    }
                }
            }
            operation.cancel();
        }
    } catch (int code) {
        panic = code == 71;
        restored &= state.active.empty();
    }
    other_user_context.reset();
    user_context.reset();
    Json::Object output(std::less<>{}, state.memory);
    put(output, "before", before);
    put(output, "values", values);
    put(output, "returned_error", returned_error);
    put(output, "panic", panic);
    put(output, "pending", pending);
    put(output, "restored", restored);
    put(output, "active_after", state.active);
    put(output, "diagnostics_reads", state.reads);
    put(output, "starts", state.starts);
    put(output, "terminals", state.terminals);
    put(output, "drops", state.drops);
    put(output, "work_polls", state.work_polls);
    put(output, "work_stops", state.work_stops);
    put(output, "provider_calls", state.provider_calls);
    put(output, "provider_polls", state.provider_polls);
    put(output, "provider_stops", state.provider_stops);
    return Json(state.memory, output).dump(destination);
}
}

int main() {
    try {
        GlobalContext input_context;
        std::string line;
        std::getline(std::cin, line);
        auto input = Json::parse(input_context.memory_resource(), line);
        if (!input) {
            throw std::invalid_argument("Invalid probe JSON");
        }
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        auto output = observe(*input, input_context.memory_resource());
        std::pmr::set_default_resource(previous);
        std::cout << "TEAQL_PROBE_RESULT " << output << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
