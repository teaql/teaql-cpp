#include <teaql/core.hpp>
#include "indexed_mutation_values_mixed_fixture.hpp"

namespace {
constexpr auto& model = teaql::ModelSymbols::literal<struct BridgeGeneration, "Item">();
constexpr auto& symbols = teaql::EntitySymbols::
    literal<struct BridgeItem, model, teaql::EntityTypeId{0}, teaql::SymbolNames<"id", "name">>();
}

teaql::MutationValues header_mutation_values(std::pmr::memory_resource* memory) {
    auto result = teaql::MutationValues::indexed(memory, symbols);
    result.insert_named("name", teaql::Value(memory, "header"));
    return result;
}

const teaql::EntitySymbols& header_mutation_layout() {
    return symbols;
}

bool header_mutation_verify(const teaql::MutationValues& value) {
    return value.symbols() == &symbols && value.get_slot(symbols, teaql::FieldSlot{1}) &&
           value.get_slot(symbols, teaql::FieldSlot{1})->try_text() == "module";
}
