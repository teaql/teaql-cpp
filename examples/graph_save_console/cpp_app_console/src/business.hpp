#pragma once
#include <cpp_graph_save.hpp>
#include <functional>

namespace teaql_application {
using Model = ::cpp_graph_save::Tenant;

inline const ::teaql::SmartList<Model>& loadEntities(::teaql::UserContext& user_context) {
    auto Q = user_context.queries<::cpp_graph_save::query_factory>();
    return ::cpp_graph_save::require_value(
        Q.tenants()
            .selectSelfFields()
            .orderByIdAsc()
            .limit(20)
            .comment("Load a bounded initial business view")
            .purpose("Demonstrate explicit generated query intent")
            .executeForList(user_context)
            .wait());
}

template <class Change>
inline const Model& updateEntity(::teaql::UserContext& user_context,
                                 std::uint64_t id,
                                 std::string_view reason,
                                 Change&& change) {
    auto Q = user_context.queries<::cpp_graph_save::query_factory>();
    const auto& existing = ::cpp_graph_save::require_value(
        Q.tenants()
            .selectSelfFields()
            .withIdIs(id)
            .comment("Load complete scalar state before an application change")
            .purpose("Preserve authoritative state and optimistic version")
            .executeForOne(user_context)
            .wait());
    if (!existing) {
        throw std::runtime_error("The requested entity does not exist");
    }
    auto& entity = user_context.make<Model>(*existing);
    std::invoke(std::forward<Change>(change), entity);
    return ::cpp_graph_save::require_value(::cpp_graph_save::AuditedSaveExt<Model>::save(
                                               std::move(entity).audit_as(reason), user_context)
                                               .wait());
}

inline std::uint64_t readIdentity(const Model& entity) {
    return ::cpp_graph_save::E::tenant(entity).getId().unwrap();
}
}

// Application-owned edit retained across library regeneration.
