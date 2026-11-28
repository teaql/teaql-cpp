#include <teaql/runtime/module.hpp>
#include <teaql/runtime/detail/save_restoration.hpp>
#include <array>
#include <array>
#include <iostream>
#include <limits>

namespace {
using namespace teaql;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

struct Fixture {
    GlobalContext global;
    decltype(global.make_user_context()) user_context = global.make_user_context();
    Memory resource = user_context->memory_resource();
    EntityRuntimeState& root = user_context->make<EntityRuntimeState>();
    GraphNode node{std::allocator_arg, Allocator(resource), "Thing"};
    EntityKey key{
        std::allocator_arg, Allocator(resource), "Thing", Value(resource, std::uint64_t(7))};

    Fixture() {
        auto& module = user_context->make<RuntimeModule>();
        EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), "Thing");
        descriptor.property("id", DataType::U64).id();
        descriptor.property("version", DataType::I64).version();
        descriptor.property("name", DataType::Text);
        descriptor.property("updated", DataType::I64);
        descriptor.property("account_id", DataType::U64);
        descriptor.relation("account", "Account").local("account_id").foreign("id");
        module.descriptor(std::move(descriptor)).apply_to(*user_context);
        node.value("id", std::uint64_t(7));
        node.value("version", std::int64_t(4));
        node.value("name", "old");
        node.value("account_id", std::uint64_t(1));
        node.original_values.emplace(resource);
        node.original_values->fields = clone_record(resource, node.values.fields);
        node.dirty_fields.emplace(resource);
        snapshot();
    }

    void snapshot(std::string_view entity = "Thing") {
        // Each proof starts with a fresh carrier, without a previously captured
        // type-qualified baseline in the lazy ledger.
        root = EntityRuntimeState(std::allocator_arg, Allocator(resource));
        root.set_original_compact_row(
            entity,
            CompactRow(std::allocator_arg, Allocator(resource), node.original_values->fields));
        root.set_original_version(key, 4);
    }

    void edit(std::string_view field, const Value& value) {
        node.values.fields.insert_or_assign(String(field, resource), Value(resource, value));
        root.set(key, field, value);
        node.dirty_fields->emplace(field);
    }

    RuntimeHookResult prepare() {
        return detail::prepare_restored_changes(*user_context, root, node);
    }
};

void restored() {
    Fixture fixture;
    auto r = fixture.resource;
    fixture.edit("name", Value(r, "changed"));
    fixture.root.push_change_set();
    fixture.edit("name", Value(r, "old"));
    require(bool(fixture.prepare()), "Restored field is admitted");
    require(fixture.root.current_change_set().is_empty() && fixture.node.dirty_fields->empty() &&
                detail::graph_is_unchanged(fixture.node),
            "Restoring a known field removes its intent from every layer");
    fixture.root.pop_change_set();
    require(!fixture.root.get(fixture.key, "name"), "An older layer cannot revive a restored edit");
}

void proof() {
    for (unsigned scenario = 0; scenario != 6; ++scenario) {
        Fixture fixture;
        if (scenario == 0) {
            fixture.snapshot("Other");
        } else if (scenario == 1) {
            fixture.node.original_values->fields.insert_or_assign(String("id", fixture.resource),
                                                                  Value(fixture.resource, "other"));
            fixture.node.values.fields.insert_or_assign(String("id", fixture.resource),
                                                        Value(fixture.resource, "current"));
            fixture.key = EntityKey(std::allocator_arg,
                                    Allocator(fixture.resource),
                                    "Thing",
                                    Value(fixture.resource, "current"));
            fixture.snapshot();
        } else if (scenario == 2) {
            fixture.root.mark_as_new(fixture.key);
        } else if (scenario == 3) {
            fixture.root.mark_as_delete(fixture.key);
        } else if (scenario == 4) {
            fixture.node.original_values->fields.insert_or_assign(
                String("version", fixture.resource), Value(fixture.resource, std::int64_t(-4)));
            fixture.snapshot();
        } else {
            fixture.root = EntityRuntimeState(std::allocator_arg, Allocator(fixture.resource));
            fixture.root.set_original_snapshot(*fixture.node.original_values);
            fixture.root.set_original_version(fixture.key, 4);
        }
        fixture.edit("name", Value(fixture.resource, "old"));
        if (!fixture.prepare() || !fixture.root.get(fixture.key, "name") ||
            fixture.node.operation != GraphOperation::Upsert) {
            throw std::runtime_error("Foreign/new/deleted/nonpersisted proof case " +
                                     std::to_string(scenario) + " incorrectly cancelled intent");
        }
    }
}

void unknown_null() {
    Fixture fixture;
    fixture.node.original_values->fields.erase(String("name", fixture.resource));
    fixture.snapshot();
    fixture.edit("name", Value(fixture.resource));
    require(bool(fixture.prepare()) && fixture.root.get(fixture.key, "name"),
            "Absent original data never becomes an authoritative NULL");
}

void protected_fields() {
    for (auto field : {"id", "version"}) {
        Fixture fixture;
        fixture.edit(field, fixture.node.values.fields.find(field)->second);
        require(bool(fixture.prepare()) && fixture.root.get(fixture.key, field),
                "Equal raw identity/version input still reaches mutation validation");
    }
}

void aliases() {
    Fixture fixture;
    fixture.root.set(fixture.key, "account", Value(fixture.resource, std::uint64_t(1)));
    fixture.node.dirty_fields->emplace("account_id");
    require(bool(fixture.prepare()) && !fixture.root.get(fixture.key, "account") &&
                detail::graph_is_unchanged(fixture.node),
            "Canonical relation restoration clears the native dirty marker");
    Fixture legacy;
    legacy.edit("account_id", Value(legacy.resource, std::uint64_t(1)));
    require(bool(legacy.prepare()) && legacy.root.get(legacy.key, "account_id"),
            "Historical storage aliases retain their explicit validation boundary");
}

void atomic_admission() {
    for (bool duplicate : {false, true}) {
        Fixture fixture;
        fixture.edit("name", Value(fixture.resource, "old"));
        fixture.root.set(fixture.key,
                         duplicate ? "account" : "unknown",
                         Value(fixture.resource, std::uint64_t(1)));
        if (duplicate) {
            fixture.root.set(fixture.key, "account_id", Value(fixture.resource, std::uint64_t(1)));
        }
        require(
            !fixture.prepare() && fixture.root.get(fixture.key, "name"),
            "Unknown fields and duplicate aliases reject before any restoration mutates the ledger");
    }
}

void graph_walk() {
    Fixture fixture;
    GraphNode child(std::allocator_arg, Allocator(fixture.resource), "Thing");
    child.value("id", std::uint64_t(8));
    child.value("version", std::int64_t(4));
    child.value("name", "different");
    fixture.node.relations.try_emplace(String("children", fixture.resource))
        .first->second.emplace_back(std::move(child));
    require(bool(fixture.prepare()) && fixture.node.operation == GraphOperation::Reference &&
                !detail::graph_is_unchanged(fixture.node),
            "An unchanged parent cannot conceal a modified child");
}

class Automatic final : public Checker {
public:
    using allocator_type = Allocator;

    Automatic(std::allocator_arg_t, Allocator) {}

    std::string_view entity() const override {
        return "Thing";
    }

    std::span<const std::string_view> managed_context_fields() const override {
        static constexpr std::string_view fields[]{"updated"};
        return fields;
    }

    void check_and_fix(const UserContext&,
                       EntityValues&,
                       const ObjectLocation&,
                       CheckResults&) const override {}
};

void undo(bool accept) {
    Fixture fixture;
    auto& checker = fixture.user_context->make<Automatic>();
    auto& registry = fixture.user_context->make<InMemoryCheckerRegistry>();
    registry.register_checker(*fixture.user_context, checker);
    fixture.user_context->set_checker_registry(*fixture.user_context, registry);
    for (bool existed : {false, true}) {
        if (existed) {
            fixture.root.set(fixture.key, "updated", Value(fixture.resource, std::int64_t(10)));
        }
        {
            detail::ContextUndo guard(std::allocator_arg,
                                      Allocator(fixture.resource),
                                      *fixture.user_context,
                                      fixture.root,
                                      fixture.node);
            fixture.root.set(fixture.key, "updated", Value(fixture.resource, std::int64_t(99)));
            fixture.root.set(fixture.key, "name", Value(fixture.resource, "business repair"));
            if (accept) {
                guard.accept();
            }
        }
        auto automatic = fixture.root.get(fixture.key, "updated");
        require(
            (accept    ? automatic && automatic->try_i64() == 99
             : existed ? automatic && automatic->try_i64() == 10
                       : !automatic) &&
                fixture.root.get(fixture.key, "name")->try_text() == "business repair",
            "Graph undo restores only automatic intent; accepting it keeps the finalized value");
    }
}

void exact_values() {
    Fixture fixture;
    auto r = fixture.resource;
    using detail::same_restoration_value;
    require(same_restoration_value(Value(r), Value(r, TypedNull{DataType::Text})),
            "Typed NULL matches NULL");
    require(same_restoration_value(Value(r, std::int64_t(1)), Value(r, std::uint64_t(1))),
            "Nonnegative integer carriers compare exactly");
    require(!same_restoration_value(Value(r, 0.0), Value(r, -0.0)),
            "Signed floating zero remains observable");
    require(!same_restoration_value(Value(r, std::numeric_limits<double>::infinity()),
                                    Value(r, std::numeric_limits<double>::infinity())),
            "Nonfinite input never cancels validation");
    require(!same_restoration_value(Value(r, *Decimal::parse("1.0")),
                                    Value(r, *Decimal::parse("1.00"))),
            "Decimal scale remains part of the restoration proof");
    auto integer_json = Json::parse(r, "1");
    auto float_json = Json::parse(r, "1.0");
    require(integer_json && float_json &&
                !same_restoration_value(Value(r, *integer_json), Value(r, *float_json)),
            "JSON numeric wire representations remain distinct");
    Value time(r, Timestamp(1234));
    require(
        detail::same_restoration_property(
            DataType::Timestamp, time, Value(r, std::int64_t(1234))) &&
            !detail::same_restoration_property(DataType::I64, time, Value(r, std::int64_t(1234))) &&
            !detail::same_restoration_property(
                DataType::Timestamp, time, Value(r, Decimal::from_i64(1234))) &&
            !detail::same_restoration_property(DataType::Timestamp, time, Value(r, UINT64_MAX)),
        "Only timestamp metadata admits exact signed-range integer milliseconds");
}

void unrelated_intent() {
    Fixture fixture;
    auto r = fixture.resource;
    const std::array fields{DynamicFieldDefinitions::Field{"note", DataType::Text}};
    auto definitions = DynamicFieldDefinitions::from_fields(r, "Thing", "restoration-v1", fields);
    require(bool(definitions), "Trusted dynamic definitions are valid");
    auto& owned =
        fixture.user_context->make<DynamicFieldDefinitions>(std::move(definitions).value());
    DynamicFieldValues::Values empty(r);
    auto values = DynamicFieldValues::from_values(r, owned, empty);
    require(bool(values), "Dynamic input can be empty while retaining definitions");
    fixture.root.install_loaded_dynamic_fields(values.value());
    require(bool(fixture.root.update_dynamic_field(fixture.key, "note", Value(r, "pending"))),
            "Stage an unrelated dynamic mutation");
    fixture.root.set(fixture.key, "account", Value(r, std::uint64_t(2)));
    fixture.edit("name", Value(r, "old"));
    require(bool(fixture.prepare()) && !fixture.root.get(fixture.key, "name") &&
                fixture.root.get(fixture.key, "account")->try_u64() == 2 &&
                fixture.root.has_pending_dynamic_mutations() &&
                fixture.node.operation == GraphOperation::Upsert,
            "Restoring one native field retains other native and dynamic intent");
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Select one restoration contract");
        std::string_view contract(argv[1]);
        if (contract == "restored") {
            restored();
        } else if (contract == "proof") {
            proof();
        } else if (contract == "unknown_null") {
            unknown_null();
        } else if (contract == "protected_fields") {
            protected_fields();
        } else if (contract == "aliases") {
            aliases();
        } else if (contract == "atomic_admission") {
            atomic_admission();
        } else if (contract == "graph_walk") {
            graph_walk();
        } else if (contract == "undo") {
            undo(false);
        } else if (contract == "accept") {
            undo(true);
        } else if (contract == "exact_values") {
            exact_values();
        } else if (contract == "unrelated_intent") {
            unrelated_intent();
        } else {
            throw std::runtime_error("Unknown restoration contract");
        }
        std::cout << "PASS " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
