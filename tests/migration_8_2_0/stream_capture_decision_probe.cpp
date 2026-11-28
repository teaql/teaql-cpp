#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/runtime/dynamic_fields.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <array>
#include <iostream>

using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view name) {
    return std::get<Json::Object>(value.data).find(name)->second;
}

struct State {
    Vector<bool> diagnostics;
    std::size_t reads = 0, intent_classifications = 0, opens = 0, closes = 0;
    bool request_capture = false, request_debug = false, observer = false;
    bool dynamic = false, pending = false;

    explicit State(Memory memory) : diagnostics(memory) {}
};

struct Sdk final : RuntimeTelemetry {
    Memory memory;
    State& state;

    Sdk(Memory memory, State& state) : memory(memory), state(state) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    bool is_noop() const override {
        return true;
    }

    bool records_sql_diagnostics() const override {
        auto index = std::min(state.reads++, state.diagnostics.size() - 1);
        return state.diagnostics[index];
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory, const RuntimeOperation&) const override {
        throw std::logic_error("Unexpected SDK operation for a noop fixture");
    }
};

struct Provider final : QueryExecutor<unsigned>,
                        MutationExecutor<unsigned>,
                        StreamQueryExecutor<unsigned>,
                        DynamicFieldStore {
    using allocator_type = Allocator;
    Memory memory;
    State& state;

    Provider(std::allocator_arg_t, Allocator allocator, State& state)
        : memory(allocator.resource()), state(state) {}

    Memory memory_resource() const {
        return memory;
    }

    DataServiceCapabilities capabilities() const override {
        return {};
    }

    const DynamicFieldStore* dynamic_field_store() const override {
        return this;
    }

    SqlIntentRedactions query_log_intent(Memory destination, const SelectQuery&) const override {
        ++state.intent_classifications;
        return SqlIntentRedactions(std::allocator_arg, Allocator(destination));
    }

    DataServiceOperationResult<QueryResult, unsigned>& query(Memory, QueryRequest) override {
        throw std::logic_error("Unexpected non-stream query");
    }

    DataServiceOperationResult<MutationResult, unsigned>& mutate(Memory, MutationRequest) override {
        throw std::logic_error("Unexpected mutation");
    }

    bool is_transaction_bound() const override {
        return false;
    }

    std::uintptr_t binding_key() const override {
        return 17;
    }

    std::optional<std::uint64_t> source_identity() const override {
        return 23;
    }

    DynamicStorageFuture<std::monostate>& ensure_schema(Memory) const override {
        throw std::logic_error("Unexpected storage schema");
    }

    DynamicStorageFuture<DynamicStorageRows>& load_values(Memory,
                                                          std::string_view,
                                                          const DynamicFieldDefinitions&,
                                                          std::span<const std::uint64_t>,
                                                          const DynamicFieldSelection&,
                                                          const QueryIntent&) const override {
        throw std::logic_error("Unexpected storage load");
    }

    Result<std::monostate, DynamicFieldError>
    validate_writes(Memory, std::span<const DynamicFieldWrite>) const override {
        throw std::logic_error("Unexpected storage validation");
    }

    DynamicStorageFuture<std::monostate>&
    apply_writes(Memory, std::span<const DynamicFieldWrite>, const MutationIntent&) const override {
        throw std::logic_error("Unexpected storage write");
    }

    struct Cursor {
        using allocator_type = Allocator;
        Memory memory;
        State& state;
        std::optional<ExecutionObserver> observer;
        bool yielded = false, closed = false;

        Cursor(std::allocator_arg_t,
               Allocator allocator,
               State& state,
               std::optional<ExecutionObserver> observer)
            : memory(allocator.resource()), state(state),
              observer(detail::clone_in(memory, observer)) {}

        std::optional<std::optional<Result<StreamChunk, unsigned>>> poll_next(WakeSignal&) {
            if (state.pending) {
                return {};
            }
            if (std::exchange(yielded, true)) {
                return std::optional<Result<StreamChunk, unsigned>>{};
            }
            StreamChunk chunk(std::allocator_arg, Allocator(memory), 0, true);
            chunk.rows.emplace_back().insert("id", Value(memory, std::uint64_t{1}));
            return std::optional<Result<StreamChunk, unsigned>>(
                Result<StreamChunk, unsigned>::ok(memory, std::move(chunk)));
        }

        void finish_and_wait() noexcept {
            close();
        }

        void cancel_and_wait() noexcept {
            close();
        }

        void close() noexcept {
            if (!std::exchange(closed, true)) {
                observer.reset();
                ++state.closes;
            }
        }
    };

    QueryStream<unsigned>& open(Memory destination,
                                QueryRequest request,
                                bool dynamic,
                                std::optional<ExecutionObserver> observer) {
        ++state.opens;
        state.request_capture = request.capture_execution_metadata;
        state.request_debug = request.capture_debug_query;
        state.observer = observer.has_value();
        state.dynamic = dynamic;
        return make_stream<Result<StreamChunk, unsigned>, Cursor>(
            destination, state, std::move(observer));
    }

    QueryStream<unsigned>&
    query_stream(Memory destination, QueryRequest request, std::size_t) override {
        return open(destination, std::move(request), false, {});
    }

    QueryStream<unsigned>& query_stream_observed(Memory destination,
                                                 QueryRequest request,
                                                 std::size_t,
                                                 ExecutionObserver observer) override {
        return open(destination, std::move(request), false, std::move(observer));
    }

    Result<QueryStream<unsigned>*, DynamicFieldError>
    query_stream_with_dynamic_fields(Memory destination,
                                     QueryRequest request,
                                     std::size_t,
                                     DynamicFieldStreamPlan plan,
                                     std::optional<ExecutionObserver> observer) override {
        auto checked = plan.validate_store(*this);
        if (!checked) {
            return Result<QueryStream<unsigned>*, DynamicFieldError>::err(
                destination, std::move(checked).error());
        }
        return Result<QueryStream<unsigned>*, DynamicFieldError>::ok(
            destination, &open(destination, std::move(request), true, std::move(observer)));
    }
};

String observe(const Json& input, Memory output_memory) {
    GlobalContext global;
    State state(global.memory_resource());
    for (const auto& value : std::get<Json::Array>(field(input, "diagnostics").data)) {
        state.diagnostics.push_back(std::get<bool>(value.data));
    }
    auto mode = detail::model_string(field(input, "consume"), "consume");
    state.pending = mode == "pending";
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& sdk = global.make_resource<Sdk>(global.memory_resource(), state);
    user_context->set_runtime_telemetry(global, sdk);
    user_context->set_sql_log_options(
        {.select = std::get<bool>(field(input, "select").data), .mutation = false});
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "Probe");
    descriptor.property("id", DataType::U64).id();
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    auto& executor = user_context->make<Provider>(state);
    user_context->insert_resource(*user_context, executor);
    SelectQuery query(std::allocator_arg, Allocator(memory), "Probe");
    query.comment("Observe stream capture").purpose("Compare a saved capture decision").stream(1);
    if (std::get<bool>(field(input, "dynamic").data)) {
        auto definitions = DynamicFieldDefinitions::from_fields(memory, "Probe", "1", {});
        if (!definitions) {
            throw std::runtime_error("Invalid fixture definitions");
        }
        auto& owned = user_context->make<DynamicFieldDefinitions>(std::move(definitions).value());
        const std::array<const DynamicFieldDefinitions*, 1> list{&owned};
        auto provider =
            DatabaseDynamicFieldsProvider<Provider>::create(memory, "capture-probe", list);
        if (!provider) {
            throw std::runtime_error("Invalid fixture provider");
        }
        auto& registered = user_context->make<DatabaseDynamicFieldsProvider<Provider>>(
            std::move(provider).value());
        user_context->set_dynamic_fields_provider(*user_context, registered);
        query.select_dynamic_fields(DynamicFieldSelection::all(memory));
    }
    auto& service =
        EntityDataService<Provider>::for_executor(*user_context, "Probe", *user_context, executor);
    PurposedSelectQuery purposed(
        std::allocator_arg, Allocator(memory), query, "Compare a saved capture decision");
    auto& opening = service.fetch_stream(purposed).wait();
    if (!opening) {
        throw std::runtime_error("The fixture stream could not be opened");
    }
    auto& stream = opening.value().get();
    std::size_t chunks = 0, rows = 0;
    bool pending = false;
    if (mode == "pending") {
        pending = stream.poll_next().kind ==
                  StreamPoll<Result<StreamChunk, DataServiceError<unsigned>>>::Kind::Pending;
    } else if (mode == "one" || mode == "end") {
        while (auto* item = stream.wait_next()) {
            if (!*item) {
                throw std::runtime_error("Unexpected cursor error");
            }
            ++chunks;
            rows += item->value().rows.size();
            if (mode == "one") {
                break;
            }
        }
    } else if (mode != "unpolled") {
        throw std::invalid_argument("Invalid consumption fixture");
    }
    stream.cancel();
    Json::Object result(std::less<>{}, global.memory_resource());
    auto put = [&](std::string_view name, auto value) {
        result.emplace(String(name, global.memory_resource()),
                       Json(global.memory_resource(), value));
    };
    put("request_capture", state.request_capture);
    put("request_debug", state.request_debug);
    put("observer", state.observer);
    put("sdk_reads", state.reads);
    put("intent_classifications", state.intent_classifications);
    put("opens", state.opens);
    put("closes", state.closes);
    put("dynamic", state.dynamic);
    put("chunks", chunks);
    put("rows", rows);
    put("pending", pending);
    return Json(global.memory_resource(), result).dump(output_memory);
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
        // Serialize into the explicit destination before observe's Context closes.
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        auto output = observe(*input, input_context.memory_resource());
        std::pmr::set_default_resource(previous);
        std::cout << "TEAQL_PROBE_RESULT " << output << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
