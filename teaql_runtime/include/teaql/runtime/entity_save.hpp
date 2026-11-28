#pragma once
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/entity_runtime.hpp>

namespace teaql {
namespace detail {
template <Entity T>
Vector<String> loaded_relation_fields(const T& entity) {
    auto resource = entity.memory_resource();
    Vector<String> fields(resource);
    auto descriptor = T::entity_descriptor(resource);
    for (const auto& relation : descriptor.relations) {
        if (entity.is_field_loaded(relation.name)) {
            fields.emplace_back(relation.name);
        }
    }
    return fields;
}

template <Entity T>
RuntimeHookResult
install_saved_dynamic_fields(Memory r, T& entity, const DynamicFieldValues* fields) {
    if (!fields) {
        return RuntimeHookResult::ok(r, {});
    }
    auto base = entity.loaded_state_snapshot();
    if (!base) {
        return RuntimeHookResult::err(
            r, RuntimeError::graph(r, "indexed state missing from dynamic save result"));
    }
    auto& pool = ContextArena::from_memory(r).loaded_snapshots();
    auto state = LoadedSnapshot::with_dynamic_fields(pool, *base, *fields);
    if (!state) {
        return RuntimeHookResult::err(r, RuntimeError::graph(r, state.error()));
    }
    auto installed = entity.install_loaded_dynamic_fields(*fields, state.value());
    if (!installed) {
        return RuntimeHookResult::err(r, RuntimeError::graph(r, installed.error().to_string(r)));
    }
    return RuntimeHookResult::ok(r, {});
}

template <Entity T>
Result<T, RuntimeError> decode_saved_ledger_entity(Memory resource,
                                                   GraphNode saved,
                                                   const EntityRuntimeState& root,
                                                   bool preserve_relations,
                                                   std::span<const String> relation_fields) {
    using Output = Result<T, RuntimeError>;
    std::optional<FieldSet> restored;
    if (preserve_relations && !relation_fields.empty()) {
        restored.emplace(resource);
        for (const auto& [name, value] : saved.values.fields) {
            restored->emplace(name);
        }
        for (const auto& name : relation_fields) {
            restored->emplace(name);
        }
    }
    CompactRow row(std::allocator_arg, Allocator(resource), saved.values.fields);
    auto entity = preserve_relations
                      ? T::from_compact_row_with_context(resource, std::move(row), AnyRef(root))
                      : T::from_compact_row(resource, std::move(row));
    if (!entity) {
        return Output::err(resource,
                           RuntimeError::graph(resource, entity.error().to_string(resource)));
    }
    if (restored) {
        entity.value().set_checker_loaded_fields(std::move(*restored));
    }
    auto installed =
        install_saved_dynamic_fields(resource, entity.value(), saved.dynamic_fields.get());
    if (!installed) {
        return Output::err(resource, std::move(installed).error());
    }
    return Output::ok(resource, std::move(entity).value());
}

template <Entity T>
Result<T, RuntimeError>
decode_unchanged_ledger_entity(Memory resource,
                               GraphNode node,
                               const EntityRuntimeState& root,
                               std::optional<LoadedSnapshot::Borrow> original_state,
                               std::span<const String> relation_fields) {
    node.values.fields.erase(String("_loaded_fields", resource));
    if (const auto name = root.loaded_runtime_type(T::ENTITY_NAME)) {
        node.values.fields.insert_or_assign(String("_type_", resource), Value(resource, *name));
    }
    auto entity =
        decode_saved_ledger_entity<T>(resource, std::move(node), root, true, relation_fields);
    if (entity && original_state) {
        auto installed = entity.value().install_loaded_state_snapshot(*original_state);
        if (!installed) {
            return Result<T, RuntimeError>::err(
                resource, RuntimeError::graph(resource, installed.error().to_string(resource)));
        }
    }
    return entity;
}

Result<GraphNode, RuntimeError>
graph_node_from_values(const UserContext&, std::string_view, MutationValues);
RuntimeHookResult preflight_graph(const UserContext&,
                                  GraphNode&,
                                  const ObjectLocation&,
                                  const EntityRuntimeState* root = nullptr);
RuntimeHookResult
preflight_pending_dynamic_entities(const UserContext&, const EntityRuntimeState&, const GraphNode&);
RuntimeHookResult
merge_relation_mutations_into_root(const UserContext&, const EntityRuntimeState&, const GraphNode&);
RuntimeHookResult hydrate_ledger_relations(const UserContext&,
                                           const EntityRuntimeState&,
                                           GraphNode&,
                                           EntityRuntimeState::Keys& visited);
using LedgerObjectLocations = std::pmr::map<EntityKey, ObjectLocation>;
using LedgerChanges = std::pmr::map<EntityKey, EntityValues>;
using LedgerGeneratedIds = std::pmr::map<EntityKey, Value>;
Result<Vector<EntityKey>, RuntimeError>
order_new_ledger_keys(const UserContext&, std::span<const EntityKey>, const LedgerChanges&);
LedgerObjectLocations ledger_object_locations(Memory, const GraphNode&);
RuntimeHookResult capture_ledger_trace_scopes(const EntityRuntimeState&, const GraphNode&);
RuntimeHookResult reject_cancelled_new_root(const EntityRuntimeState&, const EntityKey&);
bool can_preserve_loaded_relations(const EntityRuntimeState&,
                                   const EntityKey&,
                                   const EntityDescriptor&);
}

namespace detail {
template <Entity T>
Result<GraphNode, RuntimeError> extract_graph_node_from_entity(const UserContext& context,
                                                               T entity) {
    auto r = context.memory_resource();
    auto descriptor = T::entity_descriptor(r);
    Value::List loaded(r);
    for (const auto& property : descriptor.properties) {
        if (entity.is_field_loaded(property.name)) {
            loaded.emplace_back(property.name);
        }
    }
    auto dirty = detail::clone_in(r, entity.dirty_fields());
    auto original = detail::clone_in(r, entity.original_values());
    bool fresh = entity.is_new(), removed = entity.is_marked_as_delete();
    bool recovered = false;
    if constexpr (requires { entity.is_marked_as_recover(); }) {
        recovered = entity.is_marked_as_recover();
    }
    auto comment = detail::clone_in(r, entity.get_comment());
    auto* fields = entity.dynamic_field_values();
    auto dynamic_fields = fields ? detail::make_box<DynamicFieldValues>(r, *fields)
                                 : detail::ScopedBox<DynamicFieldValues>{};
    auto node =
        detail::graph_node_from_values(context, descriptor.name, std::move(entity).into_values());
    if (!node) {
        return node;
    }
    auto& out = node.value();
    out.values.fields.insert_or_assign(String("_loaded_fields", r), Value(r, loaded));
    out.dirty_fields = std::move(dirty);
    out.original_values = std::move(original);
    out.dynamic_fields = std::move(dynamic_fields);
    if (fresh) {
        out.operation = GraphOperation::Create;
    }
    if (removed) {
        out.operation = GraphOperation::Remove;
        out.relations.clear();
    }
    if (recovered) {
        out.operation = GraphOperation::Recover;
    }
    if (comment) {
        out.set_comment(*comment);
    }
    return node;
}
}

template <Entity T>
Result<GraphNode, RuntimeError> graph_node_from_entity(const UserContext& context, T entity) {
    if (entity.has_pending_dynamic_mutations()) {
        auto r = context.memory_resource();
        return Result<GraphNode, RuntimeError>::err(
            r,
            RuntimeError::dynamic_field(
                r,
                DynamicFieldError(
                    r, "DYNAMIC_FIELD_TRANSACTION_BINDING_REQUIRED", T::ENTITY_NAME)));
    }
    return detail::extract_graph_node_from_entity(context, std::move(entity));
}

}
