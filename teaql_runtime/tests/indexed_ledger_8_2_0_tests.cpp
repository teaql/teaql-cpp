#include "indexed_mutation_values_observer_std.hpp"
#include <cstdio>
#include <cstdlib>
#include <new>
#ifdef TEAQL_INDEXED_LEDGER_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/entity_runtime_debug.hpp>
#include <teaql/runtime/graph_debug.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <teaql/runtime/entity_save.hpp>
#endif
#include "indexed_ledger_observer.hpp"
#include "indexed_ledger_allocations.hpp"

namespace {
using namespace teaql;
namespace f = indexed_ledger_fixture;

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

template <class Action>
void rejects(Action action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("Expected admission failure");
}

void ledger_contract() {
    struct Handwritten : TeaqlEntityDefaults<Handwritten> {};

    static_assert(Handwritten::symbols() == nullptr);
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto key = EntityKey::for_type<f::TypeA>(r, std::uint64_t{7});
    auto foreign = EntityKey::for_type<f::TypeB>(r, std::uint64_t{7});
    EntityKey named(std::allocator_arg, Allocator(r), "Item", Value(r, std::int64_t{7}));
    check(key == named && key == foreign && (key <=> foreign) == 0,
          "Layout ownership does not change business identity");
    check(key.symbols() == &f::a && foreign.symbols() == &f::b && !named.symbols(),
          "Typed keys retain independent owners");
    EntityChangeSet changes(std::allocator_arg, Allocator(r));
    rejects([&] {
        changes.set_slot(key, f::b, FieldSlot{3}, Value(r));
    });
    rejects([&] {
        changes.set_slot(key, f::a, FieldSlot{99}, Value(r));
    });
    rejects([&] {
        changes.set_slot(key, f::peer, FieldSlot{3}, Value(r));
    });
    check(changes.is_empty(), "Invalid writes leave no ledger entry");
    changes.set(named, "#custom", Value(r, "An independently owned business extension"));
    changes.set_slot(key, f::a, FieldSlot{3}, Value(r));
    const auto& entry = *changes.changes().begin();
    check(!entry.first.symbols() && entry.second.symbols() == &f::a,
          "Named-first keys retain representative identity and values retain layout");
    check(entry.second.get_slot(f::a, FieldSlot{3}) && !entry.second.get_slot(f::b, FieldSlot{3}) &&
              !entry.second.get_slot(f::a, FieldSlot{4}),
          "NULL and absence remain distinct");
    auto before = debug_string(r, changes);
    rejects([&] {
        changes.set_slot(foreign, f::b, FieldSlot{3}, Value(r, std::int64_t{9}));
    });
    check(debug_string(r, changes) == before, "Foreign rebinding is atomic");
    changes.clear_field(named, "quantity");
    check(changes.changes().begin()->second.symbols() == &f::a,
          "Removing one field preserves the surviving entry's binding");
    auto& left = user_context->make<EntityRuntimeState>();
    auto& right = user_context->make<EntityRuntimeState>();
    left.set_slot(key, f::a, FieldSlot{3}, Value(r, std::int64_t{10}));
    left.push_change_set();
    left.set_slot(key, f::a, FieldSlot{3}, Value(r, std::int64_t{20}));
    check(*left.get_slot(key, f::a, FieldSlot{3})->try_i64() == 20, "Top frame wins");
    left.pop_change_set();
    check(*left.get_slot(key, f::a, FieldSlot{3})->try_i64() == 10, "Rollback restores intent");
    auto other_id = EntityKey::for_type<f::TypeB>(r, std::uint64_t{8});
    right.mark_as_new(other_id);
    auto old = left.current_change_set();
    auto composition = detail::EntityRuntimeAccess::compose(left, right);
    check(!composition &&
              composition.error().kind == LedgerCompositionError::Kind::ConflictingSymbolLayout &&
              old == left.current_change_set() && left.new_keys().empty(),
          "Cross-ID model conflict rejects before importing lifecycle intent");
    auto& recover = user_context->make<EntityRuntimeState>();
    recover.mark_as_recover(other_id);
    check(bool(detail::EntityRuntimeAccess::compose(left, recover)),
          "Composition preserves the locked source's recovery admission boundary");
}

class NamedStore final : public MetadataStore {
public:
    explicit NamedStore(const EntityDescriptor& value) : value_(value) {}

    Memory memory_resource() const noexcept override {
        return value_.memory_resource();
    }

    const EntityDescriptor* entity(std::string_view name) const override {
        return name == value_.name ? &value_ : nullptr;
    }

    Vector<const EntityDescriptor*> all_entities(Memory r) const override {
        return Vector<const EntityDescriptor*>({&value_}, r);
    }

private:
    const EntityDescriptor& value_;
};

void metadata_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto& store = user_context->make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(r), "Item");
    descriptor.with_symbols(f::a);
    descriptor.property("id", DataType::U64);
    NamedStore adapter(descriptor);
    check(adapter.entity_by_symbols(f::a) == &descriptor && !adapter.entity_by_symbols(f::b),
          "Custom MetadataStore inherits checked fallback");
    store.register_entity(std::move(descriptor));
    check(store.entity_by_symbols(f::a) && !store.entity_by_symbols(f::b) &&
              !store.entity_by_symbols(f::c),
          "Equal dictionaries from another definition/model are not registered");
    user_context->with_metadata(*user_context, store);
    check(bool(user_context->require_entity_symbols(f::a)) &&
              !user_context->require_entity_symbols(f::b),
          "Context uses model-scoped lookup");
    auto key = EntityKey::for_type<f::TypeB>(r, std::uint64_t{7});
    check(!user_context->require_entity_key(key), "A typed key cannot bypass owner admission");
    EntityDescriptor alias(std::allocator_arg, Allocator(r), "Alias");
    alias.symbols = &f::a;
    store.register_entity(std::move(alias));
    check(store.entity_by_symbols(f::a)->name == "Alias",
          "Raw descriptor slot replacement retains source semantics");
    auto& copied = global.make<InMemoryMetadataStore>(store);
    check(copied.entity_by_symbols(f::a)->name == "Alias" &&
              copied.entity_by_symbols(f::a) != store.entity_by_symbols(f::a),
          "Destination index retains actual slot order and points into its own copy");
    user_context.reset();
    check(copied.entity_by_symbols(f::a)->name == "Alias" &&
              copied.entity("Item")->symbols == &f::a,
          "Metadata copied to Global survives real User destruction");
}

void values_contract() {
    static_assert(!std::is_convertible_v<EntityValues*, MutationValues*>);
    static_assert(!std::same_as<EntityValues, MutationValues>);
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto& values = user_context->make<EntityValues>(EntityValues::indexed(r, f::a));
    values.insert_slot(f::a,
                       FieldSlot{3},
                       Value(r, "A long string that must be copied to its explicit destination"));
    auto source = values.get("quantity")->try_text()->data();
    auto& retained = global.make<EntityValues>(values);
    check(retained.symbols() == &f::a && retained.get("quantity")->try_text()->data() != source,
          "EntityValues delegates indexed storage and deep copies cross-Context data");
    EntityValues escaped(std::allocator_arg, Allocator(r), values);
    std::optional<EntityRuntimeState> escaped_state;
    auto& state = user_context->make<EntityRuntimeState>();
    state.set_slot(EntityKey::for_type<f::TypeA>(r, std::uint64_t{7}),
                   f::a,
                   FieldSlot{3},
                   Value(r, std::int64_t{3}));
    auto& retained_state = global.make<EntityRuntimeState>(state);
    escaped_state.emplace(std::allocator_arg, Allocator(r), state);
    user_context.reset();
    auto key = EntityKey::for_type<f::TypeA>(global.memory_resource(), std::uint64_t{7});
    unsigned rejected = 0;
    auto expired = [&](auto operation) {
        try {
            operation();
        } catch (const ReferenceError&) {
            ++rejected;
            return;
        }
        throw std::runtime_error("Escaped wrapper accessed a deleted Context");
    };
    expired([&] {
        (void)escaped.get("quantity");
    });
    expired([&] {
        (void)escaped_state->current_change_set();
    });
    expired([&] {
        (void)escaped_state->current_change_set(global.memory_resource());
    });
    expired([&] {
        (void)escaped_state->get_slot(key, f::a, FieldSlot{3});
    });
    expired([&] {
        (void)escaped_state->get(key, "quantity");
    });
    expired([&] {
        escaped_state->set_slot(key, f::a, FieldSlot{3}, Value(global.memory_resource()));
    });
    expired([&] {
        (void)escaped_state->get_comment();
    });
    expired([&] {
        (void)escaped_state->get_entity_comment(key);
    });
    expired([&] {
        (void)escaped_state->is_new(key);
    });
    expired([&] {
        (void)escaped_state->is_marked_as_delete(key);
    });
    expired([&] {
        (void)escaped_state->is_marked_as_recover(key);
    });
    expired([&] {
        (void)escaped_state->new_keys();
    });
    expired([&] {
        (void)escaped_state->deleted_keys();
    });
    expired([&] {
        (void)escaped_state->recovered_keys();
    });
    expired([&] {
        (void)escaped_state->get_original_version(key);
    });
    expired([&] {
        (void)escaped_state->get_trace_chain(key);
    });
    expired([&] {
        (void)escaped_state->changed_field_names(key);
    });
    expired([&] {
        (void)escaped_state->pop_change_set();
    });
    expired([&] {
        escaped_state->clear_current_change_set();
    });
    expired([&] {
        escaped_state->clear_committed();
    });
    expired([&] {
        (void)escaped_state->loaded_dynamic_fields();
    });
    expired([&] {
        (void)detail::EntityRuntimeAccess::compose(retained_state, *escaped_state);
    });
    expired([&] {
        (void)detail::EntityRuntimeAccess::compose(*escaped_state, retained_state);
    });
    check(rejected == 23, "Expired ledger entry points reject through Global-owned scope metadata");
    check(retained.get_slot(f::a, FieldSlot{3}) && retained_state.get_slot(key, f::a, FieldSlot{3}),
          "Explicit retained values and state remain usable");
}

void allocation_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto& state = user_context->make<EntityRuntimeState>();
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(r), "Item");
    descriptor.with_symbols(f::a);
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    auto key = EntityKey::for_type<f::TypeA>(r, std::uint64_t{7});
    state.set_slot(key, f::a, FieldSlot{3}, Value(r, std::int64_t{3}));
    auto before = detail::resource_arena(r).stats();
    unsigned matches = 0;
    {
        indexed_ledger_allocations::Measurement measurement;
        for (unsigned index = 0; index < 1000; ++index) {
            auto current = EntityKey::for_type<f::TypeA>(r, std::uint64_t{7});
            state.set_slot(current, f::a, FieldSlot{3}, Value(r, std::int64_t{3}));
            auto value = state.get_slot(current, f::a, FieldSlot{3});
            auto found = user_context->require_entity_symbols(f::a);
            if (value && value->try_i64() == 3 && found && found.value().get().symbols == &f::a) {
                ++matches;
            }
        }
    }
    auto after = detail::resource_arena(r).stats();
    check(
        matches == 1000 && indexed_ledger_allocations::calls == 0 &&
            before.total_blocks == after.total_blocks &&
            before.issued_objects == after.issued_objects,
        "Warmed scalar slot update/read and metadata lookup make no C++ heap allocations or managed objects");
}
#ifndef TEAQL_INDEXED_LEDGER_MODULE
void storage_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(r), "Item");
    descriptor.with_symbols(f::a);
    descriptor.property("id", DataType::U64).id();
    descriptor.property("customer_id", DataType::U64, "\"Customer ID\"");
    descriptor.property("quantity", DataType::I64);
    descriptor.property("version", DataType::I64).version();
    descriptor.relation("customer", "Peer").local("customer_id");
    auto canonical = MutationValues::indexed(r, f::a);
    canonical.insert_slot(f::a, FieldSlot{0}, Value(r, std::uint64_t{9}));
    canonical.insert_slot(f::a, FieldSlot{3}, Value(r));
    auto storage = detail::storage_values_from_ledger(r, descriptor, canonical);
    check(storage && storage.value().symbols() == &f::a &&
              !storage.value().get_slot(f::a, FieldSlot{0}) &&
              storage.value().get_slot(f::a, FieldSlot{1})->try_u64() == 9 &&
              storage.value().get_slot(f::a, FieldSlot{3}),
          "Canonical relation, storage property and SQL column identities stay distinct");
    canonical.insert_slot(f::a, FieldSlot{1}, Value(r, std::uint64_t{10}));
    check(!detail::storage_values_from_ledger(r, descriptor, canonical),
          "A duplicate canonical/native alias rejects instead of overwriting");
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    auto scalar = MutationValues::indexed(r, f::a);
    scalar.insert_slot(f::a, FieldSlot{3}, Value(r, std::int64_t{4}));
    auto graph = detail::graph_node_from_values(*user_context, "Item", std::move(scalar));
    check(graph && graph.value().values.symbols() == &f::a &&
              graph.value().values.get_slot(f::a, FieldSlot{3})->try_i64() == 4,
          "Typed scalar graph conversion preserves its bound field identity");
    MutationValues named(r);
    named.insert_named("quantity", Value(r));
    auto named_graph = detail::graph_node_from_values(*user_context, "Item", std::move(named));
    check(named_graph && named_graph.value().values.symbols() == &f::a &&
              named_graph.value().values.get_slot(f::a, FieldSlot{3}),
          "Named graph conversion binds registered metadata without losing explicit NULL");
}
#endif
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select a ledger contract");
        auto action = std::string_view(argv[1]);
        if (action == "ledger") {
            ledger_contract();
        } else if (action == "metadata") {
            metadata_contract();
        } else if (action == "values") {
            values_contract();
        } else if (action == "allocations") {
            allocation_contract();
#ifndef TEAQL_INDEXED_LEDGER_MODULE
        } else if (action == "storage") {
            storage_contract();
#endif
        } else {
            throw std::invalid_argument("Unknown ledger contract");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
