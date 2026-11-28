#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <array>
#include <algorithm>
#include <iostream>

using namespace teaql;

namespace {
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

struct Sdk final : RuntimeTelemetry {
    Memory memory;
    bool enabled;
    mutable unsigned reads = 0;

    Sdk(Memory memory, bool enabled) : memory(memory), enabled(enabled) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    bool is_noop() const override {
        return true;
    }

    bool records_sql_diagnostics() const override {
        ++reads;
        return enabled;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory, const RuntimeOperation&) const override {
        throw std::logic_error("Unexpected SDK operation");
    }
};

struct Ready {
    using allocator_type = Allocator;
    Memory memory;

    Ready(std::allocator_arg_t, Allocator allocator) : memory(allocator.resource()) {}

    std::optional<Result<QueryResult, String>> poll(WakeSignal&) {
        return Result<QueryResult, String>::ok(
            memory,
            QueryResult(std::allocator_arg,
                        Allocator(memory),
                        ExecutionMetadata::unrecorded_query(memory, 0)));
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

struct Provider final : QueryExecutor<String>, MutationExecutor<String> {
    Vector<String>& classified;
    unsigned calls = 0;

    explicit Provider(Vector<String>& classified) : classified(classified) {}

    DataServiceCapabilities capabilities() const override {
        return {};
    }

    SqlIntentRedactions query_log_intent(Memory memory, const SelectQuery& query) const override {
        classified.emplace_back(query.entity);
        return SqlIntentRedactions(std::allocator_arg, Allocator(memory));
    }

    DataServiceOperationResult<QueryResult, String>& query(Memory memory, QueryRequest) override {
        ++calls;
        return make_operation<Result<QueryResult, String>, Ready>(memory);
    }

    DataServiceOperationResult<MutationResult, String>& mutate(Memory, MutationRequest) override {
        throw std::logic_error("Unexpected mutation");
    }
};
}

int main() {
    try {
        for (bool aggregate : {false, true}) {
            for (bool enabled_at_poll : {false, true}) {
                GlobalContext global;
                Vector<String> classified(global.memory_resource());
                auto user_context = global.make_user_context();
                auto memory = user_context->memory_resource();
                auto& sdk = global.make_resource<Sdk>(global.memory_resource(), !enabled_at_poll);
                user_context->set_runtime_telemetry(global, sdk);
                user_context->set_sql_log_options(
                    SqlLogOptions{.select = false, .mutation = false});
                auto& metadata = user_context->make<InMemoryMetadataStore>();
                EntityDescriptor entity(std::allocator_arg, Allocator(memory), "Probe");
                entity.property("id", DataType::U64).id();
                metadata.register_entity(std::move(entity));
                user_context->set_metadata(*user_context, metadata);
                auto& executor = user_context->make_resource<Provider>(classified);
                auto& service = EntityDataService<Provider>::for_executor(
                    *user_context, "Probe", *user_context, executor);
                SelectQuery query(std::allocator_arg, Allocator(memory), "Probe");
                query.comment("Inspect diagnostic capture timing");
                PurposedSelectQuery purposed(std::allocator_arg,
                                             Allocator(memory),
                                             query,
                                             "Observe configuration at execution");
                SelectQuery child(std::allocator_arg, Allocator(memory), "DiagnosticChild");
                child.comment("Classify an aggregate diagnostic");
                const std::array<RelationAggregate, 1> aggregates{RelationAggregate(
                    std::allocator_arg, Allocator(memory), "missing", "summary", child, true)};
                auto& work = service.fetch_smart_list_with_relation_aggregates(
                    purposed,
                    aggregate ? std::span<const RelationAggregate>(aggregates)
                              : std::span<const RelationAggregate>{});
                check(
                    sdk.reads == 0 && classified.empty() && executor.calls == 0,
                    "Constructing an aggregate diagnostic performs no capability or provider work");
                sdk.enabled = enabled_at_poll;
                (void)work.wait();
                bool saw_child =
                    std::any_of(classified.begin(), classified.end(), [](const String& name) {
                        return name == "DiagnosticChild";
                    });
                check(saw_child == (aggregate && enabled_at_poll),
                      "Aggregate diagnostic classification follows the first-poll capability");
                check(enabled_at_poll || classified.empty(),
                      "Disabling diagnostics before execution prevents diagnostic classification");
            }
        }
        std::cout << "Diagnostic capture timing passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
