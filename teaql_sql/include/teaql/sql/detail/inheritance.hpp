#pragma once
#include <teaql/sql/inheritance.hpp>

namespace teaql::detail {
Vector<const EntityDescriptor*> inheritance_hierarchy(Memory, const EntityDescriptor&);
String inheritance_source(Memory, const SqlDialect&, const EntityDescriptor&);
std::optional<String> runtime_type_projection(Memory, const SqlDialect&, const EntityDescriptor&);
}
