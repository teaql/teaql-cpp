#pragma once
#include <memory_resource>

namespace teaql {
class EntitySymbols;
class MutationValues;
}

teaql::MutationValues header_mutation_values(std::pmr::memory_resource*);
const teaql::EntitySymbols& header_mutation_layout();
bool header_mutation_verify(const teaql::MutationValues&);
