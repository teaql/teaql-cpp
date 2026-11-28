#pragma once
#include <teaql/runtime/entity_save.hpp>

namespace teaql::detail {
RuntimeHookResult validate_context_root_values(const UserContext&,
                                               const EntityDescriptor&,
                                               const EntityValues&,
                                               const EntitySnapshot*,
                                               bool create,
                                               const ObjectLocation&);
RuntimeHookResult validate_context_roots(const UserContext&,
                                         const GraphNode&,
                                         const ObjectLocation&,
                                         const EntityRuntimeState*);
}
