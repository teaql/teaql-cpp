#pragma once
#include <teaql/sql/dialect.hpp>

namespace teaql {
Vector<EntityDescriptor>
physical_entity_descriptors(Memory destination, std::span<const EntityDescriptor* const> entities);
void validate_inherited_storage_columns(Memory,
                                        const EntityDescriptor&,
                                        std::span<const std::string_view> columns);
}
