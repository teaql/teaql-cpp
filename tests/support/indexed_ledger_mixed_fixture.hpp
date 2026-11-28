#pragma once
#include <memory_resource>

namespace teaql {
class EntityKey;
class EntitySymbols;
class InMemoryMetadataStore;
class EntityRuntimeState;
}

teaql::EntityKey header_indexed_key(std::pmr::memory_resource*);
const teaql::EntitySymbols& header_indexed_layout();
void header_indexed_register(teaql::InMemoryMetadataStore&);
bool header_indexed_verify(const teaql::EntityRuntimeState&, const teaql::EntityKey&);
