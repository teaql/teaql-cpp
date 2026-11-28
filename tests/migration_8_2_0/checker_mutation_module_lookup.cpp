#include <array>
#include <cstdint>
#include <map>
#include <memory_resource>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
import teaql_runtime;

namespace {
struct Entry : teaql::EntityDefaults<Entry> {
    using allocator_type = teaql::Allocator;
    static constexpr std::string_view ENTITY_NAME = "ModuleEntry";
    teaql::String name;

    Entry(std::allocator_arg_t, teaql::Allocator allocator) : name(allocator.resource()) {}

    Entry(std::allocator_arg_t, teaql::Allocator allocator, const Entry& other)
        : name(other.name, allocator.resource()) {}

    Entry(Entry&&) noexcept = default;

    teaql::Memory memory_resource() const {
        return name.get_allocator().resource();
    }

    static teaql::EntityDescriptor entity_descriptor(teaql::Memory memory) {
        teaql::EntityDescriptor descriptor(
            std::allocator_arg, teaql::Allocator(memory), ENTITY_NAME);
        descriptor.property("id", teaql::DataType::U64).id();
        descriptor.property("name", teaql::DataType::Text).not_null();
        return descriptor;
    }

    static teaql::Result<Entry, teaql::EntityError> from_compact_row(teaql::Memory memory,
                                                                     teaql::CompactRow row) {
        Entry entry(std::allocator_arg, teaql::Allocator(memory));
        if (auto* value = row.get("name")) {
            if (auto name = value->try_text()) {
                entry.name = *name;
            }
        }
        return teaql::Result<Entry, teaql::EntityError>::ok(memory, std::move(entry));
    }

    teaql::MutationValues into_values() && {
        auto memory = memory_resource();
        teaql::MutationValues values(memory);
        values.fields.emplace(teaql::String("id", memory), teaql::Value(memory, std::uint64_t(7)));
        values.fields.emplace(teaql::String("name", memory), teaql::Value(memory, name));
        return values;
    }
};

class Logic final : public teaql::TypedChecker<Entry> {
public:
    bool separate_fix_and_check() const override {
        return true;
    }

    std::span<const std::string_view> managed_context_fields() const override {
        static constexpr std::array<std::string_view, 1> fields{"name"};
        return fields;
    }

    void fix_typed(const teaql::UserContext&,
                   Entry& entry,
                   teaql::CheckObjectStatus,
                   const teaql::ObjectLocation&,
                   teaql::CheckResults&) const override {
        ++fixes;
        entry.name = "fixed";
    }

    void check_typed(const teaql::UserContext&,
                     const Entry&,
                     teaql::CheckObjectStatus,
                     const teaql::ObjectLocation&,
                     teaql::CheckResults&,
                     bool eligible) const override {
        ++checks;
        changed = eligible;
    }

    void check_and_fix_typed(const teaql::UserContext&,
                             Entry&,
                             teaql::CheckObjectStatus,
                             const teaql::ObjectLocation&,
                             teaql::CheckResults&) const override {
        ++legacy;
    }

    void check_fixed_values(const teaql::UserContext&,
                            const teaql::EntityValues&,
                            const teaql::ObjectLocation&,
                            teaql::CheckResults&) const override {
        ++finalized;
    }

    mutable unsigned fixes = 0, checks = 0, finalized = 0, legacy = 0;
    mutable bool changed = false;
};

static_assert(teaql::Entity<Entry>);
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& logic = global.make_resource<Logic>();
    auto& checker = user_context->make<teaql::TypedEntityChecker<Entry, Logic>>(global, logic);
    teaql::EntityValues values(std::allocator_arg, teaql::Allocator(memory));
    values.fields.emplace(teaql::String("id", memory), teaql::Value(memory, std::uint64_t(7)));
    values.fields.emplace(teaql::String("name", memory), teaql::Value(memory, "old"));
    teaql::CheckResults results(memory);
    auto location = teaql::ObjectLocation::root(memory);
    checker.check_and_fix_for_mutation(*user_context, values, location, results, false);
    if (logic.fixes != 0 || logic.checks != 1 || logic.changed || logic.finalized != 1) {
        return 1;
    }
    checker.check_and_fix_for_mutation(*user_context, values, location, results, true);
    if (logic.fixes != 1 || logic.checks != 2 || !logic.changed || logic.finalized != 2 ||
        values.fields.find("name")->second.try_text() != "fixed") {
        return 2;
    }
    teaql::mark_entity_status(values, teaql::CheckObjectStatus::Create);
    checker.check_and_fix_for_mutation(*user_context, values, location, results, false);
    return logic.fixes == 2 && logic.checks == 3 && logic.changed && logic.finalized == 3 &&
                   logic.legacy == 0 && checker.managed_context_fields().size() == 1 &&
                   results.empty()
               ? 0
               : 3;
}
