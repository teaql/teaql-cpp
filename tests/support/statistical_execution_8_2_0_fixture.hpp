#pragma once
#include "statistical_sql_8_2_0_fixture.hpp"
#include <teaql/sql/executor.hpp>

namespace statistical_fixture {
struct SchemaView final : teaql::SchemaProvider {
    const Vector<EntityDescriptor>& descriptors;

    explicit SchemaView(const Vector<EntityDescriptor>& descriptors) : descriptors(descriptors) {}

    const EntityDescriptor* get_entity(std::string_view name) const override {
        for (const auto& descriptor : descriptors) {
            if (descriptor.name == name) {
                return &descriptor;
            }
        }
        return nullptr;
    }
};

using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;

struct ExecutionFixture : Fixture {
    SchemaView schema;
    SqlExecutorState& state;
    Executor& sql_executor;

    explicit ExecutionFixture(UserContext& user_context)
        : Fixture(user_context), schema(descriptors), state(user_context.make<SqlExecutorState>()),
          sql_executor(user_context.make<Executor>(dialect, executor, schema, state)) {}

    QueryRequest request(const SelectQuery& source, bool capture = false) const {
        auto prepared = source.clone(memory);
        prepared.comment("Observe statistical SQL execution")
            .purpose("Verify logical rows, metadata and explicit Context lifetimes");
        return QueryRequest(std::allocator_arg, Allocator(memory), prepared, false, capture);
    }

    Vector<CompactRow> list(const SelectQuery& source) {
        const auto& result = sql_executor.query(memory, request(source)).wait();
        if (!result) {
            throw std::runtime_error(std::string(result.error().to_string(memory)));
        }
        return Vector<CompactRow>(result.value().rows, memory);
    }
};
}
