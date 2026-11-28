#include "../../tests/support/save_preparation_fixture.hpp"
#include <teaql/provider_sqlite/schema.hpp>
#include <teaql/runtime/data_service.hpp>
#include <teaql/sql/executor.hpp>
#include <teaql/runtime/detail/checker_intent.hpp>
#include <array>
#include <iostream>
#include <sqlite3.h>

namespace {
using namespace teaql;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void put(EntityValues& values, std::string_view name, Value value) {
    values.fields.insert_or_assign(String(name, values.memory_resource()), std::move(value));
}

const Value& field(const EntityValues& values, std::string_view name) {
    auto found = values.fields.find(name);
    require(found != values.fields.end(), "Expected a retained field");
    return found->second;
}

struct Document : EntityDefaults<Document> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = "Document";
    std::uint64_t id = 7, account_id = 1;
    std::int64_t version = 1, score = 1;
    String name;
    std::optional<std::int64_t> updated;
    std::optional<String> stamp;
    EntityRuntimeState root;
    std::optional<FieldSet> loaded;

    Document(std::allocator_arg_t, Allocator allocator)
        : name(allocator.resource()), root(std::allocator_arg, allocator) {}

    Document(std::allocator_arg_t, Allocator allocator, const Document& other)
        : id(other.id), account_id(other.account_id), version(other.version), score(other.score),
          name(other.name, allocator.resource()), updated(other.updated),
          stamp(detail::clone_in(allocator.resource(), other.stamp)),
          root(std::allocator_arg, allocator, other.root),
          loaded(detail::clone_in(allocator.resource(), other.loaded)) {}

    Document(const Document&) = delete;
    Document(Document&&) noexcept = default;

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }

    static EntityDescriptor entity_descriptor(Memory resource) {
        EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), ENTITY_NAME);
        descriptor.table("cpp_document");
        descriptor.property("id", DataType::U64).id().not_null();
        descriptor.property("version", DataType::I64).version().not_null();
        descriptor.property("name", DataType::Text).not_null();
        descriptor.property("score", DataType::I64).not_null();
        descriptor.property("updated", DataType::I64);
        descriptor.property("stamp", DataType::Text);
        descriptor.property("account_id", DataType::U64);
        descriptor.relation("account", "Account").local("account_id").foreign("id");
        return descriptor;
    }

    static Result<Document, EntityError> from_compact_row(Memory resource, CompactRow row) {
        using Output = Result<Document, EntityError>;
        Document document(std::allocator_arg, Allocator(resource));
        for (const auto& [name, value] : row.into_map(resource)) {
            if (value.is_null()) {
                continue;
            }
            bool valid = true;
            if (name == "name" || name == "stamp") {
                auto text = value.try_text();
                valid = text.has_value();
                if (text && name == "name") {
                    document.name = *text;
                } else if (text) {
                    document.stamp.emplace(*text, resource);
                }
            } else if (name == "id" || name == "account_id") {
                auto number = value.try_u64();
                valid = number.has_value();
                if (number) {
                    (name == "id" ? document.id : document.account_id) = *number;
                }
            } else if (name == "version" || name == "score" || name == "updated") {
                auto number = value.try_i64();
                valid = number.has_value();
                if (number && name == "updated") {
                    document.updated = *number;
                } else if (number) {
                    (name == "version" ? document.version : document.score) = *number;
                }
            }
            if (!valid) {
                return Output::err(resource,
                                   EntityError(std::allocator_arg,
                                               Allocator(resource),
                                               ENTITY_NAME,
                                               "Invalid native field carrier"));
            }
        }
        return Output::ok(resource, std::move(document));
    }

    void set_checker_loaded_fields(FieldSet fields) {
        loaded.emplace(std::move(fields));
    }

    void set_checker_dirty_fields(FieldSet fields, const MutationValues& values) {
        auto resource = memory_resource();
        EntityKey key(std::allocator_arg, Allocator(resource), ENTITY_NAME, Value(resource, id));
        for (const auto& name : fields) {
            if (auto found = values.fields.find(name); found != values.fields.end()) {
                root.set(key, name, found->second);
            }
        }
    }

    std::optional<AnyRef> runtime_state_any() const& {
        return AnyRef(root);
    }

    void setName(const Value& value) {
        auto resource = memory_resource();
        EntityKey key(std::allocator_arg, Allocator(resource), ENTITY_NAME, Value(resource, id));
        detail::EntityRuntimeAccess::update_scalar_value(root, key, "name", name, value);
    }

    MutationValues into_values() && {
        auto resource = memory_resource();
        MutationValues values(resource);
        values.fields.emplace(String("id", resource), Value(resource, id));
        values.fields.emplace(String("version", resource), Value(resource, version));
        values.fields.emplace(String("name", resource), Value(resource, name));
        values.fields.emplace(String("score", resource), Value(resource, score));
        values.fields.emplace(String("account_id", resource), Value(resource, account_id));
        values.fields.emplace(String("updated", resource),
                              updated ? Value(resource, *updated) : Value(resource));
        values.fields.emplace(String("stamp", resource),
                              stamp ? Value(resource, *stamp) : Value(resource));
        return values;
    }
};

static_assert(Entity<Document>);

enum class Action {
    Keep,
    Repair,
    RepairOther,
    Direct,
    RawNull,
    RawInvalid,
    RawThenDirect,
    Reject,
    Throw
};

class Logic final : public TypedChecker<Document> {
public:
    using allocator_type = Allocator;

    Logic(std::allocator_arg_t, Allocator allocator) : resource(allocator.resource()) {}

    bool separate_fix_and_check() const override {
        return split;
    }

    std::span<const std::string_view> managed_context_fields() const override {
        static constexpr std::array<std::string_view, 1> fields{"updated"};
        static constexpr std::array<std::string_view, 2> relation_fields{"updated", "account"};
        if (automatic_account) {
            return relation_fields;
        }
        return fields;
    }

    std::span<const std::string_view> custom_context_fields() const override {
        static constexpr std::array<std::string_view, 1> fields{"stamp"};
        return fields;
    }

    void fix_typed(const UserContext& user_context,
                   Document& document,
                   CheckObjectStatus,
                   const ObjectLocation& location,
                   CheckResults& results) const override {
        ++fix_calls;
        if (destroy_self) {
            auto reference = *destroy_self;
            user_context.destroy(reference);
            return;
        }
        if (destroy_metadata) {
            user_context.destroy(*destroy_metadata);
            return;
        }
        document.updated = 99;
        document.stamp.emplace("new", document.memory_resource());
        if (automatic_account) {
            document.account_id = 2;
        }
        if (action == Action::Repair || action == Action::RepairOther) {
            document.name = "old";
        } else if (action == Action::Direct || action == Action::Reject) {
            document.name = "fixed";
        } else if (action == Action::RawNull) {
            document.setName(Value(document.memory_resource()));
        } else if (action == Action::RawInvalid) {
            document.setName(Value(document.memory_resource(), std::int64_t(42)));
        } else if (action == Action::RawThenDirect) {
            document.setName(Value(document.memory_resource()));
            document.name = "later native edit";
        }
        if (action == Action::RepairOther) {
            document.score = 8;
        }
        if (action == Action::Reject) {
            results.emplace_back(CheckResult::required(
                resource, detail::clone_in(resource, location).member("name")));
            results.back().with_message("Customer finding");
        }
        if (action == Action::Throw) {
            throw std::runtime_error("Checker exception marker");
        }
    }

    void check_typed(const UserContext&,
                     const Document& document,
                     CheckObjectStatus,
                     const ObjectLocation&,
                     CheckResults&,
                     bool has_mutation) const override {
        ++check_calls;
        eligible = has_mutation;
        loaded = detail::clone_in(resource, document.loaded);
    }

    void check_and_fix_typed(const UserContext& user_context,
                             Document& document,
                             CheckObjectStatus status,
                             const ObjectLocation& location,
                             CheckResults& results) const override {
        ++legacy_calls;
        if (destroy_self) {
            auto reference = *destroy_self;
            user_context.destroy(reference);
            return;
        }
        fix_typed(user_context, document, status, location, results);
        check_typed(user_context, document, status, location, results, true);
    }

    void check_fixed_values(const UserContext&,
                            const EntityValues& values,
                            const ObjectLocation& location,
                            CheckResults& results) const override {
        ++model_calls;
        finalized.emplace(std::allocator_arg, Allocator(resource), values);
        auto found = values.fields.find("name");
        if (action == Action::Reject || found == values.fields.end() || found->second.is_null()) {
            results.emplace_back(CheckResult::required(
                resource, detail::clone_in(resource, location).member("name")));
            results.back().with_message("Mechanical duplicate");
        } else if (!found->second.try_text()) {
            results.emplace_back(CheckRule::InvalidType,
                                 detail::clone_in(resource, location).member("name"));
        }
    }

    Memory resource;
    Action action = Action::Keep;
    bool split = true;
    bool automatic_account = false;
    std::optional<Ref<Logic>> destroy_self;
    std::optional<Ref<InMemoryMetadataStore>> destroy_metadata;
    mutable unsigned fix_calls = 0, check_calls = 0, legacy_calls = 0, model_calls = 0;
    mutable bool eligible = false;
    mutable std::optional<EntityValues> finalized;
    mutable std::optional<FieldSet> loaded;
};

Logic& install(UserContext& user_context) {
    auto resource = user_context.memory_resource();
    auto& metadata = user_context.make<InMemoryMetadataStore>();
    metadata.register_entity(Document::entity_descriptor(resource));
    EntityDescriptor account(std::allocator_arg, Allocator(resource), "Account");
    account.property("id", DataType::U64).id();
    metadata.register_entity(std::move(account));
    user_context.set_metadata(user_context, metadata);
    auto& logic = user_context.make<Logic>();
    auto& adapter = user_context.make<TypedEntityChecker<Document, Logic>>(user_context, logic);
    auto& registry = user_context.make<InMemoryCheckerRegistry>();
    registry.register_checker(user_context, adapter);
    user_context.set_checker_registry(user_context, registry);
    return logic;
}

EntityValues input(Memory resource, std::string_view name = "old") {
    EntityValues values(std::allocator_arg, Allocator(resource));
    put(values, "id", Value(resource, std::uint64_t(7)));
    put(values, "version", Value(resource, std::int64_t(1)));
    put(values, "name", Value(resource, name));
    put(values, "score", Value(resource, std::int64_t(1)));
    put(values, "account_id", Value(resource, std::uint64_t(1)));
    put(values, "updated", Value(resource, std::int64_t(10)));
    put(values, "stamp", Value(resource, "old"));
    return values;
}

GraphNode node(Memory resource, std::string_view name = "old") {
    GraphNode graph(std::allocator_arg, Allocator(resource), "Document");
    graph.values = input(resource, name);
    auto prior = input(resource);
    graph.original_values.emplace(resource, prior.fields);
    graph.dirty_fields.emplace(resource);
    graph.dirty_fields->emplace("name");
    return graph;
}

RuntimeHookResult
run(UserContext& user_context, GraphNode& graph, const EntityRuntimeState* root = nullptr) {
    return detail::preflight_graph(
        user_context, graph, ObjectLocation::root(user_context.memory_resource()), root);
}

void effective_intent() {
    GlobalContext global;
    for (unsigned scenario = 0; scenario != 7; ++scenario) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        auto& logic = install(*user_context);
        auto graph = node(resource, scenario == 0 ? "old" : "requested");
        if (scenario == 2) {
            graph.dirty_fields->clear();
        } else if (scenario == 3) {
            graph.original_values.reset();
        } else if (scenario == 4) {
            graph.operation = GraphOperation::Create;
            graph.dirty_fields->clear();
        } else if (scenario == 5) {
            graph.values = input(resource);
            graph.dirty_fields->clear();
            graph.dirty_fields->emplace("updated");
            graph.dirty_fields->emplace("stamp");
            graph.dirty_fields->emplace("version");
            put(graph.values, "updated", Value(resource, std::int64_t(12)));
        } else if (scenario == 6) {
            put(graph.values, "_has_effective_change", Value(resource, false));
        }
        auto result = run(*user_context, graph);
        require(bool(result), "Native preflight accepts the valid finalized record");
        bool eligible = scenario == 1 || scenario == 3 || scenario == 4 || scenario == 6;
        require(logic.fix_calls == unsigned(eligible) && logic.check_calls == 1 &&
                    logic.model_calls == 1 && logic.legacy_calls == 0 && logic.eligible == eligible,
                "Trusted original/dirty intent selects Fix while validation always runs");
        require(!graph.values.fields.contains("account") &&
                    graph.values.fields.contains("account_id"),
                "Native Save returns to storage vocabulary");
    }
}

void split_and_legacy() {
    GlobalContext global;
    for (bool split : {true, false}) {
        auto user_context = global.make_user_context();
        auto& logic = install(*user_context);
        logic.split = split;
        auto graph = node(user_context->memory_resource());
        require(bool(run(*user_context, graph)), "No-op validation completes");
        require(logic.fix_calls == unsigned(!split) && logic.check_calls == 1 &&
                    logic.legacy_calls == unsigned(!split),
                "Legacy Checkers retain combined dispatch while split Checkers skip no-op Fix");
        require(field(graph.values, "updated").try_i64() == 10 &&
                    field(graph.values, "stamp").try_text() == "old",
                "A legacy no-op cannot persist newly assigned automatic values");
    }
}

void final_repairs() {
    GlobalContext global;
    for (unsigned scenario = 0; scenario != 4; ++scenario) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        auto& logic = install(*user_context);
        logic.action = scenario == 1 ? Action::RepairOther : Action::Repair;
        auto graph = node(resource, "requested");
        if (scenario == 2) {
            graph.original_values.reset();
        }
        RuntimeHookResult result = RuntimeHookResult::ok(resource, {});
        if (scenario == 3) {
            mark_entity_status(graph.values, CheckObjectStatus::Update);
            result = detail::ContextCheckerAccess::check_storage_mutation(
                *user_context,
                "Document",
                graph.values,
                ObjectLocation::root(resource),
                {&*graph.original_values, &*graph.dirty_fields, true});
        } else {
            result = run(*user_context, graph);
        }
        require(bool(result) && field(graph.values, "name").try_text() == "old",
                "Fix repairs the submitted edit");
        require(field(graph.values, "updated").try_i64() == (scenario == 0 ? 10 : 99),
                "Only proven final business no-ops restore automatic assignments");
        require(field(graph.values, "stamp").try_text() == (scenario == 0 ? "old" : "new"),
                "Custom Context fields follow the same no-op boundary");
    }
}

void automatic_failure() {
    GlobalContext global;
    for (unsigned scenario = 0; scenario != 4; ++scenario) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        auto& logic = install(*user_context);
        logic.action = scenario == 3 ? Action::Throw : Action::Reject;
        auto graph = node(resource, "requested");
        if (scenario == 1) {
            graph.values.fields.erase(String("updated", resource));
            graph.values.fields.erase(String("stamp", resource));
        } else if (scenario == 2) {
            put(graph.values, "updated", Value(resource));
            put(graph.values, "stamp", Value(resource));
        }
        if (scenario == 3) {
            bool caught = false;
            try {
                (void)run(*user_context, graph);
            } catch (const std::runtime_error& error) {
                caught = std::string_view(error.what()) == "Checker exception marker";
            }
            require(caught && field(graph.values, "name").try_text() == "requested",
                    "An exception restores the typed caller boundary");
        } else {
            auto result = run(*user_context, graph);
            require(!result && result.error().check_results().size() == 1 &&
                        result.error().check_results()[0].message == "Customer finding",
                    "Modeled duplicates preserve the customer's earlier finding");
            require(field(graph.values, "name").try_text() == "fixed",
                    "Automatic rollback does not silently discard a visible business repair");
        }
        if (scenario == 1) {
            require(!graph.values.fields.contains("updated") &&
                        !graph.values.fields.contains("stamp"),
                    "Failed Fix preserves absent automatic fields");
        } else if (scenario == 2) {
            require(field(graph.values, "updated").is_null() &&
                        field(graph.values, "stamp").is_null(),
                    "Failed Fix preserves explicit automatic NULLs");
        } else {
            require(field(graph.values, "updated").try_i64() == 10 &&
                        field(graph.values, "stamp").try_text() == "old",
                    "Failed Fix restores prior managed and custom automatic values");
        }
    }
}

void automatic_relation() {
    GlobalContext global;
    for (bool native : {false, true}) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        auto& logic = install(*user_context);
        logic.automatic_account = true;
        logic.action = Action::Throw;
        auto graph = node(resource, "requested");
        bool caught = false;
        try {
            if (native) {
                (void)run(*user_context, graph);
            } else {
                (void)user_context->check_and_fix_values("Document", graph.values);
            }
        } catch (const std::runtime_error& error) {
            caught = std::string_view(error.what()) == "Checker exception marker";
        }
        auto expected = native ? "account_id" : "account";
        auto rejected = native ? "account" : "account_id";
        require(
            caught && field(graph.values, expected).try_u64() == 1 &&
                !graph.values.fields.contains(rejected) &&
                field(graph.values, "updated").try_i64() == 10,
            "Exception rollback preserves automatic relation values in the entry point's vocabulary");
    }
}

void callback_expiry() {
    GlobalContext global;
    for (unsigned scenario = 0; scenario != 3; ++scenario) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        (void)install(*user_context);
        auto reference = user_context->make_ref<Logic>();
        auto& logic = user_context->get(reference);
        logic.split = scenario != 1;
        if (scenario == 2) {
            auto metadata = user_context->make_ref<InMemoryMetadataStore>();
            user_context->get(metadata).register_entity(Document::entity_descriptor(resource));
            user_context->set_metadata(*user_context, user_context->get(metadata));
            logic.destroy_metadata = metadata;
        } else {
            logic.destroy_self = reference;
        }
        auto& adapter =
            user_context->make<TypedEntityChecker<Document, Logic>>(*user_context, reference);
        auto& registry = user_context->make<InMemoryCheckerRegistry>();
        registry.register_checker(*user_context, adapter);
        user_context->set_checker_registry(*user_context, registry);
        auto values = input(resource, "requested");
        bool expired = false;
        try {
            (void)user_context->check_and_fix_values("Document", values);
        } catch (const ReferenceError&) {
            expired = true;
        }
        require(
            expired && field(values, "name").try_text() == "requested" &&
                field(values, "updated").try_i64() == 10 && values.fields.contains("account") &&
                !values.fields.contains("account_id"),
            "Each later hook and metadata read revalidates capabilities destroyed by a prior callback");
    }
}

void raw_intent() {
    GlobalContext global;
    for (auto action :
         {Action::RawNull, Action::RawInvalid, Action::RawThenDirect, Action::Direct}) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        auto& logic = install(*user_context);
        logic.action = action;
        auto graph = node(resource, "requested");
        auto result = run(*user_context, graph);
        if (action == Action::Direct) {
            require(bool(result) && field(graph.values, "name").try_text() == "fixed",
                    "Stale caller ledger intent never overwrites a new direct typed Fix");
        } else {
            require(!result && result.error().check_results().size() == 1,
                    "New raw setter intent reaches final model validation");
            if (action == Action::RawInvalid) {
                require(field(graph.values, "name").try_i64() == 42 &&
                            result.error().check_results()[0].rule == CheckRule::InvalidType,
                        "Unconvertible raw intent does not become the old native string");
            } else {
                require(field(graph.values, "name").is_null() &&
                            result.error().check_results()[0].rule == CheckRule::Required,
                        "Raw NULL remains authoritative even after a direct native edit");
            }
            require(field(graph.values, "updated").try_i64() == 10,
                    "A final-value failure restores automatic fields");
        }
    }
}

void isolated_ledger() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& logic = install(*user_context);
    logic.action = Action::RawNull;
    EntityRuntimeState caller(std::allocator_arg, Allocator(resource));
    EntityKey key(
        std::allocator_arg, Allocator(resource), "Document", Value(resource, std::uint64_t(7)));
    caller.set(key, "name", Value(resource, "requested"));
    auto graph = node(resource, "requested");
    auto before = caller.current_change_set();
    require(!run(*user_context, graph, &caller) && caller.current_change_set() == before,
            "Checker-local raw setters never mutate the caller's ledger on failed preflight");
    require(caller.get(key, "name")->try_text() == "requested" && !caller.get(key, "updated"),
            "Failed checker intent cannot leak into a later Save attempt");
    logic.action = Action::Direct;
    graph = node(resource, "requested");
    require(bool(run(*user_context, graph, &caller)) &&
                caller.get(key, "name")->try_text() == "fixed" &&
                caller.get(key, "updated")->try_i64() == 99,
            "Successful finalized changes merge through the owning Save boundary");
    caller.push_change_set();
    caller.set(key, "score", Value(resource, std::int64_t(8)));
    caller.set(key, "name", Value(resource, "top layer"));
    EntityKey other(
        std::allocator_arg, Allocator(resource), "Document", Value(resource, std::uint64_t(8)));
    caller.set(other, "only_other", Value(resource, "unrelated"));
    auto native = detail::EntityRuntimeAccess::native_mutation_values_for(caller, key);
    require(native && native->fields.size() == 4 &&
                native->fields.find("name")->second.try_text() == "top layer" &&
                !native->fields.contains("only_other"),
            "One-entity intent overlays layers without copying unrelated graph entities");
    EntityRuntimeState readonly(std::allocator_arg, Allocator(resource));
    require(!detail::EntityRuntimeAccess::native_mutation_values_for(readonly, key),
            "A readonly carrier has no native mutation payload");
}

void aliases() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto descriptor = Document::entity_descriptor(resource);
    auto values = input(resource);
    Value::Object original(resource);
    original.emplace(String("account_id", resource), Value(resource, std::uint64_t(1)));
    put(values, "_original_values", Value(resource, original));
    Value::List hints(resource);
    hints.emplace_back("account_id");
    hints.emplace_back(std::int64_t(42));
    put(values, "_dirty_fields", Value(resource, hints));
    put(values, "_loaded_fields", Value(resource, hints));
    put(values, "unmodeled", Value(resource, "retained"));
    auto before = detail::clone_in(resource, values);
    require(
        bool(detail::map_checker_values(descriptor, values, true)) &&
            values.fields.contains("account") && !values.fields.contains("account_id") &&
            std::get<Value::Object>(field(values, "_original_values").data).contains("account") &&
            std::get<Value::List>(field(values, "_dirty_fields").data)[0].try_text() == "account",
        "Canonical mapping covers values, original snapshots and field hints");
    require(bool(detail::map_checker_values(descriptor, values, false)) && values == before,
            "Storage mapping round-trips sparse values and non-text metadata entries");
    for (bool nested : {false, true}) {
        auto collision = detail::clone_in(resource, before);
        if (nested) {
            std::get<Value::Object>(collision.fields.find("_original_values")->second.data)
                .emplace(String("account", resource), Value(resource, std::uint64_t(1)));
        } else {
            put(collision, "account", Value(resource, std::uint64_t(1)));
        }
        auto unchanged = detail::clone_in(resource, collision);
        require(!detail::map_checker_values(descriptor, collision, true) && collision == unchanged,
                "Equal-value alias collisions fail before changing any caller data");
    }
    descriptor.relation("other_account", "Account").local("account_id").foreign("id");
    EntityValues hint_only(std::allocator_arg, Allocator(resource));
    put(hint_only, "_dirty_fields", Value(resource, hints));
    auto unchanged = detail::clone_in(resource, hint_only);
    require(!detail::map_checker_values(descriptor, hint_only, true) && hint_only == unchanged,
            "Ambiguous hint aliases fail atomically even without a matching value");
}

class CanonicalChecker final : public Checker {
public:
    using allocator_type = Allocator;

    CanonicalChecker(std::allocator_arg_t, Allocator) {}

    std::string_view entity() const override {
        return "Document";
    }

    void check_and_fix(const UserContext&,
                       EntityValues& values,
                       const ObjectLocation&,
                       CheckResults& results) const override {
        require(values.fields.contains("account") && !values.fields.contains("account_id"),
                "Public checker callbacks receive canonical model fields");
        put(values,
            "account",
            invalid ? Value(values.memory_resource(), "invalid")
                    : Value(values.memory_resource(), std::uint64_t(2)));
        if (ownership) {
            for (auto owner : {"", " \t", "NestedModel"}) {
                results.emplace_back(CheckRule::InvalidType,
                                     ObjectLocation::root(values.memory_resource()));
                results.back().with_entity_type(owner);
            }
        }
    }

    bool invalid = false, ownership = false;
};

void canonical_callbacks() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    (void)install(*user_context);
    auto& checker = user_context->make<CanonicalChecker>();
    auto& registry = user_context->make<InMemoryCheckerRegistry>();
    registry.register_checker(*user_context, checker);
    user_context->set_checker_registry(*user_context, registry);
    auto values = input(resource);
    require(bool(user_context->check_and_fix_values("Document", values)) &&
                field(values, "account").try_u64() == 2 && !values.fields.contains("account_id"),
            "Public values remain in canonical vocabulary after Fix");
    auto graph = node(resource, "requested");
    EntityRuntimeState root(std::allocator_arg, Allocator(resource));
    require(bool(run(*user_context, graph, &root)) &&
                field(graph.values, "account_id").try_u64() == 2,
            "Save converts canonical Fix back to storage values");
    EntityKey key(
        std::allocator_arg, Allocator(resource), "Document", Value(resource, std::uint64_t(7)));
    require(root.get(key, "account")->try_u64() == 2 && !root.get(key, "account_id"),
            "Finalized native fields merge into a canonical ledger");
    checker.invalid = true;
    values = input(resource);
    auto result = user_context->check_and_fix_values("Document", values);
    require(!result && result.error().check_results().size() == 1 &&
                result.error().check_results()[0].location.model_path(resource) == "account",
            "Intrinsic numeric validation observes canonical foreign-key fields");
}

void mapping_boundaries() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto descriptor = Document::entity_descriptor(resource);
    FieldSet fields(resource);
    fields.emplace("account");
    fields.emplace("name");
    fields.emplace("#optional_tag");
    auto mapped = detail::storage_fields_from_ledger(resource, descriptor, fields);
    require(mapped && mapped.value().contains("account_id") &&
                mapped.value().contains("#optional_tag"),
            "Native dirty fields map trusted relations while retaining distinct dynamic markers");
    for (auto invalid : {"#", "unknown"}) {
        fields.clear();
        fields.emplace(invalid);
        require(!detail::storage_fields_from_ledger(resource, descriptor, fields),
                "Unknown fields and empty dynamic markers cannot become storage properties");
    }
    fields.clear();
    fields.emplace("account");
    fields.emplace("account_id");
    require(!detail::storage_fields_from_ledger(resource, descriptor, fields),
            "Duplicate dirty aliases fail even when only one storage property would remain");
    auto values = input(resource);
    auto canonical = detail::canonical_values_from_storage(resource, descriptor, values.fields);
    require(canonical && canonical.value().fields.contains("account") &&
                !canonical.value().fields.contains("account_id"),
            "Native graph values enter the ledger through canonical names");
    values.fields.emplace(String("account", resource), Value(resource, std::uint64_t(1)));
    require(!detail::canonical_values_from_storage(resource, descriptor, values.fields),
            "Canonical graph conversion rejects equal-value alias collisions");
    descriptor.relation("unwritable", "Account").local("account_id").foreign("name");
    EntityValues invalid(std::allocator_arg, Allocator(resource));
    put(invalid, "unwritable", Value(resource, std::uint64_t(1)));
    auto before = detail::clone_in(resource, invalid);
    require(!detail::map_checker_values(descriptor, invalid, false) && invalid == before,
            "Unwritable relation metadata fails before changing checker values");
}

void materialization_failure() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& logic = install(*user_context);
    auto values = input(resource);
    put(values, "name", Value(resource, std::int64_t(42)));
    auto result = user_context->check_and_fix_values("Document", values);
    require(!result && logic.fix_calls == 0 && logic.check_calls == 0 && logic.model_calls == 1 &&
                logic.finalized && field(*logic.finalized, "name").try_i64() == 42 &&
                logic.finalized->fields.contains("account") &&
                field(values, "name").try_i64() == 42,
            "Materialization failure retains actual canonical input for final-value model checks");
    require(
        result.error().check_results().size() == 2 &&
            result.error().check_results()[0].rule == CheckRule::InvalidType &&
            result.error().check_results()[1].location.model_path(resource) == "name",
        "Materialization diagnostics and specific model findings keep their distinct locations");
}

void sparse_and_ownership() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& logic = install(*user_context);
    EntityValues values(std::allocator_arg, Allocator(resource));
    put(values, "id", Value(resource, std::uint64_t(7)));
    put(values, "account", Value(resource, std::uint64_t(1)));
    Value::List loaded(resource);
    loaded.emplace_back("id");
    loaded.emplace_back("account");
    put(values, "_loaded_fields", Value(resource, loaded));
    Value::List dirty(resource);
    put(values, "_dirty_fields", Value(resource, dirty));
    auto result = user_context->check_and_fix_values("Document", values);
    require(!result && !values.fields.contains("name") && !values.fields.contains("score") &&
                logic.fix_calls == 0 && logic.check_calls == 1 && logic.model_calls == 1 &&
                logic.loaded && logic.loaded->contains("account_id") &&
                !logic.loaded->contains("name"),
            "Sparse materialization defaults never become caller mutation intent");
    require(logic.finalized && !logic.finalized->fields.contains("name") &&
                logic.finalized->fields.contains("account") &&
                !logic.finalized->fields.contains("account_id"),
            "Final model checks borrow the canonical sparse payload");
    require(result.error().check_results().size() == 2 &&
                *result.error().check_results()[0].entity_type == "Document",
            "Required findings retain missing fields and their declaring model");
    auto& checker = user_context->make<CanonicalChecker>();
    checker.ownership = true;
    auto& registry = user_context->make<InMemoryCheckerRegistry>();
    registry.register_checker(*user_context, checker);
    user_context->set_checker_registry(*user_context, registry);
    values = input(resource);
    result = user_context->check_and_fix_values("Document", values);
    const auto& findings = result.error().check_results();
    require(findings.size() == 3 && *findings[0].entity_type == "Document" &&
                *findings[1].entity_type == "Document" && *findings[2].entity_type == "NestedModel",
            "Checker ownership fills absent/blank types and preserves explicit nested owners");
}

struct StoredDocument : save_fixture::Model {
    using Base = save_fixture::Model;
    static constexpr std::string_view ENTITY_NAME = "Document";
    static constexpr bool generated_ledger_carrier = true;
    EntityRuntimeState root;

    StoredDocument(std::allocator_arg_t, Allocator allocator)
        : Base(std::allocator_arg, allocator), root(std::allocator_arg, allocator) {}

    StoredDocument(std::allocator_arg_t, Allocator allocator, const StoredDocument& other)
        : Base(std::allocator_arg, allocator, other),
          root(std::allocator_arg, allocator, other.root) {}

    StoredDocument(StoredDocument&&) noexcept = default;

    std::optional<EntityRuntimeState> entity_runtime_state() const {
        return detail::clone_in(memory_resource(), root);
    }

    static EntityDescriptor entity_descriptor(Memory resource) {
        return Document::entity_descriptor(resource);
    }

    static Result<StoredDocument, EntityError> from_compact_row(Memory resource, CompactRow row) {
        StoredDocument result(std::allocator_arg, Allocator(resource));
        result.values.fields = row.into_map(resource);
        return Result<StoredDocument, EntityError>::ok(resource, std::move(result));
    }

    static Result<StoredDocument, EntityError>
    from_compact_row_with_context(Memory resource, CompactRow row, AnyRef) {
        return from_compact_row(resource, std::move(row));
    }
};

static_assert(Entity<StoredDocument>);

class StatementTrace {
public:
    explicit StatementTrace(sqlite3* handle) : handle_(handle) {
        require(sqlite3_trace_v2(handle_, SQLITE_TRACE_STMT, &observe, this) == SQLITE_OK,
                "Install a real SQLite statement observer");
    }

    ~StatementTrace() {
        sqlite3_trace_v2(handle_, 0, nullptr, nullptr);
    }

    unsigned calls = 0;

private:
    sqlite3* handle_;

    static int observe(unsigned, void* state, void*, void*) noexcept {
        ++static_cast<StatementTrace*>(state)->calls;
        return 0;
    }
};

void sqlite_save(bool outer = false) {
    using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;
    GlobalContext global;
    for (unsigned scenario = 0; scenario != 5; ++scenario) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        auto& logic = install(*user_context);
        logic.action = scenario == 1   ? Action::Repair
                       : scenario == 3 ? Action::RawNull
                                       : Action::Keep;
        auto& connection = user_context->make_resource<SqliteConnection>();
        auto& transport = user_context->make<SqliteMutationExecutor>(connection);
        use_sqlite_provider(*user_context, *user_context, transport);
        auto dialect = user_context->require_resource<SqliteDialect>();
        require(bool(dialect), "The provider installs its SQL dialect");
        auto& state = user_context->make<SqlExecutorState>();
        auto& store = user_context->make<InMemoryMetadataStore>();
        store.register_entity(Document::entity_descriptor(resource));
        auto& executor =
            user_context->make<Executor>(dialect.value().get(), transport, store, state);
        user_context->register_executor(*user_context, executor);
        unsigned policy_calls = 0;
        auto policies = user_context->make_ref<FunctionMutationPolicyRegistry>(
            [&](Memory, std::string_view) -> std::optional<MutationPolicyBorrow> {
                ++policy_calls;
                require(logic.check_calls == 1 && logic.model_calls == 1,
                        "Policy receives values only after finalized model validation");
                return {};
            });
        user_context->set_mutation_policy_registry(policies);
        auto handle = connection.native_handle();
        require(
            sqlite3_exec(
                handle,
                "CREATE TABLE cpp_document(id INTEGER PRIMARY KEY,version INTEGER,name TEXT NOT NULL,score INTEGER,updated INTEGER,stamp TEXT,account_id INTEGER);"
                "INSERT INTO cpp_document VALUES(7,1,'old',1,10,'old',1);",
                nullptr,
                nullptr,
                nullptr) == SQLITE_OK,
            "Initialize real SQLite rows");
        if (scenario == 4) {
            require(
                sqlite3_exec(
                    handle,
                    "CREATE TRIGGER reject_document_update BEFORE UPDATE ON cpp_document BEGIN SELECT RAISE(ABORT,'Reject this write'); END;",
                    nullptr,
                    nullptr,
                    nullptr) == SQLITE_OK,
                "Install a real provider failure after successful Fix and Policy");
        }
        StatementTrace trace(handle);
        unsigned save_statements = 0;
        StoredDocument document(std::allocator_arg, Allocator(resource));
        auto graph = node(resource, scenario == 0 ? "old" : "requested");
        document.values.fields = std::move(graph.values.fields);
        document.original = std::move(graph.original_values);
        document.dirty = std::move(graph.dirty_fields);
        EntityKey key(
            std::allocator_arg, Allocator(resource), "Document", Value(resource, std::uint64_t(7)));
        document.root.set_original_snapshot(*document.original);
        document.root.set_original_compact_row(
            "Document",
            CompactRow(std::allocator_arg, Allocator(resource), document.original->fields));
        document.root.set_original_version(key, 1);
        document.root.set(key, "name", document.values.fields.find("name")->second);
        auto retry_root = detail::clone_in(resource, document.root);
        Audited<StoredDocument> audited(std::allocator_arg,
                                        Allocator(resource),
                                        std::move(document),
                                        "Verify effective Context Fix on SQLite");
        if (outer) {
            const auto& begun = executor.begin(resource).wait();
            require(bool(begun), "The application opens its outer transaction");
            auto& transaction = begun.value().get();
            using Transaction = std::remove_reference_t<decltype(transaction)>;
            ResourceBorrow<Transaction> borrow(std::allocator_arg,
                                               Allocator(resource),
                                               transaction,
                                               detail::resource_arena(resource));
            trace.calls = 0;
            const auto& result =
                save_audited_ledger_entity_with_executor(std::move(audited), *user_context, borrow)
                    .wait();
            require(bool(result) == (scenario < 3),
                    "Outer Save rejects invalid values and provider failures");
            require(!transaction.consumed(), "Save never consumes its application's transaction");
            if (result) {
                require(result.value().ledger.has_value() == (scenario == 2),
                        "Only a real write returns an outer-owner pending ledger");
            }
            require(scenario == 2 || scenario == 4 || trace.calls == 0,
                    "No-op and rejected outer Save perform no SQL statement");
            save_statements = trace.calls;
            require(bool(transaction.commit(resource).wait()),
                    "The outer owner commits explicitly");
            if (result && result.value().ledger) {
                result.value().ledger->clear_committed();
            }
        } else {
            const auto& result =
                AuditedSaveExt<StoredDocument>::save(std::move(audited), *user_context).wait();
            require(bool(result) == (scenario < 3),
                    "Final-value and provider failures reject persistence");
            save_statements = trace.calls;
        }
        require(scenario != 3 || (policy_calls == 0 && save_statements == 0),
                "Rejected final Fix values reach neither Policy nor any SQLite statement");
        if (scenario < 2) {
            require(policy_calls == 0 && save_statements == 0,
                    "Restored changes skip Policy and every physical SQLite statement");
        }
        if (scenario >= 3) {
            require(!retry_root.get(key, "updated") && !retry_root.get(key, "stamp") &&
                        retry_root.get(key, "name"),
                    "Failure removes staged automatic fields and retains business retry intent");
        }
        sqlite3_stmt* statement = nullptr;
        require(sqlite3_prepare_v2(handle,
                                   "SELECT name,version,updated,stamp FROM cpp_document WHERE id=7",
                                   -1,
                                   &statement,
                                   nullptr) == SQLITE_OK,
                "Read actual persisted business and automatic values");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> cleanup(statement,
                                                                           &sqlite3_finalize);
        require(sqlite3_step(statement) == SQLITE_ROW, "The stored document remains present");
        std::string_view name(reinterpret_cast<const char*>(sqlite3_column_text(statement, 0)));
        require(name == (scenario == 2 ? "requested" : "old") &&
                    sqlite3_column_int64(statement, 2) == (scenario == 2 ? 99 : 10) &&
                    std::string_view(reinterpret_cast<const char*>(
                        sqlite3_column_text(statement, 3))) == (scenario == 2 ? "new" : "old"),
                "Real Save persists only finalized business edits and eligible automatic values");
        require(logic.check_calls == unsigned(scenario != 0) &&
                    logic.model_calls == unsigned(scenario != 0),
                "A proven unchanged graph skips validation; effective edits are validated once");
        require(sqlite3_column_int64(statement, 1) == (scenario == 2 ? 2 : 1),
                "Only an effective persisted edit advances the optimistic version");
        std::cout << "SQLite scenario " << scenario
                  << ": version=" << sqlite3_column_int64(statement, 1)
                  << ", updated=" << sqlite3_column_int64(statement, 2)
                  << ", policy_calls=" << policy_calls << ", save_statements=" << save_statements
                  << '\n';
    }
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Select one Checker mutation contract");
        std::string_view contract = argv[1];
        if (contract == "effective_intent") {
            effective_intent();
        } else if (contract == "split_legacy") {
            split_and_legacy();
        } else if (contract == "final_repairs") {
            final_repairs();
        } else if (contract == "automatic_failure") {
            automatic_failure();
        } else if (contract == "automatic_relation") {
            automatic_relation();
        } else if (contract == "callback_expiry") {
            callback_expiry();
        } else if (contract == "raw_intent") {
            raw_intent();
        } else if (contract == "isolated_ledger") {
            isolated_ledger();
        } else if (contract == "aliases") {
            aliases();
        } else if (contract == "canonical_callbacks") {
            canonical_callbacks();
        } else if (contract == "mapping_boundaries") {
            mapping_boundaries();
        } else if (contract == "materialization_failure") {
            materialization_failure();
        } else if (contract == "sparse_ownership") {
            sparse_and_ownership();
        } else if (contract == "sqlite_save") {
            sqlite_save();
        } else if (contract == "sqlite_outer_save") {
            sqlite_save(true);
        } else {
            throw std::invalid_argument("Unknown Checker mutation contract");
        }
        std::cout << "Rust 8.2.0 Checker mutation contract passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
