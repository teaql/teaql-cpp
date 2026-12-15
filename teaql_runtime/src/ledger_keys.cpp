#include <teaql/runtime/detail/ledger_keys.hpp>

namespace teaql::detail {
namespace {
RuntimeError mapping_error(Memory resource,
                           std::string_view message,
                           const EntityDescriptor& descriptor,
                           std::string_view field) {
    String text(message, resource);
    text += descriptor.name;
    text += '.';
    text += field;
    return RuntimeError::graph(resource, text);
}

Result<std::string_view, RuntimeError> writable_forward_relation(
    Memory resource, const EntityDescriptor& descriptor, const RelationDescriptor& relation) {
    using Output = Result<std::string_view, RuntimeError>;
    if (relation.many || relation.local_key == "id" || relation.foreign_key != "id" ||
        !descriptor.find_property(relation.local_key)) {
        return Output::err(
            resource,
            mapping_error(resource, "non-writable relation field ", descriptor, relation.name));
    }
    return Output::ok(resource, relation.local_key);
}
}

Result<String, RuntimeError> canonical_field_from_storage(Memory resource,
                                                          const EntityDescriptor& descriptor,
                                                          std::string_view field) {
    using Output = Result<String, RuntimeError>;
    if (const auto* relation = descriptor.find_relation(field)) {
        auto writable = writable_forward_relation(resource, descriptor, *relation);
        if (!writable) {
            return Output::err(resource, std::move(writable).error());
        }
        return Output::ok(resource, String(field, resource));
    }
    if (!descriptor.find_property(field)) {
        return Output::err(resource,
                           mapping_error(resource, "unknown storage field ", descriptor, field));
    }
    const RelationDescriptor* selected = nullptr;
    for (const auto& relation : descriptor.relations) {
        if (!relation.many && relation.local_key != "id" && relation.foreign_key == "id" &&
            relation.local_key == field) {
            if (selected) {
                return Output::err(
                    resource,
                    mapping_error(
                        resource, "ambiguous relation storage field ", descriptor, field));
            }
            selected = &relation;
        }
    }
    return Output::ok(resource,
                      String(selected ? std::string_view(selected->name) : field, resource));
}

Result<EntityValues, RuntimeError> storage_values_from_ledger(Memory resource,
                                                              const EntityDescriptor& descriptor,
                                                              const MutationValues& values) {
    using Output = Result<EntityValues, RuntimeError>;
    const auto* symbols = descriptor.symbols ? descriptor.symbols : values.symbols();
    EntityValues storage(
        std::allocator_arg,
        Allocator(resource),
        symbols ? MutationValues::indexed_with_capacity(resource, *symbols, values.len())
                : MutationValues(resource));
    for (const auto& [field, value] : values.named_entries()) {
        std::string_view name = field;
        if (!descriptor.find_property(field)) {
            const auto* relation = descriptor.find_relation(field);
            if (!relation) {
                return Output::err(
                    resource, mapping_error(resource, "unknown ledger field ", descriptor, field));
            }
            auto writable = writable_forward_relation(resource, descriptor, *relation);
            if (!writable) {
                return Output::err(resource, std::move(writable).error());
            }
            name = writable.value();
        }
        if (storage.insert_named(name, Value(resource, value))) {
            return Output::err(
                resource,
                mapping_error(resource, "duplicate ledger mapping for ", descriptor, name));
        }
    }
    return Output::ok(resource, std::move(storage));
}

Result<FieldSet, RuntimeError> storage_fields_from_ledger(Memory resource,
                                                          const EntityDescriptor& descriptor,
                                                          const FieldSet& fields) {
    using Output = Result<FieldSet, RuntimeError>;
    FieldSet storage(resource);
    for (const auto& field : fields) {
        std::string_view name = field;
        if (!descriptor.find_property(field)) {
            const auto resolve_storage_field = [&]() -> std::optional<Output> {
                if (const auto* relation = descriptor.find_relation(field)) {
                    auto writable = writable_forward_relation(resource, descriptor, *relation);
                    if (!writable) {
                        return Output::err(resource, std::move(writable).error());
                    }
                    name = writable.value();
                    return {};
                }
                if (!field.starts_with('#') || field.size() == 1) {
                    return Output::err(
                        resource,
                        mapping_error(resource, "unknown ledger field ", descriptor, field));
                }
                return {};
            };
            if (auto result = resolve_storage_field()) {
                return std::move(*result);
            }
        }
        if (!storage.emplace(name).second) {
            return Output::err(
                resource,
                mapping_error(resource, "duplicate ledger mapping for ", descriptor, name));
        }
    }
    return Output::ok(resource, std::move(storage));
}

namespace {
template <class Entries>
Result<MutationValues, RuntimeError>
canonical_from_entries(Memory resource, const EntityDescriptor& descriptor, const Entries& values) {
    using Output = Result<MutationValues, RuntimeError>;
    MutationValues canonical(resource);
    for (const auto& [field, value] : values) {
        auto name = canonical_field_from_storage(resource, descriptor, field);
        if (!name) {
            return Output::err(resource, std::move(name).error());
        }
        if (canonical.insert_named(name.value(), Value(resource, value))) {
            return Output::err(
                resource,
                mapping_error(resource, "duplicate canonical ledger field ", descriptor, field));
        }
    }
    return Output::ok(resource, std::move(canonical));
}
}

Result<MutationValues, RuntimeError> canonical_values_from_storage(
    Memory resource, const EntityDescriptor& descriptor, const Record& values) {
    return canonical_from_entries(resource, descriptor, values);
}

Result<MutationValues, RuntimeError> canonical_values_from_storage(
    Memory resource, const EntityDescriptor& descriptor, const MutationValues& values) {
    return canonical_from_entries(resource, descriptor, values.named_entries());
}

namespace {
Result<std::string_view, RuntimeError> checker_field_name(Memory resource,
                                                          const EntityDescriptor& descriptor,
                                                          std::string_view field,
                                                          bool canonical) {
    using Output = Result<std::string_view, RuntimeError>;
    std::optional<std::string_view> selected;
    for (const auto& relation : descriptor.relations) {
        if (relation.many || relation.local_key == "id" ||
            (field != relation.name && field != relation.local_key)) {
            continue;
        }
        auto writable = writable_forward_relation(resource, descriptor, relation);
        if (!writable) {
            return Output::err(resource, std::move(writable).error());
        }
        std::string_view target = canonical ? std::string_view(relation.name) : writable.value();
        if (selected && *selected != target) {
            return Output::err(
                resource, mapping_error(resource, "ambiguous checker field ", descriptor, field));
        }
        selected = target;
    }
    return Output::ok(resource, selected.value_or(field));
}

using RenamePlan = Vector<std::pair<String, String>>;

template <class Entries>
Result<RenamePlan, RuntimeError> checker_rename_plan(Memory resource,
                                                     const EntityDescriptor& descriptor,
                                                     const Entries& values,
                                                     bool canonical) {
    using Output = Result<RenamePlan, RuntimeError>;
    FieldSet targets(resource);
    RenamePlan changes(resource);
    for (const auto& [field, value] : values) {
        auto target = checker_field_name(resource, descriptor, field, canonical);
        if (!target) {
            return Output::err(resource, std::move(target).error());
        }
        if (!targets.emplace(target.value()).second) {
            return Output::err(
                resource,
                mapping_error(
                    resource, "duplicate checker mapping for ", descriptor, target.value()));
        }
        if (field != target.value()) {
            changes.emplace_back(String(field, resource), String(target.value(), resource));
        }
    }
    return Output::ok(resource, std::move(changes));
}

void apply_checker_rename_plan(Record& values, const RenamePlan& changes) {
    auto resource = values.get_allocator().resource();
    Vector<std::pair<String, Value>> moved(resource);
    moved.reserve(changes.size());
    for (const auto& [from, to] : changes) {
        auto node = values.extract(from);
        moved.emplace_back(String(to, resource), Value(resource, std::move(node.mapped())));
    }
    for (auto& [field, value] : moved) {
        values.emplace(std::move(field), std::move(value));
    }
}

void apply_checker_rename_plan(MutationValues& values, const RenamePlan& changes) {
    auto resource = values.memory_resource();
    Vector<std::pair<String, Value>> moved(resource);
    moved.reserve(changes.size());
    for (const auto& [from, to] : changes) {
        auto value = values.remove(from);
        moved.emplace_back(String(to, resource), Value(resource, std::move(*value)));
    }
    for (auto& [field, value] : moved) {
        values.insert_named(field, std::move(value));
    }
}
}

RuntimeHookResult
map_checker_values(const EntityDescriptor& descriptor, EntityValues& values, bool canonical) {
    auto resource = values.memory_resource();
    bool aliased = false;
    for (const auto& relation : descriptor.relations) {
        if (!relation.many && relation.local_key != "id" && relation.name != relation.local_key) {
            aliased = true;
            break;
        }
    }
    if (!aliased) {
        return RuntimeHookResult::ok(resource, {});
    }
    auto changes = checker_rename_plan(resource, descriptor, values.named_entries(), canonical);
    if (!changes) {
        return RuntimeHookResult::err(resource, std::move(changes).error());
    }
    std::optional<RenamePlan> originals;
    if (const auto* found = values.get("_original_values")) {
        if (const auto* original = std::get_if<Value::Object>(&found->data)) {
            auto plan = checker_rename_plan(resource, descriptor, *original, canonical);
            if (!plan) {
                return RuntimeHookResult::err(resource, std::move(plan).error());
            }
            originals.emplace(std::move(plan).value());
        }
    }
    // Validate every hint and snapshot before moving any caller-owned value.
    for (auto marker : {"_loaded_fields", "_dirty_fields"}) {
        const auto* found = values.get(marker);
        if (!found) {
            continue;
        }
        if (const auto* fields = std::get_if<Value::List>(&found->data)) {
            for (const auto& field : *fields) {
                if (const auto* text = std::get_if<String>(&field.data)) {
                    auto name = checker_field_name(resource, descriptor, *text, canonical);
                    if (!name) {
                        return RuntimeHookResult::err(resource, std::move(name).error());
                    }
                }
            }
        }
    }
    apply_checker_rename_plan(values.mutation_values(), changes.value());
    if (originals) {
        auto original = values.remove("_original_values");
        apply_checker_rename_plan(std::get<Value::Object>(original->data), *originals);
        values.insert_named("_original_values", std::move(*original));
    }
    for (auto marker : {"_loaded_fields", "_dirty_fields"}) {
        auto found = values.remove(marker);
        if (!found) {
            continue;
        }
        if (auto* fields = std::get_if<Value::List>(&found->data)) {
            for (auto& field : *fields) {
                if (auto* text = std::get_if<String>(&field.data)) {
                    auto name = checker_field_name(resource, descriptor, *text, canonical);
                    if (std::string_view(*text) != name.value()) {
                        *text = name.value();
                    }
                }
            }
        }
        values.insert_named(marker, std::move(*found));
    }
    return RuntimeHookResult::ok(resource, {});
}
}
