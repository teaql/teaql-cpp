#pragma once
#include <teaql/runtime/behavior.hpp>
#include <teaql/runtime/graph.hpp>

namespace teaql::detail {
Result<String, RuntimeError>
canonical_field_from_storage(Memory, const EntityDescriptor&, std::string_view);
Result<EntityValues, RuntimeError>
storage_values_from_ledger(Memory, const EntityDescriptor&, const MutationValues&);
Result<FieldSet, RuntimeError>
storage_fields_from_ledger(Memory, const EntityDescriptor&, const FieldSet&);
Result<MutationValues, RuntimeError>
canonical_values_from_storage(Memory, const EntityDescriptor&, const Record&);
Result<MutationValues, RuntimeError>
canonical_values_from_storage(Memory, const EntityDescriptor&, const MutationValues&);
RuntimeHookResult map_checker_values(const EntityDescriptor&, EntityValues&, bool canonical);
}
