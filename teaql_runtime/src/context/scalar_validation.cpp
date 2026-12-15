#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <algorithm>
#include <cmath>

namespace teaql {
namespace {
void invalid_type(Memory resource,
                  std::string_view entity,
                  std::string_view field,
                  const ObjectLocation& location,
                  std::string_view expected,
                  CheckResults& results) {
    auto path = detail::clone_in(resource, location);
    path.member(field);
    if (std::ranges::any_of(results, [&](const auto& result) {
            return result.rule == CheckRule::InvalidType && result.location == path;
        })) {
        return;
    }
    String message("invalid field ", resource);
    message += field;
    message += ": expected ";
    message += expected;
    CheckResult result(
        std::allocator_arg, Allocator(resource), CheckRule::InvalidType, std::move(path));
    result.with_entity_type(entity).with_message(message);
    results.emplace_back(std::move(result));
}
}

void UserContext::collect_boolean_property_results(std::string_view name,
                                                   const MutationValues& values,
                                                   const ObjectLocation& location,
                                                   CheckResults& results) const {
    const auto* descriptor = entity(name);
    if (!descriptor) {
        return;
    }
    for (const auto& property : descriptor->properties) {
        if (property.data_type != DataType::Bool) {
            continue;
        }
        auto canonical = detail::canonical_field_from_storage(
            results.get_allocator().resource(), *descriptor, property.name);
        auto field =
            canonical ? std::string_view(canonical.value()) : std::string_view(property.name);
        const auto* found = values.get(field);
        if (!found && field != property.name) {
            found = values.get(property.name);
        }
        if (!found || found->is_null() || found->try_bool()) {
            continue;
        }
        invalid_type(results.get_allocator().resource(), name, field, location, "Bool", results);
    }
}

void UserContext::collect_numeric_property_results(std::string_view name,
                                                   const MutationValues& values,
                                                   const ObjectLocation& location,
                                                   CheckResults& results,
                                                   bool sql_nulls) const {
    const auto* descriptor = entity(name);
    if (!descriptor) {
        return;
    }
    for (const auto& property : descriptor->properties) {
        auto canonical = detail::canonical_field_from_storage(
            results.get_allocator().resource(), *descriptor, property.name);
        auto field =
            canonical ? std::string_view(canonical.value()) : std::string_view(property.name);
        const auto* found = values.get(field);
        if (!found && field != property.name) {
            found = values.get(property.name);
        }
        if (!found) {
            continue;
        }
        const auto& value = *found;
        if (std::holds_alternative<std::monostate>(value.data) || (sql_nulls && value.is_null())) {
            continue;
        }
        std::string_view expected;
        switch (property.data_type) {
        case DataType::I64: {
            const auto describe_expected_type = [&]() {
                if (property.is_int32 && !value.try_i32()) {
                    expected = "an exact signed 32-bit Integer";
                    return;
                }
                if (!value.try_i64()) {
                    expected = "an exact signed 64-bit integer";
                }
            };
            describe_expected_type();
            break;
        }
        case DataType::U64:
            if (!value.try_u64()) {
                expected = "an exact unsigned 64-bit integer";
            }
            break;
        case DataType::F64:
            if (const auto* number = std::get_if<double>(&value.data);
                number && !std::isfinite(*number)) {
                expected = "a finite Float/Double number";
            }
            break;
        default:
            break;
        }
        if (!expected.empty()) {
            invalid_type(
                results.get_allocator().resource(), name, field, location, expected, results);
        }
    }
}

RuntimeHookResult UserContext::validate_final_plan_scalars(std::string_view name,
                                                           const MutationValues& values) const {
    auto resource = memory_resource();
    CheckResults results(resource);
    auto location = ObjectLocation::root(resource);
    collect_boolean_property_results(name, values, location, results);
    // Typed SQL nulls remain null at this boundary. Borrow the caller's sparse
    // values without materializing the compatibility map or repeating custom Fix.
    collect_numeric_property_results(name, values, location, results, true);
    if (results.empty()) {
        return RuntimeHookResult::ok(resource, {});
    }
    translate_check_results(results);
    return RuntimeHookResult::err(resource, RuntimeError::check(resource, std::move(results)));
}
}
