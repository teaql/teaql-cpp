#include <cpp_checker_presentation.hpp>
#include <iostream>

using namespace teaql;
using namespace cpp_checker_presentation;

namespace {
void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class ExplicitChecker final : public Checker {
public:
    using allocator_type = Allocator;

    ExplicitChecker(std::allocator_arg_t, Allocator) {}

    mutable int entity_reads = 0;

    std::string_view entity() const override {
        ++entity_reads;
        return "Entry";
    }

    void check_and_fix(const UserContext&,
                       EntityValues&,
                       const ObjectLocation& location,
                       CheckResults& results) const override {
        auto r = results.get_allocator().resource();
        results.emplace_back(
            CheckResult::required(r, ObjectLocation(std::allocator_arg, Allocator(r), location))
                .with_message("explicit checker"));
    }
};

class ExplicitBehavior final : public EntityDataServiceBehavior {
public:
    using allocator_type = Allocator;

    ExplicitBehavior(std::allocator_arg_t, Allocator) {}

    RuntimeHookResult before_select(Memory r, const UserContext&, SelectQuery&) const override {
        return RuntimeHookResult::err(r, RuntimeError::behavior(r, "explicit behavior"));
    }
};

void verify(UserContext& user_context, bool explicit_resources) {
    auto r = user_context.memory_resource();
    EntityValues values(std::allocator_arg, Allocator(r));
    values.insert_named("id", Value(r, std::int64_t(1)));
    values.insert_named("document_id", Value(r, std::int64_t(1)));
    values.insert_named("version", Value(r, std::int64_t(1)));
    values.insert_named("note_text", Value(r, "valid memo"));
    values.insert_named("quantity", Value(r, std::int64_t(5)));
    auto checked = user_context.check_and_fix_values("Entry", values);
    require(bool(checked) != explicit_resources, "The last Checker registration must execute");
    if (explicit_resources) {
        require(checked.error().to_string(r).find("explicit checker") != String::npos,
                "The explicit Checker must preserve its actual finding");
    }
    auto behavior = user_context.entity_data_service_behavior("Entry");
    require(behavior.has_value(), "The Behavior registration must survive destination assembly");
    SelectQuery query(std::allocator_arg, Allocator(r), "Entry");
    auto selected = behavior->get().before_select(r, user_context, query);
    require(bool(selected) != explicit_resources, "The last Behavior registration must execute");
}

void destination_ownership(bool replace_explicit) {
    GlobalContext global;
    auto source_user_context = global.make_user_context();
    auto& configured = module(*source_user_context);
    if (replace_explicit) {
        auto& checker = source_user_context->make<ExplicitChecker>();
        configured.checker(*source_user_context, checker);
        require(checker.entity_reads == 1, "Registration reads the explicit Checker name once");
        configured.behavior(
            "Entry", *source_user_context, source_user_context->make<ExplicitBehavior>());
    }
    configured.checker_factory<Entry, EntryChecker>();
    configured.entity_with_behavior_factory<Entry, EntryBehavior>();
    auto copied = source_user_context->make_global<RuntimeModule>(configured);
    source_user_context.reset();
    auto next_user_context = global.make_user_context();
    auto rebound = next_user_context->rebind_global(copied);
    auto first = next_user_context->get(rebound).into_context(global);
    auto second = next_user_context->get(rebound).into_context(global);
    next_user_context->destroy(rebound);
    verify(*first, false);
    verify(*second, false);
    auto one = first->entity_data_service_behavior("Entry");
    auto two = second->entity_data_service_behavior("Entry");
    require(&one->get() != &two->get(), "Each receiving Context must own its default resources");
    first.reset();
    verify(*second, false);
    second.reset();
    next_user_context.reset();
    require(global.live_user_bytes() == 0, "Default factories must not retain closed User blocks");
}

void explicit_precedence() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& configured = module(*user_context);
    configured.checker_factory<Entry, EntryChecker>();
    configured.entity_with_behavior_factory<Entry, EntryBehavior>();
    auto& checker = global.make<ExplicitChecker>();
    configured.checker(global, checker);
    require(checker.entity_reads == 1, "Global Checker registration preserves one name callback");
    configured.behavior("Entry", global, global.make<ExplicitBehavior>());
    auto copied = user_context->make_global<RuntimeModule>(configured);
    user_context.reset();
    auto next_user_context = global.make_user_context();
    auto rebound = next_user_context->rebind_global(copied);
    next_user_context->get(rebound).apply_to(*next_user_context);
    next_user_context->destroy(rebound);
    verify(*next_user_context, true);
}

void borrowed_resources_remain_borrowed() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& configured = module(*user_context);
    configured.checker_factory<Entry, EntryChecker>();
    configured.entity_with_behavior_factory<Entry, EntryBehavior>();
    auto checker = user_context->make_ref<ExplicitChecker>();
    configured.checker(*user_context, checker);
    require(user_context->get(checker).entity_reads == 1,
            "Checked-reference registration preserves one name callback");
    configured.behavior("Entry", *user_context, user_context->make<ExplicitBehavior>());
    configured.apply_to(*user_context);
    verify(*user_context, true);
    bool rejected = false;
    try {
        (void)user_context->make_global<RuntimeModule>(configured);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "Explicit User borrows cannot acquire Global lifetime through a module copy");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    destination_ownership(false);
    destination_ownership(true);
    explicit_precedence();
    borrowed_resources_remain_borrowed();
    std::cout
        << "Default module resources use destination ownership and last-registration precedence\n";
}
