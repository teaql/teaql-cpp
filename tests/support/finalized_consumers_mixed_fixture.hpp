#pragma once
#include <memory_resource>
#include <string_view>

namespace teaql {
struct MutationPlan;
class EntitySymbols;
}

teaql::MutationPlan header_finalized_plan(std::pmr::memory_resource*);
const teaql::EntitySymbols& header_finalized_symbols();
bool header_finalized_verify(const teaql::MutationPlan&, std::string_view);
