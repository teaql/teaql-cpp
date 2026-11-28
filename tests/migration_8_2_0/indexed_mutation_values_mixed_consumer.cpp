#include "indexed_mutation_values_observer_std.hpp"
#include "indexed_mutation_values_mixed_fixture.hpp"
import teaql_core;

int main() {
    teaql::Arena arena(4096, std::pmr::new_delete_resource());
    auto values = header_mutation_values(&arena);
    const auto& symbols = header_mutation_layout();
    if (values.symbols() != &symbols ||
        values.get_slot(symbols, teaql::FieldSlot{1})->try_text() != "header") {
        throw std::runtime_error("Header-created mutation layout changed across module boundary");
    }
    for (auto [field, value] : values.fields()) {
        if (field.symbols() != &symbols || field.slot() != teaql::FieldSlot{1}) {
            throw std::runtime_error("Transport field identity changed across module boundary");
        }
    }
    values.insert_slot(symbols, teaql::FieldSlot{1}, teaql::Value(&arena, "module"));
    if (!header_mutation_verify(values)) {
        throw std::runtime_error("Module mutation was not visible to the header consumer");
    }
    std::cout << "Mixed header/module mutation identity and values passed\n";
}
