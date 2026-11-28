#include <teaql/runtime/detail/data_service/entity_service.hpp>

namespace teaql::detail {
namespace {
template <class Entries>
void collect_mapped_fields(Memory r,
                           SqlIntentRedactions& redactions,
                           const EntityDescriptor& descriptor,
                           const Entries& fields) {
    SqlLogContext log(r);
    log.generated_sql = true;
    log.parameter_policies.resize(1);
    for (const auto& [name, value] : fields) {
        if (!descriptor.property_by_name(name)) {
            continue;
        }
        if (auto* id = descriptor.id_property(); id && id->name == name) {
            continue;
        }
        if (auto* version = descriptor.version_property(); version && version->name == name) {
            continue;
        }
        log.parameter_policies[0] = SqlIntentRedactions::field_policy(descriptor, name);
        redactions.extend(SqlIntentRedactions::from_bindings(r, log, std::span(&value, 1), ""));
    }
}
}

Result<SqlIntentRedactions, RuntimeError> graph_plan_privacy(const UserContext& context,
                                                             const GraphMutationPlan& plan) {
    auto r = context.memory_resource();
    using R = Result<SqlIntentRedactions, RuntimeError>;
    SqlIntentRedactions redactions(r);
    for (const auto& batch : plan.batches) {
        auto descriptor = context.require_entity(batch.entity);
        if (!descriptor) {
            return R::err(r, std::move(descriptor).error());
        }
        for (const auto& item : batch.items) {
            collect_mapped_fields(
                r, redactions, descriptor.value().get(), item.values.named_entries());
            if (item.old_values) {
                collect_mapped_fields(
                    r, redactions, descriptor.value().get(), item.old_values->fields);
            }
        }
    }
    return R::ok(r, std::move(redactions));
}

Result<SqlIntentRedactions, RuntimeError> entity_ledger_privacy(const UserContext& context,
                                                                const EntityRuntimeState& root) {
    auto changes = root.current_change_set(context.memory_resource());
    return entity_ledger_privacy_from(context, root, changes);
}

Result<SqlIntentRedactions, RuntimeError> entity_ledger_privacy_from(
    const UserContext& context, const EntityRuntimeState& root, const EntityChangeSet& changes) {
    auto r = context.memory_resource();
    using R = Result<SqlIntentRedactions, RuntimeError>;
    auto keys = root.deleted_keys();
    for (const auto& key : root.recovered_keys()) {
        keys.emplace(key);
    }
    for (const auto& [key, values] : changes.changes()) {
        keys.emplace(key);
    }
    if (const auto* dynamic = changes.dynamic_changes()) {
        for (const auto& [key, values] : *dynamic) {
            keys.emplace(key);
        }
    }
    SqlIntentRedactions redactions(r);
    for (const auto& key : keys) {
        auto descriptor = context.require_entity(key.entity);
        if (!descriptor) {
            return R::err(r, std::move(descriptor).error());
        }
        const auto* original = EntityRuntimeAccess::original_values_borrow(root, key);
        auto current = changes.changes().find(key);
        if (original) {
            collect_mapped_fields(r, redactions, descriptor.value().get(), original->fields);
        }
        if (current != changes.changes().end()) {
            collect_mapped_fields(
                r, redactions, descriptor.value().get(), current->second.named_entries());
        }
        if (const auto* dynamic = changes.dynamic_changes()) {
            auto found = dynamic->find(key);
            if (found != dynamic->end()) {
                SqlLogContext log(r);
                log.generated_sql = true;
                log.parameter_policies.assign(1, SqlParameterLogPolicy::Unknown);
                auto capture = [&](const Value& value) {
                    redactions.extend(
                        SqlIntentRedactions::from_bindings(r, log, std::span(&value, 1), ""));
                };
                for (const auto& [code, mutation] : found->second) {
                    if (const auto* value = mutation.value()) {
                        capture(*value);
                    }
                }
                if (const auto* originals = EntityRuntimeAccess::dynamic_originals(changes, key)) {
                    for (const auto& [code, value] : *originals) {
                        if (value) {
                            capture(*value);
                        }
                    }
                }
            }
        }
    }
    return R::ok(r, std::move(redactions));
}
}
