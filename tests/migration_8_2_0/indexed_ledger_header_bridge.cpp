#include <teaql/runtime/context.hpp>
#include "indexed_ledger_mixed_fixture.hpp"

namespace {
constexpr auto& model = teaql::ModelSymbols::literal<struct LedgerBridgeGeneration, "Item">();
constexpr auto& symbols = teaql::EntitySymbols::literal<struct LedgerBridgeItem,
                                                        model,
                                                        teaql::EntityTypeId{0},
                                                        teaql::SymbolNames<"id", "name">>();

struct Item {
    static constexpr auto ENTITY_NAME = "Item";

    static const teaql::EntitySymbols* symbols() {
        return &::symbols;
    }
};
}

teaql::EntityKey header_indexed_key(std::pmr::memory_resource* memory) {
    return teaql::EntityKey::for_type<Item>(memory, std::uint64_t{7});
}

const teaql::EntitySymbols& header_indexed_layout() {
    return symbols;
}

void header_indexed_register(teaql::InMemoryMetadataStore& store) {
    teaql::EntityDescriptor descriptor(
        std::allocator_arg, teaql::Allocator(store.memory_resource()), "Item");
    descriptor.with_symbols(symbols);
    store.register_entity(std::move(descriptor));
}

bool header_indexed_verify(const teaql::EntityRuntimeState& state, const teaql::EntityKey& key) {
    auto value = state.get_slot(key, symbols, teaql::FieldSlot{1});
    return key.symbols() == &symbols && value && value->try_text() == "module";
}
