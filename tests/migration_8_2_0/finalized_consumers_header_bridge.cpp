#include <teaql/runtime/context.hpp>
#include "finalized_consumers_mixed_fixture.hpp"

namespace {
constexpr auto& model = teaql::ModelSymbols::literal<struct PlanBridgeGeneration, "Item">();
constexpr auto& symbols = teaql::EntitySymbols::literal<struct PlanBridgeItem,
                                                        model,
                                                        teaql::EntityTypeId{0},
                                                        teaql::SymbolNames<"id", "name">>();

struct Item {
    static constexpr std::string_view ENTITY_NAME = "Item";

    static const teaql::EntitySymbols* symbols() {
        return &::symbols;
    }
};
}

teaql::MutationPlan header_finalized_plan(std::pmr::memory_resource* memory) {
    using namespace teaql;
    MutationPlan plan(std::allocator_arg, Allocator(memory));
    plan.request_key = "Item.saveGraph";
    auto key = EntityKey::for_type<Item>(memory, std::uint64_t{7});
    plan.operations.emplace_back(MutationOperationKind::Update, key);
    auto& values = plan.operations.back().changed_values;
    values = MutationValues::indexed(memory, symbols);
    values.insert_slot(
        symbols, FieldSlot{1}, Value(memory, "A long value created by the header consumer"));
    return plan;
}

const teaql::EntitySymbols& header_finalized_symbols() {
    return symbols;
}

bool header_finalized_verify(const teaql::MutationPlan& plan, std::string_view expected) {
    const auto& operation = plan.operations.front();
    const auto& values = operation.changed_values;
    const auto* name = values.get_slot(symbols, teaql::FieldSlot{1});
    return operation.entity.symbols() == &symbols && values.symbols() == &symbols && name &&
           name->try_text() == expected;
}
