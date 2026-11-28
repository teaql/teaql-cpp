#include <teaql/runtime/checker.hpp>
#include <teaql/runtime/detail/checker_intent.hpp>
#include <teaql/runtime/entity_runtime.hpp>
#include <algorithm>

namespace teaql {
std::string_view check_object_status_name(CheckObjectStatus status) {
    constexpr std::array<std::string_view, 3> names{"create", "update", "unknown"};
    return names.at(std::size_t(status));
}

CheckObjectStatus check_object_status(const EntityValues& values) {
    if (const auto* explicit_status = values.get(check_object_status_field)) {
        if (auto* name = std::get_if<String>(&explicit_status->data)) {
            if (*name == "create") {
                return CheckObjectStatus::Create;
            }
            if (*name == "update") {
                return CheckObjectStatus::Update;
            }
        }
    }
    return detail::missing_or_untyped_null(values.mutation_values(), "id")
               ? CheckObjectStatus::Create
               : CheckObjectStatus::Update;
}

Value check_object_status_value(Memory r, CheckObjectStatus status) {
    return Value(r, check_object_status_name(status));
}

void mark_entity_status(EntityValues& values, CheckObjectStatus status) {
    auto r = values.memory_resource();
    values.insert_named(check_object_status_field, check_object_status_value(r, status));
}

void clear_entity_status(EntityValues& values) {
    (void)values.remove(check_object_status_field);
}

namespace detail {
bool checker_business_field(Memory resource,
                            const EntityDescriptor& descriptor,
                            std::string_view field,
                            std::span<const std::string_view> managed,
                            std::span<const std::string_view> custom) {
    auto name = canonical_field_from_storage(resource, descriptor, field);
    auto canonical = name ? std::string_view(name.value()) : field;
    return !canonical.starts_with('_') && canonical != "id" && canonical != "version" &&
           std::ranges::find(managed, canonical) == managed.end() &&
           std::ranges::find(custom, canonical) == custom.end();
}

bool CheckMutationState::has_effective_change(const EntityValues& values,
                                              const EntityDescriptor& descriptor,
                                              std::span<const std::string_view> managed,
                                              std::span<const std::string_view> custom) const {
    if (dynamic_changed) {
        return true;
    }
    auto changed = [&](std::string_view field) {
        if (!checker_business_field(values.memory_resource(), descriptor, field, managed, custom)) {
            return false;
        }
        if (!original) {
            return true;
        }
        auto prior = original->fields.find(field);
        const auto* next = values.get(field);
        if (prior == original->fields.end()) {
            return next != nullptr;
        }
        return !next || prior->second != *next;
    };
    if (dirty) {
        return std::ranges::any_of(*dirty, changed);
    }
    for (const auto& [field, value] : values.named_entries()) {
        if (changed(field)) {
            return true;
        }
    }
    return false;
}

std::optional<MutationValues>
checker_native_intent(Memory resource, std::optional<AnyRef> carrier, const EntityKey& key) {
    if (carrier) {
        if (const auto* state = carrier->get<EntityRuntimeState>()) {
            auto values = EntityRuntimeAccess::native_mutation_values_for(*state, key);
            if (!values || values->memory_resource() == resource) {
                return values;
            }
            return clone_in(resource, values);
        }
    }
    return {};
}

void checker_mapping_failure(const RuntimeError& error,
                             const ObjectLocation& location,
                             CheckResults& results) {
    results.emplace_back(CheckRule::InvalidType, location);
    results.back().with_message(error.to_string(results.get_allocator().resource()));
}

bool missing_or_untyped_null(const Record& values, std::string_view name) {
    auto found = values.find(name);
    return found == values.end() || std::holds_alternative<std::monostate>(found->second.data);
}

bool missing_or_untyped_null(const MutationValues& values, std::string_view name) {
    const auto* found = values.get(name);
    return !found || std::holds_alternative<std::monostate>(found->data);
}

std::optional<FieldSet> take_checker_fields(EntityValues& values, std::string_view name) {
    auto removed = values.remove(name);
    if (!removed) {
        return {};
    }
    std::optional<FieldSet> out;
    if (auto* list = std::get_if<Value::List>(&removed->data)) {
        out.emplace(values.memory_resource());
        for (const auto& field : *list) {
            if (auto* text = std::get_if<String>(&field.data)) {
                out->emplace(*text);
            }
        }
    }
    return out;
}
}

void Checker::required(const EntityValues& values,
                       std::string_view field,
                       const ObjectLocation& location,
                       CheckResults& results) const {
    if (detail::missing_or_untyped_null(values.mutation_values(), field)) {
        auto r = results.get_allocator().resource();
        auto path = detail::clone_in(r, location);
        path.member(field);
        results.emplace_back(CheckResult::required(r, std::move(path)));
    }
}

namespace {
void string_length(const EntityValues& values,
                   std::string_view field,
                   std::size_t limit,
                   const ObjectLocation& location,
                   CheckResults& results,
                   bool minimum) {
    const auto* found = values.get(field);
    if (!found) {
        return;
    }
    auto* text = std::get_if<String>(&found->data);
    if (!text) {
        return;
    }
    std::size_t length = 0;
    for (unsigned char byte : *text) {
        if ((byte & 0xc0) != 0x80) {
            ++length;
        }
    }
    if (minimum ? length < limit : length > limit) {
        auto r = results.get_allocator().resource();
        auto path = detail::clone_in(r, location);
        path.member(field);
        results.emplace_back(minimum ? CheckResult::min_str(r, std::move(path), limit, *text)
                                     : CheckResult::max_str(r, std::move(path), limit, *text));
    }
}
}

void Checker::min_string_length(const EntityValues& values,
                                std::string_view field,
                                std::size_t limit,
                                const ObjectLocation& location,
                                CheckResults& results) const {
    string_length(values, field, limit, location, results, true);
}

void Checker::max_string_length(const EntityValues& values,
                                std::string_view field,
                                std::size_t limit,
                                const ObjectLocation& location,
                                CheckResults& results) const {
    string_length(values, field, limit, location, results, false);
}
}
