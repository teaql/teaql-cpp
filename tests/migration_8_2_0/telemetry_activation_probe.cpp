#include <teaql/runtime/context.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <iostream>

using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view name) {
    return std::get<Json::Object>(value.data).find(name)->second;
}

std::string_view text(const Json& value, std::string_view name) {
    return detail::model_string(field(value, name), name);
}

struct State {
    bool active = false;
    unsigned activations = 0, drops = 0, successes = 0, failures = 0, completion_attributes = 0;
    Vector<bool> calls;

    explicit State(Memory memory) : calls(memory) {}
};

void activate(State& state, std::string_view mode, FunctionRef<void()> callback) {
    ++state.activations;

    struct Restore {
        bool& active;
        bool previous;

        ~Restore() {
            active = previous;
        }
    } restore{state.active, state.active};

    state.active = true;
    if (mode == "skip") {
        return;
    }
    if (mode == "before") {
        throw std::runtime_error("private provider failure");
    }
    if (mode == "swallow") {
        try {
            callback();
        } catch (...) {
        }
        return;
    }
    callback();
    if (mode == "duplicate" || mode == "duplicate_after") {
        callback();
    }
    if (mode == "after" || mode == "duplicate_after") {
        throw std::runtime_error("private provider failure");
    }
}

struct Scope final : RuntimeTelemetryScope {
    State& state;
    std::string_view mode;

    Scope(State& state, std::string_view mode) : state(state), mode(mode) {}

    ~Scope() override {
        ++state.drops;
    }

    void with_context(FunctionRef<void()> callback) const override {
        activate(state, mode, callback);
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        return std::make_obj_using_allocator<SqlExecutionCorrelation>(
            Allocator(memory), "physical", "operation");
    }

    void success(const RuntimeAttributes& attributes) override {
        ++state.successes;
        state.completion_attributes = attributes.size();
    }

    void failure(std::string_view) override {
        ++state.failures;
    }

    void failure_with_attributes(std::string_view, const RuntimeAttributes& attributes) override {
        ++state.failures;
        state.completion_attributes = attributes.size();
    }
};

struct Propagation final : RuntimeTelemetryPropagationContext {
    State& state;
    std::string_view mode;

    Propagation(State& state, std::string_view mode) : state(state), mode(mode) {}

    ~Propagation() override {
        ++state.drops;
    }

    void with_context(FunctionRef<void()> callback) const override {
        activate(state, mode, callback);
    }
};

struct Adapter final : RuntimeTelemetry {
    Memory memory;
    State& state;
    std::string_view mode;

    Adapter(Memory memory, State& state, std::string_view mode)
        : memory(memory), state(state), mode(mode) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory target,
                                             const RuntimeOperation&) const override {
        return detail::resource_arena(target).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<Scope>, state, mode);
    }

    ContextBox<RuntimeTelemetryPropagationContext>&
    extract_context(Memory target, const RuntimeContextCarrier&) const override {
        return detail::resource_arena(target).make<ContextBox<RuntimeTelemetryPropagationContext>>(
            std::in_place_type<Propagation>, state, mode);
    }
};

template <class T>
void poll(T& scope, State& state, bool fail, Json::Array& values, Json::Array& errors) {
    try {
        auto result = scope.poll_with_context([&] {
            state.calls.push_back(state.active);
            if (fail) {
                throw std::runtime_error("private business failure");
            }
            return 40 + static_cast<int>(state.calls.size());
        });
        values.emplace_back(result);
        errors.emplace_back(false);
    } catch (...) {
        values.emplace_back();
        errors.emplace_back(true);
    }
}
}

int main() {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        std::string line;
        std::getline(std::cin, line);
        auto parsed = Json::parse(memory, line);
        if (!parsed) {
            throw std::invalid_argument("An admitted activation input is required");
        }
        const auto& input = *parsed;
        State state(memory);
        auto mode = text(input, "mode");
        auto& adapter = user_context->make_resource<Adapter>(memory, state, std::string_view(mode));
        Json::Array values(memory), errors(memory);
        bool correlation = false;
        if (text(input, "kind") == "scope") {
            auto& operation = user_context->make<RuntimeOperation>("query", "Activation");
            auto& scope = start_runtime_operation(memory, adapter, operation);
            poll(scope,
                 state,
                 std::get<bool>(field(input, "business_failure").data),
                 values,
                 errors);
            poll(scope, state, false, values, errors);
            correlation = scope.correlation(memory).has_value();
            RuntimeAttributes attributes(memory);
            attributes.emplace(
                String("complete", memory),
                std::make_obj_using_allocator<RuntimeAttributeValue>(Allocator(memory), true));
            if (text(input, "completion") == "success") {
                scope.success(attributes);
            } else if (text(input, "completion") == "failure") {
                scope.failure("validation");
            } else {
                scope.failure_with_attributes("validation", attributes);
            }
            scope.success(attributes);
            scope.failure("late");
            poll(scope, state, false, values, errors);
            scope.close();
        } else {
            RuntimeContextCarrier carrier(memory);
            auto& scope = extract_runtime_context(memory, adapter, carrier);
            poll(scope,
                 state,
                 std::get<bool>(field(input, "business_failure").data),
                 values,
                 errors);
            poll(scope, state, false, values, errors);
            scope.close();
        }
        auto result = detail::model_json(memory);
        detail::model_put(result, "values", std::move(values));
        detail::model_put(result, "errors", std::move(errors));
        Json::Array calls(memory);
        for (bool active : state.calls) {
            calls.emplace_back(active);
        }
        detail::model_put(result, "business_active", std::move(calls));
        detail::model_put(result, "activations", state.activations);
        detail::model_put(result, "drops", state.drops);
        detail::model_put(result, "successes", state.successes);
        detail::model_put(result, "failures", state.failures);
        detail::model_put(result, "completion_attributes", state.completion_attributes);
        detail::model_put(result, "correlation", correlation);
        detail::model_put(result, "active_after", state.active);
        std::cout << result.dump(memory) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
