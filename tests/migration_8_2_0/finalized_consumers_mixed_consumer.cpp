#include "indexed_mutation_values_observer_std.hpp"
#include "finalized_consumers_mixed_fixture.hpp"
import teaql_runtime;

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& source =
        user_context->make<MutationPlan>(header_finalized_plan(user_context->memory_resource()));
    auto& retained = global.make<MutationPlan>(source);
    const auto& symbols = header_finalized_symbols();
    const auto* original = source.operations.front().changed_values.get_slot(symbols, FieldSlot{1});
    const auto* copy = retained.operations.front().changed_values.get_slot(symbols, FieldSlot{1});
    if (!copy || !original || copy == original ||
        copy->memory_resource() != global.memory_resource()) {
        throw std::runtime_error(
            "Module retention must explicitly copy header-created plan values");
    }
    user_context.reset();
    if (!header_finalized_verify(retained, "A long value created by the header consumer")) {
        throw std::runtime_error(
            "A Global plan copy must survive destruction of its source User Context");
    }
    retained.operations.front().changed_values.insert_slot(
        symbols,
        FieldSlot{1},
        Value(global.memory_resource(), "An explicit module edit after User close"));
    if (!header_finalized_verify(retained, "An explicit module edit after User close")) {
        throw std::runtime_error("Header consumers must see the same canonical indexed plan type");
    }
}
