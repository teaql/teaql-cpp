#include <algorithm>
#include <array>
#include "indexed_mutation_values_observer_std.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <memory_resource>
#include <new>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#ifdef TEAQL_FINALIZED_CONSUMERS_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/data_service/entity_service.hpp>
#include <teaql/runtime/mutation_policy_debug.hpp>
#endif
#include "finalized_consumers_fixture.hpp"
#include "indexed_ledger_allocations.hpp"

namespace {
using namespace teaql;
namespace f = finalized_consumers_fixture;

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void checker() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    f::install_metadata(*user_context);
    const auto factories_before = f::Item::context_factory_calls;
    for (auto action : {"keep", "fix", "reject", "throw"}) {
        auto& logic = user_context->make_resource<f::Logic>(action);
        auto& adapter = user_context->make_resource<TypedEntityChecker<f::Item, f::Logic>>(
            *user_context, logic);
        for (unsigned mode = 0; mode != 3; ++mode) {
            auto values = f::input(memory);
            if (mode == 1) {
                values.insert_named("display_name", Value(memory));
            } else if (mode == 2) {
                values.insert_named("display_name", Value(memory, "before"));
            }
            const auto fix_before = logic.fix_calls;
            CheckResults results(memory);
            bool threw = false;
            try {
                adapter.check_and_fix(*user_context, values, ObjectLocation::root(memory), results);
            } catch (const std::runtime_error& error) {
                threw = std::string_view(error.what()) == "Customer Fix failed";
            }
            check(threw == (mode != 0 && std::string_view(action) == "throw"),
                  "Only eligible customer Fix throws");
            check(logic.fix_calls - fix_before == (mode != 0),
                  "Sparse id-only checks do not invent business intent");
            check(values.symbols() == f::Item::symbols(),
                  "Typed reconstruction and success/failure retain the generated dictionary");
            if (!threw) {
                check(logic.finalized_bound, "The finalized model check receives indexed values");
            }
            if (std::string_view(action) == "fix" && mode != 0) {
                check(values.get("display_name")->try_text() == "fixed",
                      "Only an actual typed repair overlays sparse input");
            } else {
                check(values.contains_key("display_name") == (mode != 0),
                      "Absent and explicit NULL survive reconstruction independently");
                if (mode == 1) {
                    check(values.get("display_name")->is_null(), "Explicit NULL remains NULL");
                }
            }
        }
    }
    check(f::Item::context_factory_calls == factories_before + 1,
          "Typed Checker uses one trusted Context-aware metadata prototype per User");
}

#ifndef TEAQL_FINALIZED_CONSUMERS_MODULE
void aliases() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto configured = f::Item::entity_descriptor(memory);
    auto& relation = configured.relation("customer", "Customer");
    relation.local_key = "customer_id";
    relation.foreign_key = "id";
    const auto descriptor = std::move(configured);
    auto values = EntityValues::indexed(memory, *f::Item::symbols());
    values.insert_named("customer", Value(memory, std::uint64_t{17}));
    Value::List fields(memory);
    fields.emplace_back("customer");
    values.insert_named("_dirty_fields", Value(memory, std::move(fields)));
    auto mapped = detail::map_checker_values(descriptor, values, false);
    check(mapped && values.symbols() == f::Item::symbols() &&
              values.get("customer_id")->try_u64() == 17 && !values.get("customer"),
          "Native alias mapping preserves indexed ownership");
    check(detail::map_checker_values(descriptor, values, true) &&
              values.symbols() == f::Item::symbols() && values.get("customer")->try_u64() == 17 &&
              values.get("_dirty_fields")->as_list()->front().try_text() == "customer",
          "Canonical alias/hint restoration preserves the same dictionary");
    values.insert_named("customer_id", Value(memory, std::uint64_t{17}));
    auto before = values.into_mutation_values(memory);
    check(!detail::map_checker_values(descriptor, values, true) &&
              values.mutation_values() == before && values.symbols() == f::Item::symbols(),
          "Even equal-value alias collisions reject before caller mutation");
}

#endif

void plans() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    f::install_metadata(*user_context);
    auto values = MutationValues::indexed(memory, *f::Item::symbols());
    values.insert_named("id", Value(memory, std::uint64_t{1}));
    values.insert_named("version", Value(memory, std::int64_t{3}));
    values.insert_named("display_name", Value(memory));
    auto& graph = user_context->make<GraphMutationPlan>();
    graph.planned_root.emplace(std::allocator_arg, Allocator(memory), "Item");
    graph.planned_root->set_comment("Review exact sparse fields before persistence");
    Vector<String> fields(memory);
    fields.emplace_back("display_name");
    fields.emplace_back("missing");
    graph.push("Item", GraphMutationKind::Create, values, fields);
    graph.push("Item", GraphMutationKind::Update, values, fields);
    graph.push("Item", GraphMutationKind::Delete, values, fields);
    auto plan = detail::graph_policy_plan(*user_context, graph);
    check(plan && plan.value().operations.size() == 3, "Three governed graph operations");
    const auto& operations = plan.value().operations;
    check(operations[0].changed_values.symbols() == f::Item::symbols() &&
              operations[0].changed_values.len() == 3 &&
              operations[1].changed_values.symbols() == f::Item::symbols() &&
              operations[1].changed_values.len() == 1 &&
              operations[1].changed_values.get("display_name")->is_null() &&
              operations[2].changed_values.is_empty() && !operations[2].changed_values.symbols(),
          "Graph Create/Update/Delete preserve source binding and exact selection");
    auto& root = user_context->make<EntityRuntimeState>();
    const auto key = EntityKey::for_type<f::Item>(memory, std::uint64_t{1});
    root.set(key, "display_name", Value(memory, "reviewed"));
    root.set_original_version(key, 3);
    root.set_comment("Review one frozen change set");
    auto frozen = user_context->make_ref<EntityChangeSet>(root.current_change_set(memory));
    root.set(key, "display_name", Value(memory, "later mutable intent"));
    auto ledger = detail::ledger_policy_plan_from(
        *user_context, *graph.planned_root, root, user_context->get(frozen));
    check(
        ledger && ledger.value().operations.size() == 1 &&
            ledger.value().operations[0].changed_values.symbols() == f::Item::symbols() &&
            ledger.value().operations[0].changed_values.get("display_name")->try_text() ==
                "reviewed",
        "Policy projection borrows the selected frozen snapshot instead of recapturing live fields");
    MutationPlan retained(std::allocator_arg, Allocator(global.memory_resource()), ledger.value());
    const auto& retained_values = retained.operations.front().changed_values;
    check(retained_values.symbols() == f::Item::symbols() &&
              retained_values.get("display_name")->memory_resource() == global.memory_resource(),
          "Explicit destination copies retain layout and deeply copy dynamic values");
}

void borrowing() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    f::install_metadata(*user_context);
    auto& root = user_context->make<EntityRuntimeState>();
    auto key = EntityKey::for_type<f::Item>(memory, std::uint64_t{1});
    Record original(memory);
    original.emplace(String("id", memory), Value(memory, std::uint64_t{1}));
    original.emplace(String("display_name", memory), Value(memory, "original sensitive value"));
    root.set_original_compact_row("Item",
                                  CompactRow(std::allocator_arg, Allocator(memory), original));
    const auto* first = detail::EntityRuntimeAccess::original_values_borrow(root, key);
    check(first && first->fields.at(String("display_name", memory)).try_text() ==
                       "original sensitive value",
          "Original snapshot values are available as a readonly scoped borrow");
    unsigned matches = 0;
    {
        indexed_ledger_allocations::Measurement measurement;
        for (unsigned index = 0; index != 1000; ++index) {
            const auto* next = detail::EntityRuntimeAccess::original_values_borrow(root, key);
            matches += next == first;
        }
    }
    check(matches == 1000 && indexed_ledger_allocations::calls == 0,
          "Warmed original-snapshot borrows avoid deep copies and allocations");
    auto changed = MutationValues::indexed_with_capacity(memory, *f::Item::symbols(), 1);
    changed.insert_named("display_name", Value(memory, "reviewed sensitive value"));
    unsigned reads = 0;
    {
        indexed_ledger_allocations::Measurement measurement;
        for (unsigned index = 0; index != 1000; ++index) {
            for (const auto& [name, value] : changed.named_entries()) {
                reads += name == "display_name" && value.try_text() == "reviewed sensitive value";
            }
        }
    }
    check(reads == 1000 && indexed_ledger_allocations::calls == 0 &&
              changed.symbols() == f::Item::symbols(),
          "Borrowed finalized field enumeration does not materialize a named compatibility map");
}

#ifndef TEAQL_FINALIZED_CONSUMERS_MODULE
void privacy() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    auto descriptor = f::Item::entity_descriptor(memory);
    descriptor.mask_fields({"display_name"});
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    auto& root = user_context->make<EntityRuntimeState>();
    auto key = EntityKey::for_type<f::Item>(memory, std::uint64_t{1});
    Record original(memory);
    original.emplace(String("id", memory), Value(memory, std::uint64_t{1}));
    original.emplace(String("display_name", memory), Value(memory, "original masked value"));
    root.set_original_compact_row("Item",
                                  CompactRow(std::allocator_arg, Allocator(memory), original));
    root.set(key, "display_name", Value(memory, "reviewed masked value"));
    auto captured = user_context->make_ref<EntityChangeSet>(root.current_change_set(memory));
    root.set(key, "display_name", Value(memory, "later unreviewed value"));
    const auto& changes = user_context->get(captured);
    auto actual = detail::entity_ledger_privacy_from(*user_context, root, changes);
    SqlLogContext log(memory);
    log.generated_sql = true;
    const auto* registered = user_context->entity("Item");
    log.parameter_policies.assign(2,
                                  SqlIntentRedactions::field_policy(*registered, "display_name"));
    Vector<Value> values(memory);
    values.emplace_back("original masked value");
    values.emplace_back("reviewed masked value");
    auto expected = SqlIntentRedactions::from_bindings(memory, log, values, "");
    check(actual && actual.value() == expected &&
              changes.changes().at(key).symbols() == f::Item::symbols(),
          "Borrowed privacy retains original and reviewed secrets without recapturing live fields");
    Vector<String> secrets(memory);
    actual.value().extend_secrets(false, secrets);
    check(std::ranges::find(secrets, "original masked value") != secrets.end() &&
              std::ranges::find(secrets, "reviewed masked value") != secrets.end() &&
              std::ranges::find(secrets, "later unreviewed value") == secrets.end(),
          "Privacy classifies only the finalized values and immutable original snapshot");

    GraphMutationPlan graph(std::allocator_arg, Allocator(memory));
    auto current = MutationValues::indexed(memory, *f::Item::symbols());
    current.insert_named("display_name", Value(memory, "reviewed masked value"));
    std::optional<EntitySnapshot> old;
    old.emplace(std::allocator_arg, Allocator(memory), original);
    graph.push("Item", GraphMutationKind::Update, current, {}, nullptr, old);
    graph.rebuild_batches();
    auto graph_privacy = detail::graph_plan_privacy(*user_context, graph);
    std::reverse(values.begin(), values.end());
    auto graph_expected = SqlIntentRedactions::from_bindings(memory, log, values, "");
    check(
        graph_privacy && graph_privacy.value() == graph_expected &&
            graph.batches.front().items.front().values.symbols() == f::Item::symbols(),
        "Graph privacy preserves indexed values and the established current/original classification order");
}

#endif

void preflight() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& root = user_context->make<EntityRuntimeState>();
    auto key = EntityKey::for_type<f::Item>(memory, std::uint64_t{1});
    root.set(key, "display_name", Value(memory, "A borrowed original value"));
    auto& shared = user_context->make<EntityRuntimeState>(root);
    const Value* first = nullptr;
    auto warm = [&](const auto& view) {
        first = view.changes().changes().at(key).get("display_name");
    };
    detail::EntityRuntimeAccess::with_preflight_view(root, warm);
    unsigned reads = 0;
    auto read = [&](const auto& view) {
        reads += view.changes().changes().at(key).get("display_name") == first;
    };
    {
        indexed_ledger_allocations::Measurement measurement;
        for (unsigned index = 0; index != 1000; ++index) {
            detail::EntityRuntimeAccess::with_preflight_view(root, read);
        }
    }
    check(reads == 1000 && indexed_ledger_allocations::calls == 0,
          "Warmed preflight views borrow ledger values without copying or allocation");
    unsigned rejected = 0;
    auto inspect = [&](const auto& view) {
        auto reject = [&](auto&& mutation) {
            try {
                mutation();
            } catch (const std::logic_error&) {
                ++rejected;
            }
        };
        reject([&] {
            root.set(key, "display_name", Value(memory, "forbidden"));
        });
        reject([&] {
            shared.clear_committed();
        });
        reject([&] {
            root.mark_as_delete(key);
        });
        reject([&] {
            root.push_change_set();
        });
        check(view.changes().changes().at(key).get("display_name") == first,
              "Rejected writes cannot invalidate the borrowed view");
        throw std::runtime_error("Leave the preflight callback");
    };
    bool threw = false;
    try {
        detail::EntityRuntimeAccess::with_preflight_view(root, inspect);
    } catch (const std::runtime_error& error) {
        threw = std::string_view(error.what()) == "Leave the preflight callback";
    }
    check(rejected == 4 && threw, "Shared ledger writes reject during a preflight callback");
    root.set(key, "display_name", Value(memory, "After callback release"));
    check(root.get(key, "display_name")->try_text() == "After callback release",
          "Unwinding releases the borrowed preflight scope");
}

void lifetime() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& source = user_context->make<EntityRuntimeState>();
    {
        Record values(memory);
        values.emplace(String("id", memory), Value(memory, std::uint64_t{1}));
        values.emplace(String("display_name", memory),
                       Value(memory, "An explicitly retained original value"));
        source.set_original_compact_row("Item",
                                        CompactRow(std::allocator_arg, Allocator(memory), values));
    }
    std::optional<EntityRuntimeState> escaped;
    escaped.emplace(std::allocator_arg, Allocator(memory), source);
    auto& retained = global.make<EntityRuntimeState>(source);
    EntityKey key(std::allocator_arg,
                  Allocator(global.memory_resource()),
                  "Item",
                  Value(global.memory_resource(), std::uint64_t{1}));
    user_context.reset();
    unsigned rejected = 0;
    try {
        (void)detail::EntityRuntimeAccess::original_values_borrow(*escaped, key);
    } catch (const ReferenceError&) {
        ++rejected;
    }
    try {
        (void)detail::EntityRuntimeAccess::original_values_for(*escaped, key);
    } catch (const ReferenceError&) {
        ++rejected;
    }
    bool visited = false;
    auto visit = [&](const auto&) {
        visited = true;
    };
    try {
        detail::EntityRuntimeAccess::with_preflight_view(*escaped, visit);
    } catch (const ReferenceError&) {
        ++rejected;
    }
    const auto* original = detail::EntityRuntimeAccess::original_values_borrow(retained, key);
    check(rejected == 3 && !visited && original &&
              original->memory_resource() == global.memory_resource() &&
              original->fields.at(String("display_name", global.memory_resource())).try_text() ==
                  "An explicitly retained original value",
          "Checked snapshot access rejects deleted User storage; explicit Global copies survive");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select a finalized-consumer contract");
        const std::string_view contract(argv[1]);
        if (contract == "checker") {
            checker();
#ifndef TEAQL_FINALIZED_CONSUMERS_MODULE
        } else if (contract == "aliases") {
            aliases();
#endif
        } else if (contract == "plans") {
            plans();
        } else if (contract == "borrowing") {
            borrowing();
        } else if (contract == "preflight") {
            preflight();
        } else if (contract == "lifetime") {
            lifetime();
#ifndef TEAQL_FINALIZED_CONSUMERS_MODULE
        } else if (contract == "privacy") {
            privacy();
#endif
        } else {
            throw std::invalid_argument("Unknown finalized-consumer contract");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
