#include "runtime_mutation_fixture.hpp"
#include "indexed_mutation_values_observer_std.hpp"
#include <teaql/runtime/entity_runtime_debug.hpp>
#include "indexed_ledger_observer.hpp"
#include <cstdio>

namespace {
using namespace teaql;
namespace f = indexed_ledger_fixture;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class DenyPolicy final : public MutationPolicy {
public:
    mutable unsigned calls = 0;

    MutationPolicyIdentity identity(Memory r) const override {
        return MutationPolicyIdentity(std::allocator_arg, Allocator(r), "deny", "1", "all");
    }

    MutationDecision review(Memory r, const UserContext&, const MutationPlan&) const override {
        ++calls;
        return MutationDecision::deny(r, "DENIED", "No write is authorized", {});
    }
};

void admission(std::string_view action) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(r), "Item");
    descriptor.with_symbols(f::a);
    descriptor.property("id", DataType::U64).id();
    descriptor.property("quantity", DataType::I64);
    descriptor.property("version", DataType::I64).version();
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    user_context->disable_sql_log();
    auto& policy = user_context->make_resource<DenyPolicy>();
    auto* owner = &detail::resource_arena(r);
    auto registry = user_context->make_ref<FunctionMutationPolicyRegistry>(
        [&policy, owner](Memory destination,
                         std::string_view) -> std::optional<MutationPolicyBorrow> {
            return MutationPolicyBorrow(std::allocator_arg, Allocator(destination), policy, *owner);
        });
    user_context->set_mutation_policy_registry(registry);
    auto& calls = user_context->make<mutation_fixture::State>();
    auto& executor = user_context->make_resource<mutation_fixture::Executor>(calls);
    auto& service = EntityDataService<mutation_fixture::Executor>::for_executor(
        *user_context, "Item", *user_context, executor);
    auto& root = user_context->make<EntityRuntimeState>();
    root.set_comment(
        "Reject an unregistered generated model before customer Policy or provider access");
    auto key = EntityKey::for_type<f::TypeB>(r, std::uint64_t{7});
    if (action == "assignment" || action == "named_first") {
        if (action == "named_first") {
            EntityKey named(std::allocator_arg, Allocator(r), "Item", Value(r, std::uint64_t{7}));
            root.set(named, "quantity", Value(r, std::int64_t{1}));
        }
        root.set_slot(key, f::b, FieldSlot{3}, Value(r, std::int64_t{2}));
    } else if (action == "new") {
        root.mark_as_new(key);
    } else if (action == "delete") {
        root.mark_as_delete(key);
    } else if (action == "recover") {
        root.mark_as_recover(key);
    } else {
        throw std::invalid_argument("Unknown admission contract");
    }
    root.set_original_version(key, action == "recover" ? -6 : 6);
    auto before = debug_string(r, root);
    auto& locations = user_context->make<detail::LedgerObjectLocations>();
    const auto& result =
        detail::EntityDataServiceAccess::execute_ledger_plan_internal(service, root, locations)
            .wait();
    check(!result && result.error().runtime_error().kind() == RuntimeError::Kind::Graph &&
              result.error().runtime_error().to_string(r).find(
                  "generated symbol model is not registered for Item") != String::npos,
          "The specific generated-model admission error must take precedence");
    check(policy.calls == 0 && calls.requests.empty() && calls.queries.empty() &&
              calls.events.empty(),
          "Foreign assignments and lifecycle intentions reject before Policy/provider access");
    check(debug_string(r, root) == before,
          "Rejected execution preserves all pending source intent");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select a model-admission contract");
        admission(argv[1]);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
