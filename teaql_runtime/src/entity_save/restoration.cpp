#include <teaql/runtime/detail/save_restoration.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <bit>
#include <cmath>

namespace teaql::detail {
bool same_restoration_value(const Value& before, const Value& current) {
    if (before.is_null() && current.is_null()) {
        return true;
    }
    if (const auto* left = std::get_if<std::int64_t>(&before.data)) {
        if (const auto* right = std::get_if<std::uint64_t>(&current.data)) {
            return *left >= 0 && std::uint64_t(*left) == *right;
        }
    }
    if (const auto* left = std::get_if<std::uint64_t>(&before.data)) {
        if (const auto* right = std::get_if<std::int64_t>(&current.data)) {
            return *right >= 0 && *left == std::uint64_t(*right);
        }
    }
    if (const auto* left = std::get_if<double>(&before.data)) {
        if (const auto* right = std::get_if<double>(&current.data)) {
            return std::isfinite(*left) && std::isfinite(*right) &&
                   std::bit_cast<std::uint64_t>(*left) == std::bit_cast<std::uint64_t>(*right);
        }
    }
    if (const auto* left = std::get_if<Decimal>(&before.data)) {
        if (const auto* right = std::get_if<Decimal>(&current.data)) {
            return left->unpack() == right->unpack();
        }
    }
    if (const auto* left = std::get_if<Json>(&before.data)) {
        if (const auto* right = std::get_if<Json>(&current.data)) {
            return left->dump(before.memory_resource()) == right->dump(before.memory_resource());
        }
    }
    if (const auto* left = std::get_if<Value::Object>(&before.data)) {
        if (const auto* right = std::get_if<Value::Object>(&current.data)) {
            if (left->size() != right->size()) {
                return false;
            }
            for (const auto& [field, value] : *left) {
                auto found = right->find(field);
                if (found == right->end() || !same_restoration_value(value, found->second)) {
                    return false;
                }
            }
            return true;
        }
    }
    if (const auto* left = std::get_if<Value::List>(&before.data)) {
        if (const auto* right = std::get_if<Value::List>(&current.data)) {
            if (left->size() != right->size()) {
                return false;
            }
            for (std::size_t index = 0; index < left->size(); ++index) {
                if (!same_restoration_value((*left)[index], (*right)[index])) {
                    return false;
                }
            }
            return true;
        }
    }
    return before == current;
}

bool same_restoration_property(DataType type, const Value& before, const Value& current) {
    if (type == DataType::Timestamp) {
        auto integer_millis = [](const Value& value) -> std::optional<std::int64_t> {
            if (const auto* signed_value = std::get_if<std::int64_t>(&value.data)) {
                return *signed_value;
            }
            if (const auto* unsigned_value = std::get_if<std::uint64_t>(&value.data);
                unsigned_value && *unsigned_value <= std::uint64_t(INT64_MAX)) {
                return std::int64_t(*unsigned_value);
            }
            return {};
        };
        if (const auto* time = std::get_if<Timestamp>(&before.data)) {
            if (auto millis = integer_millis(current)) {
                return time->as_millis() == *millis;
            }
        }
        if (const auto* time = std::get_if<Timestamp>(&current.data)) {
            if (auto millis = integer_millis(before)) {
                return time->as_millis() == *millis;
            }
        }
    }
    return same_restoration_value(before, current);
}

namespace {
RuntimeHookResult
visit_restored(const UserContext& user_context, const EntityRuntimeState& root, GraphNode& node) {
    auto resource = user_context.memory_resource();
    if (node.operation == GraphOperation::Upsert) {
        if (const auto* id = node.id()) {
            EntityKey key(std::allocator_arg, Allocator(resource), node.entity, *id);
            auto original = EntityRuntimeAccess::original_values_for(root, key);
            auto version = original ? original->fields.find("version") : node.values.fields.end();
            if (!root.is_new(key) && !root.is_marked_as_delete(key) && original &&
                version != original->fields.end() && version->second.try_i64().value_or(0) > 0) {
                auto descriptor = user_context.require_entity(node.entity);
                if (!descriptor) {
                    return RuntimeHookResult::err(resource, std::move(descriptor).error());
                }
                const auto& model = descriptor.value().get();
                auto changes = root.current_change_set();
                if (auto found = changes.changes().find(key); found != changes.changes().end()) {
                    auto storage = storage_values_from_ledger(resource, model, found->second);
                    if (!storage) {
                        return RuntimeHookResult::err(resource, std::move(storage).error());
                    }
                    for (const auto& [field, value] : storage.value().fields) {
                        if (field == "id" || field == "version" || field.starts_with('_')) {
                            continue;
                        }
                        auto canonical = canonical_field_from_storage(resource, model, field);
                        if (!canonical) {
                            return RuntimeHookResult::err(resource, std::move(canonical).error());
                        }
                        if (!found->second.fields.contains(canonical.value())) {
                            continue;
                        }
                        const auto* property = model.find_property(field);
                        auto prior = original->fields.find(field);
                        if (property && prior != original->fields.end() &&
                            same_restoration_property(property->data_type, prior->second, value)) {
                            EntityRuntimeAccess::discard_restored_field(
                                root, key, canonical.value());
                            if (node.dirty_fields) {
                                node.dirty_fields->erase(field);
                                node.dirty_fields->erase(canonical.value());
                            }
                        }
                    }
                }
                bool unchanged = root.changed_field_names(key).empty() &&
                                 (!node.dirty_fields || node.dirty_fields->empty());
                for (const auto& property : model.properties) {
                    auto current = node.values.fields.find(property.name);
                    if (current == node.values.fields.end()) {
                        continue;
                    }
                    auto prior = original->fields.find(property.name);
                    if (prior == original->fields.end() ||
                        !same_restoration_property(
                            property.data_type, prior->second, current->second)) {
                        unchanged = false;
                        break;
                    }
                }
                if (unchanged) {
                    node.operation = GraphOperation::Reference;
                }
            }
        }
    }
    for (auto& [relation, children] : node.relations) {
        for (auto& child : children) {
            auto result = visit_restored(user_context, root, child);
            if (!result) {
                return result;
            }
        }
    }
    return RuntimeHookResult::ok(resource, {});
}
}

RuntimeHookResult prepare_restored_changes(const UserContext& user_context,
                                           const EntityRuntimeState& root,
                                           GraphNode& node) {
    auto resource = user_context.memory_resource();
    auto changes = root.current_change_set();
    // Admit the whole captured map before discarding any known-baseline edit.
    for (const auto& [key, values] : changes.changes()) {
        auto descriptor = user_context.require_entity(key.entity);
        if (!descriptor) {
            return RuntimeHookResult::err(resource, std::move(descriptor).error());
        }
        auto admitted = storage_values_from_ledger(resource, descriptor.value().get(), values);
        if (!admitted) {
            return RuntimeHookResult::err(resource, std::move(admitted).error());
        }
    }
    return visit_restored(user_context, root, node);
}

bool graph_is_unchanged(const GraphNode& node) noexcept {
    if (node.operation != GraphOperation::Reference) {
        return false;
    }
    for (const auto& [relation, children] : node.relations) {
        for (const auto& child : children) {
            if (!graph_is_unchanged(child)) {
                return false;
            }
        }
    }
    return true;
}
}
