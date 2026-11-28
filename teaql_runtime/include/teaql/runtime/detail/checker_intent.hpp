#pragma once
#include <teaql/runtime/checker.hpp>

namespace teaql::detail {
// Trusted Save state, never a flag accepted from model JSON or caller values.
struct CheckMutationState {
    const EntitySnapshot* original = nullptr;
    const FieldSet* dirty = nullptr;
    bool dynamic_changed = false;

    bool has_effective_change(const EntityValues&,
                              const EntityDescriptor&,
                              std::span<const std::string_view> managed,
                              std::span<const std::string_view> custom) const;
};

struct ContextCheckerAccess {
    static FieldSet automatic_fields(const UserContext&, std::string_view entity);
    static RuntimeHookResult check_storage_values(const UserContext&,
                                                  std::string_view entity,
                                                  EntityValues&,
                                                  const ObjectLocation&);
    static RuntimeHookResult check_storage_mutation(const UserContext&,
                                                    std::string_view entity,
                                                    EntityValues&,
                                                    const ObjectLocation&,
                                                    CheckMutationState);
};
}
