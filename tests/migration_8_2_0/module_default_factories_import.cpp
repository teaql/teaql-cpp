#include <array>
#include <iostream>
#include <cstdint>
#include <map>
#include <memory_resource>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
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

    teaql::Value id_value() const {
        return teaql::Value(memory_resource(), std::uint64_t(7));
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
    using allocator_type = teaql::Allocator;

    Logic(std::allocator_arg_t, teaql::Allocator) {}

    void check_and_fix_typed(const teaql::UserContext&,
                             Entry& entry,
                             teaql::CheckObjectStatus,
                             const teaql::ObjectLocation&,
                             teaql::CheckResults&) const override {
        entry.name = "destination-owned";
    }
};

class Behavior final : public teaql::EntityDataServiceBehavior {
public:
    using allocator_type = teaql::Allocator;

    Behavior(std::allocator_arg_t, teaql::Allocator) {}

    mutable unsigned calls = 0;

    teaql::RuntimeHookResult
    before_select(teaql::Memory r, const teaql::UserContext&, teaql::SelectQuery&) const override {
        ++calls;
        return teaql::RuntimeHookResult::ok(r, {});
    }
};

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void verify(teaql::UserContext& user_context) {
    auto r = user_context.memory_resource();
    teaql::EntityValues values(std::allocator_arg, teaql::Allocator(r));
    values.insert_named("id", teaql::Value(r, std::uint64_t(7)));
    values.insert_named("name", teaql::Value(r, "old"));
    auto result = user_context.check_and_fix_values(Entry::ENTITY_NAME, values);
    require(bool(result), "The imported default Checker must execute");
    require(values.fields.find("name")->second.try_text() == "destination-owned",
            "The imported Checker must retain its actual changed value");
    auto behavior = user_context.entity_data_service_behavior(Entry::ENTITY_NAME);
    require(behavior.has_value(), "The imported default Behavior must exist");
    teaql::SelectQuery query(std::allocator_arg, teaql::Allocator(r), Entry::ENTITY_NAME);
    require(bool(behavior->get().before_select(r, user_context, query)),
            "The imported default Behavior must execute");
}
}

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto reference = user_context->make_ref<RuntimeModule>();
    user_context->get(reference)
        .entity_with_behavior_factory<Entry, Behavior>()
        .checker_factory<Entry, Logic>();
    auto copied = user_context->make_global<RuntimeModule>(user_context->get(reference));
    user_context.reset();
    auto next_user_context = global.make_user_context();
    auto rebound = next_user_context->rebind_global(copied);
    auto first = next_user_context->get(rebound).into_context(global);
    auto second = next_user_context->get(rebound).into_context(global);
    next_user_context->destroy(rebound);
    verify(*first);
    auto left = first->entity_data_service_behavior(Entry::ENTITY_NAME);
    auto right = second->entity_data_service_behavior(Entry::ENTITY_NAME);
    require(&left->get() != &right->get(),
            "Imported default resources must have independent owners");
    require(static_cast<const Behavior&>(left->get()).calls == 1 &&
                static_cast<const Behavior&>(right->get()).calls == 0,
            "Imported default resources must preserve independent state");
    first.reset();
    verify(*second);
    second.reset();
    next_user_context.reset();
    require(global.live_user_bytes() == 0,
            "Imported default factories must release every User block");
    std::cout << "Imported module factories retain destination ownership\n";
}
