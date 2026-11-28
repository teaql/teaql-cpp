#include "indexed_mutation_values_observer_std.hpp"
#include "indexed_ledger_mixed_fixture.hpp"
import teaql_runtime;

int main() {
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto& store = user_context->make<teaql::InMemoryMetadataStore>();
    header_indexed_register(store);
    user_context->with_metadata(*user_context, store);
    auto key = header_indexed_key(r);
    const auto& symbols = header_indexed_layout();
    auto descriptor = user_context->require_entity_key(key);
    if (!descriptor || descriptor.value().get().symbols != &symbols || key.symbols() != &symbols) {
        throw std::runtime_error(
            "Header-created model/key identity changed across module boundary");
    }
    auto& state = user_context->make<teaql::EntityRuntimeState>();
    state.set_slot(key, symbols, teaql::FieldSlot{1}, teaql::Value(r, "module"));
    if (!header_indexed_verify(state, key)) {
        throw std::runtime_error("Module ledger update was not visible to the header consumer");
    }
    std::cout << "Mixed header/module model, key and ledger identity passed\n";
}
