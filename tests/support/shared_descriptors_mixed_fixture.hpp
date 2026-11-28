#pragma once
#include <memory_resource>

namespace teaql {
struct EntityDescriptor;
}

teaql::EntityDescriptor header_shared_descriptor(std::pmr::memory_resource*);
bool header_shared_descriptor_verify(const teaql::EntityDescriptor&,
                                     const teaql::EntityDescriptor&);
