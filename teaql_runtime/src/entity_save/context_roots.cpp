#include <teaql/runtime/detail/context_roots.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <algorithm>

namespace teaql::detail {
namespace {
std::optional<std::uint64_t> root_id(const Value* value) {
    if (!value) {
        return {};
    }
    if (const auto* id = std::get_if<std::uint64_t>(&value->data)) {
        return *id;
    }
    if (const auto* id = std::get_if<std::int64_t>(&value->data); id && *id >= 0) {
        return static_cast<std::uint64_t>(*id);
    }
    return {};
}

const Value* field(const Record& values, std::string_view name) {
    auto found = values.find(name);
    return found == values.end() ? nullptr : &found->second;
}

bool contextual(const EntityDescriptor& descriptor) {
    return std::ranges::any_of(descriptor.properties, [](const auto& property) {
        return property.context_root_entity.has_value();
    });
}

ObjectLocation
append_location(Memory resource, const ObjectLocation& base, const ObjectLocation& path) {
    auto result = clone_in(resource, base);
    for (const auto& segment : path.segments()) {
        if (const auto* name = std::get_if<String>(&segment.data)) {
            result.member(*name);
            continue;
        }
        result.element(std::get<std::size_t>(segment.data));
    }
    return result;
}

std::optional<ObjectLocation> selected_error_location(const EntityRuntimeState* root,
                                                      const EntityKey* key,
                                                      const GraphNode& origin,
                                                      const ObjectLocation& base) {
    if (!root || !key || !origin.id()) {
        return {};
    }
    auto resource = base.memory_resource();
    EntityRuntimeState::Keys wanted(resource);
    wanted.emplace(*key);
    EntityKey origin_key(std::allocator_arg, Allocator(resource), origin.entity, *origin.id());
    auto locations = EntityRuntimeAccess::loaded_object_locations(*root, origin_key, wanted);
    auto selected = locations.find(*key);
    return selected == locations.end()
               ? std::optional<ObjectLocation>{}
               : std::optional<ObjectLocation>(append_location(resource, base, selected->second));
}

RuntimeHookResult visit(const UserContext& user_context,
                        const GraphNode& node,
                        const ObjectLocation& location,
                        const EntityRuntimeState* root,
                        EntityRuntimeState::Keys& checked,
                        const GraphNode& origin,
                        const ObjectLocation& base) {
    auto resource = user_context.memory_resource();
    if (node.operation != GraphOperation::Reference) {
        auto descriptor = user_context.require_entity(node.entity);
        if (!descriptor) {
            return RuntimeHookResult::err(resource, std::move(descriptor).error());
        }
        if (contextual(descriptor.value().get())) {
            std::optional<EntityKey> key;
            if (const auto* id = node.id()) {
                key.emplace(std::allocator_arg, Allocator(resource), node.entity, *id);
            }
            auto original = root && key ? EntityRuntimeAccess::original_values_for(*root, *key)
                                        : std::optional<EntitySnapshot>{};
            if (!original && node.original_values) {
                original.emplace(clone_in(resource, *node.original_values));
            }
            const bool cancelled =
                root && key && root->is_new(*key) && root->is_marked_as_delete(*key);
            if (!cancelled) {
                auto outcome =
                    validate_context_root_values(user_context,
                                                 descriptor.value().get(),
                                                 node.values,
                                                 original ? &*original : nullptr,
                                                 node.operation == GraphOperation::Create,
                                                 location);
                auto selected =
                    !outcome && outcome.error().kind() == RuntimeError::Kind::Check
                        ? selected_error_location(root, key ? &*key : nullptr, origin, base)
                        : std::optional<ObjectLocation>{};
                if (selected && *selected != location) {
                    outcome = validate_context_root_values(user_context,
                                                           descriptor.value().get(),
                                                           node.values,
                                                           original ? &*original : nullptr,
                                                           node.operation == GraphOperation::Create,
                                                           *selected);
                }
                if (!outcome) {
                    return outcome;
                }
            }
            if (key) {
                checked.emplace(*key);
            }
        }
    }
    for (const auto& [name, children] : node.relations) {
        for (std::size_t index = 0; index < children.size(); ++index) {
            auto next = clone_in(resource, location);
            next.member(name).element(index);
            auto outcome = visit(user_context, children[index], next, root, checked, origin, base);
            if (!outcome) {
                return outcome;
            }
        }
    }
    return RuntimeHookResult::ok(resource, {});
}
}

RuntimeHookResult validate_context_root_values(const UserContext& user_context,
                                               const EntityDescriptor& descriptor,
                                               const EntityValues& values,
                                               const EntitySnapshot* original,
                                               bool create,
                                               const ObjectLocation& location) {
    auto resource = user_context.memory_resource();
    CheckResults results(resource);
    for (const auto& property : descriptor.properties) {
        if (!property.context_root_entity) {
            continue;
        }
        auto name = canonical_field_from_storage(resource, descriptor, property.name);
        if (!name) {
            return RuntimeHookResult::err(resource, std::move(name).error());
        }
        auto at = clone_in(resource, location);
        at.member(name.value());
        auto active = user_context.require_active_root(*property.context_root_entity);
        if (!active) {
            CheckResult result(std::allocator_arg,
                               Allocator(resource),
                               CheckRule::ContextRootMissing,
                               std::move(at));
            result.with_entity_type(descriptor.name)
                .with_message(active.error().to_string(resource));
            results.emplace_back(std::move(result));
            continue;
        }
        const auto* current = field(values.fields, property.name);
        const auto* prior = original ? field(original->fields, property.name) : nullptr;
        if (!create && !prior) {
            CheckResult result(
                std::allocator_arg, Allocator(resource), CheckRule::InvalidType, std::move(at));
            result.with_entity_type(descriptor.name)
                .with_message("Load the modeled context-root field before mutating this object");
            results.emplace_back(std::move(result));
            continue;
        }
        const bool empty_create =
            create && (!current || std::holds_alternative<std::monostate>(current->data) ||
                       root_id(current) == 0);
        const bool current_matches = root_id(current) == active.value().get().id;
        const bool original_matches = create || root_id(prior) == active.value().get().id;
        if ((!empty_create && !current_matches) || !original_matches) {
            CheckResult result(std::allocator_arg,
                               Allocator(resource),
                               CheckRule::ContextRootMismatch,
                               std::move(at));
            result.with_entity_type(descriptor.name);
            results.emplace_back(std::move(result));
        }
    }
    if (results.empty()) {
        return RuntimeHookResult::ok(resource, {});
    }
    user_context.translate_check_results(results);
    return RuntimeHookResult::err(resource, RuntimeError::check(resource, std::move(results)));
}

RuntimeHookResult validate_context_roots(const UserContext& user_context,
                                         const GraphNode& node,
                                         const ObjectLocation& location,
                                         const EntityRuntimeState* root) {
    auto resource = user_context.memory_resource();
    EntityRuntimeState::Keys checked(resource);
    auto outcome = visit(user_context, node, location, root, checked, node, location);
    if (!outcome || !root) {
        return outcome;
    }
    const auto changes = root->current_change_set();
    EntityRuntimeState::Keys keys(resource);
    for (const auto& [key, values] : changes.changes()) {
        keys.emplace(key);
    }
    if (const auto* dynamic = changes.dynamic_changes()) {
        for (const auto& [key, values] : *dynamic) {
            keys.emplace(key);
        }
    }
    for (const auto& key : root->deleted_keys()) {
        keys.emplace(key);
    }
    for (const auto& key : root->new_keys()) {
        keys.emplace(key);
    }
    for (const auto& key : root->recovered_keys()) {
        keys.emplace(key);
    }
    auto locations = ledger_object_locations(resource, node);
    if (const auto* id = node.id()) {
        EntityRuntimeState::Keys missing(resource);
        for (const auto& key : keys) {
            if (!locations.contains(key)) {
                missing.emplace(key);
            }
        }
        EntityKey origin(std::allocator_arg, Allocator(resource), node.entity, *id);
        auto selected = EntityRuntimeAccess::loaded_object_locations(*root, origin, missing);
        for (auto& [key, path] : selected) {
            locations.insert_or_assign(key, clone_in(resource, path));
        }
    }
    for (const auto& key : keys) {
        if (checked.contains(key) || (root->is_new(key) && root->is_marked_as_delete(key))) {
            continue;
        }
        auto descriptor = user_context.require_entity(key.entity);
        if (!descriptor) {
            return RuntimeHookResult::err(resource, std::move(descriptor).error());
        }
        if (!contextual(descriptor.value().get())) {
            continue;
        }
        auto original = EntityRuntimeAccess::original_values_for(*root, key);
        EntityValues values(std::allocator_arg, Allocator(resource));
        if (original) {
            values.fields = clone_record(resource, original->fields);
        }
        if (auto pending = changes.changes().find(key); pending != changes.changes().end()) {
            auto storage =
                storage_values_from_ledger(resource, descriptor.value().get(), pending->second);
            if (!storage) {
                return RuntimeHookResult::err(resource, std::move(storage).error());
            }
            for (const auto& [name, value] : storage.value()) {
                values.fields.insert_or_assign(String(name, resource), Value(resource, value));
            }
        }
        auto at = locations.find(key);
        outcome = validate_context_root_values(user_context,
                                               descriptor.value().get(),
                                               values,
                                               original ? &*original : nullptr,
                                               root->is_new(key),
                                               at == locations.end() ? location : at->second);
        if (!outcome) {
            return outcome;
        }
    }
    return RuntimeHookResult::ok(resource, {});
}
}
