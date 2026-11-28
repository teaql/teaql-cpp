#include "../../examples/generated/include/cpp_examples.hpp"
#include "../../tests/support/save_preparation_fixture.hpp"
#include <teaql/runtime/detail/context_roots.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <array>
#include <iostream>
#include <memory>
#include <sqlite3.h>
#if defined(__unix__)
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

EntityDescriptor document(Memory resource, std::string_view name = "Document") {
    EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), name);
    descriptor.property("id", DataType::U64).id();
    descriptor.property("version", DataType::I64).version();
    descriptor.property("name", DataType::Text);
    descriptor.property("scope_id", DataType::U64, "physical_scope_column").context_root("Account");
    descriptor.relation("scope", "Account").local("scope_id").foreign("id");
    return descriptor;
}

void install(UserContext& user_context) {
    auto resource = user_context.memory_resource();
    auto& metadata = user_context.make<InMemoryMetadataStore>();
    metadata.register_entity(document(resource));
    metadata.register_entity(document(resource, "Product"));
    for (auto name : {"Parent", "Portfolio", "OrderLine"}) {
        EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), name);
        descriptor.property("id", DataType::U64).id();
        metadata.register_entity(std::move(descriptor));
    }
    user_context.set_metadata(user_context, metadata);
}

EntityKey key(Memory resource, std::string_view entity = "Document", std::uint64_t id = 42) {
    return EntityKey(std::allocator_arg, Allocator(resource), entity, Value(resource, id));
}

EntityValues values(Memory resource, const Value* owner) {
    EntityValues result(std::allocator_arg, Allocator(resource));
    if (owner) {
        result.fields.emplace(String("scope_id", resource), Value(resource, *owner));
    }
    return result;
}

EntitySnapshot snapshot(Memory resource, std::uint64_t owner = 1) {
    EntitySnapshot result(resource);
    result.fields.emplace(String("id", resource), Value(resource, std::uint64_t(42)));
    result.fields.emplace(String("version", resource), Value(resource, std::int64_t(1)));
    result.fields.emplace(String("scope_id", resource), Value(resource, owner));
    return result;
}

void violation(const RuntimeHookResult& result,
               Memory resource,
               CheckRule rule,
               std::string_view path,
               std::string_view entity = "Document") {
    check(!result && result.error().kind() == RuntimeError::Kind::Check &&
              result.error().check_results().size() == 1,
          "Context-root admission returns one structured finding");
    const auto& finding = result.error().check_results().front();
    check(finding.rule == rule && finding.entity_type && *finding.entity_type == entity &&
              finding.location.model_path(resource) == path,
          "Context-root findings retain canonical locations and declaring models");
    check(!finding.input_value && !finding.system_value,
          "Ownership findings must not disclose document or active-root IDs");
}

void metadata_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& retained = global.make<EntityDescriptor>(document(resource));
    check(
        *retained.require_property("scope_id").context_root_entity == "Account" &&
            retained.require_property("scope_id").context_root_entity->get_allocator().resource() ==
                global.memory_resource(),
        "Context-root metadata survives an explicit destination copy");
    for (unsigned mode = 0; mode != 3; ++mode) {
        PropertyDescriptor property(resource, "owner", DataType::U64);
        if (mode == 1) {
            property.id();
        } else if (mode == 2) {
            property.version();
        }
        bool failed = false;
        try {
            property.context_root(mode == 0 ? " \t\n " : "Account");
        } catch (const std::invalid_argument&) {
            failed = true;
        }
        check(failed && !property.context_root_entity,
              "Invalid contextual declarations fail before changing metadata");
    }
    user_context.reset();
    check(*retained.require_property("scope_id").context_root_entity == "Account",
          "Global metadata owns the contextual target after the source Context is destroyed");
}

void original_and_requested() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    user_context->with_active_root("Account", 1);
    auto resource = user_context->memory_resource();
    auto descriptor = document(resource);
    for (auto current : {0u, 1u, 2u}) {
        for (auto prior : {1u, 2u}) {
            Value owner(resource, current);
            auto input = values(resource, &owner);
            auto original = snapshot(resource, prior);
            auto before = detail::clone_in(resource, input);
            auto result = detail::validate_context_root_values(
                *user_context, descriptor, input, &original, false, ObjectLocation::root(resource));
            const bool allowed = current == 1 && prior == 1;
            check(result.is_ok() == allowed, "Both original and requested owners must match");
            if (!allowed) {
                violation(result, resource, CheckRule::ContextRootMismatch, "scope");
            }
            check(input == before, "Ownership admission must not alter requested values");
        }
    }
    Value owner(resource, std::uint64_t(1));
    auto input = values(resource, &owner);
    violation(detail::validate_context_root_values(
                  *user_context, descriptor, input, nullptr, false, ObjectLocation::root(resource)),
              resource,
              CheckRule::InvalidType,
              "scope");
    for (const auto& invalid : {Value(resource, "1"),
                                Value(resource, *Decimal::parse("1")),
                                Value(resource, std::int64_t(-1)),
                                Value(resource, 1.0),
                                Value(resource, TypedNull{DataType::U64})}) {
        auto candidate = values(resource, &invalid);
        violation(detail::validate_context_root_values(*user_context,
                                                       descriptor,
                                                       candidate,
                                                       nullptr,
                                                       true,
                                                       ObjectLocation::root(resource)),
                  resource,
                  CheckRule::ContextRootMismatch,
                  "scope");
    }
    for (unsigned mode = 0; mode != 5; ++mode) {
        Value empty(resource);
        if (mode == 2) {
            empty = Value(resource, std::uint64_t(0));
        } else if (mode == 3) {
            empty = Value(resource, std::int64_t(0));
        } else if (mode == 4) {
            empty = Value(resource, std::uint64_t(1));
        }
        auto candidate = values(resource, mode == 0 ? nullptr : &empty);
        auto result = detail::validate_context_root_values(
            *user_context, descriptor, candidate, nullptr, true, ObjectLocation::root(resource));
        check(result.is_ok(), "Only absent/null/zero CREATE ownership may await contextual Fix");
    }
}

void missing_context() {
    GlobalContext global;
    for (bool wrong_type : {false, true}) {
        auto user_context = global.make_user_context();
        if (wrong_type) {
            user_context->with_active_root("OtherType", 1);
        }
        auto resource = user_context->memory_resource();
        auto descriptor = document(resource);
        Value owner(resource, std::uint64_t(1));
        auto input = values(resource, &owner);
        auto original = snapshot(resource);
        auto at = ObjectLocation::root(resource).member("items").element(0);
        violation(detail::validate_context_root_values(
                      *user_context, descriptor, input, &original, false, at),
                  resource,
                  CheckRule::ContextRootMissing,
                  "items[0].scope");
    }
}

GraphNode graph_node(Memory resource, GraphOperation operation = GraphOperation::Upsert) {
    GraphNode node(std::allocator_arg, Allocator(resource), "Document");
    node.operation = operation;
    node.values.fields.emplace(String("id", resource), Value(resource, std::uint64_t(42)));
    node.values.fields.emplace(String("scope_id", resource), Value(resource, std::uint64_t(1)));
    node.original_values.emplace(snapshot(resource));
    return node;
}

void before_any_fix() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    user_context->with_active_root("Account", 2);
    install(*user_context);
    auto resource = user_context->memory_resource();
    auto& checker = user_context->make<save_fixture::Checker>("Parent", "fill");
    auto& registry = user_context->make<InMemoryCheckerRegistry>();
    registry.register_checker(*user_context, checker);
    user_context->set_checker_registry(*user_context, registry);
    for (auto operation : {GraphOperation::Upsert, GraphOperation::Remove}) {
        GraphNode parent(std::allocator_arg, Allocator(resource), "Parent");
        parent.relations.try_emplace(String("items", resource))
            .first->second.emplace_back(graph_node(resource, operation));
        auto before = detail::clone_in(resource, parent);
        auto result =
            detail::preflight_graph(*user_context, parent, ObjectLocation::root(resource));
        violation(result, resource, CheckRule::ContextRootMismatch, "items[0].scope");
        check(checker.calls.empty() && parent.values == before.values,
              "All ownership checks precede the parent Fix, including deleted children");
    }
    GraphNode reference(std::allocator_arg, Allocator(resource), "UnregisteredReference");
    reference.operation = GraphOperation::Reference;
    check(detail::preflight_graph(*user_context, reference, ObjectLocation::root(resource)).is_ok(),
          "An untouched reference does not require ownership metadata or full loading");
}

void pending_and_cancelled() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    user_context->with_active_root("Account", 2);
    install(*user_context);
    auto resource = user_context->memory_resource();
    auto& state = user_context->make<EntityRuntimeState>();
    auto original = snapshot(resource);
    CompactRow row(std::allocator_arg, Allocator(resource), original.fields);
    state.set_original_compact_row("Document", std::move(row));
    state.set(key(resource), "name", Value(resource, "pending"));
    GraphNode origin(std::allocator_arg, Allocator(resource), "Portfolio");
    origin.operation = GraphOperation::Reference;
    auto before = state.current_change_set();
    auto result = detail::validate_context_roots(
        *user_context, origin, ObjectLocation::root(resource), &state);
    violation(result, resource, CheckRule::ContextRootMismatch, "scope");
    check(state.current_change_set() == before, "Detached pending admission preserves the ledger");
    state.mark_as_delete(key(resource));
    violation(detail::validate_context_roots(
                  *user_context, origin, ObjectLocation::root(resource), &state),
              resource,
              CheckRule::ContextRootMismatch,
              "scope");
    state.mark_as_new(key(resource));
    check(detail::validate_context_roots(
              *user_context, origin, ObjectLocation::root(resource), &state)
              .is_ok(),
          "A new-then-deleted pending child is cancelled before ownership admission");
    origin.relations.try_emplace(String("items", resource))
        .first->second.emplace_back(graph_node(resource, GraphOperation::Remove));
    check(detail::validate_context_roots(
              *user_context, origin, ObjectLocation::root(resource), &state)
              .is_ok(),
          "Materialized cancelled children receive the same omission rule");
}

void dynamic_only() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    user_context->with_active_root("Account", 2);
    install(*user_context);
    auto resource = user_context->memory_resource();
    auto& state = user_context->make<EntityRuntimeState>();
    auto original = snapshot(resource);
    state.set_original_compact_row(
        "Document", CompactRow(std::allocator_arg, Allocator(resource), original.fields));
    const std::array fields{DynamicFieldDefinitions::Field{"note", DataType::Text}};
    auto definitions =
        DynamicFieldDefinitions::from_fields(resource, "Document", "context-root", fields);
    check(definitions.is_ok(), "Dynamic definitions are trusted test metadata");
    auto& owned = user_context->make<DynamicFieldDefinitions>(std::move(definitions).value());
    Value::Object empty(resource);
    auto loaded = DynamicFieldValues::from_values(resource, owned, empty);
    check(loaded.is_ok(), "Empty dynamic values preserve trusted field definitions");
    state.install_loaded_dynamic_fields(loaded.value());
    auto changed =
        state.update_dynamic_field(key(resource), "note", Value(resource, "pending note"));
    check(changed && changed.value(), "A dynamic-only pending change is staged");
    GraphNode origin(std::allocator_arg, Allocator(resource), "Portfolio");
    origin.operation = GraphOperation::Reference;
    violation(detail::validate_context_roots(
                  *user_context, origin, ObjectLocation::root(resource), &state),
              resource,
              CheckRule::ContextRootMismatch,
              "scope");
}

template <class T>
SmartList<T>
identities(Memory resource, std::initializer_list<std::uint64_t> ids, std::uint64_t view = 0) {
    SmartList<T> result(std::allocator_arg, Allocator(resource));
    for (auto id : ids) {
        result.data.emplace_back();
        result.data.back().updateId(id);
        result.data.back().root = std::move(result.data.back().root).with_json_view(view);
    }
    return result;
}

void selected_paths() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    user_context->with_active_root("Account", 2);
    install(*user_context);
    auto resource = user_context->memory_resource();
    auto& state = user_context->make<EntityRuntimeState>();
    Record original(resource);
    original.emplace(String("id", resource), Value(resource, std::uint64_t(9)));
    original.emplace(String("scope_id", resource), Value(resource, std::uint64_t(1)));
    state.set_original_compact_row("Product",
                                   CompactRow(std::allocator_arg, Allocator(resource), original));
    state.set(key(resource, "Product", 9), "name", Value(resource, "pending"));
    EntityGraphBuilder graph(std::allocator_arg, Allocator(resource));
    graph.install_typed_relation_list(
        "Portfolio", 1, "parent_list", identities<cpp_examples::OrderLine>(resource, {10, 20}));
    graph.install_typed_relation_list(
        "OrderLine", 20, "documents", identities<cpp_examples::Product>(resource, {9}));
    check(state.freeze_graph(std::move(graph)).is_ok(), "Selected graph is frozen once");
    GraphNode node(std::allocator_arg, Allocator(resource), "Portfolio");
    node.operation = GraphOperation::Reference;
    node.values.fields.emplace(String("id", resource), Value(resource, std::uint64_t(1)));
    GraphNode child(std::allocator_arg, Allocator(resource), "Product");
    child.values.fields = clone_record(resource, original);
    child.original_values.emplace(resource, original);
    node.relations.try_emplace(String("documents", resource))
        .first->second.emplace_back(std::move(child));
    auto before = state.current_change_set();
    auto base = ObjectLocation::root(resource).member("batch").element(2);
    violation(detail::validate_context_roots(*user_context, node, base, &state),
              resource,
              CheckRule::ContextRootMismatch,
              "batch[2].parent_list[1].documents[0].scope",
              "Product");
    EntityRuntimeState empty(std::allocator_arg, Allocator(resource));
    violation(
        detail::validate_context_roots(*user_context, node, ObjectLocation::root(resource), &empty),
        resource,
        CheckRule::ContextRootMismatch,
        "documents[0].scope",
        "Product");
    auto& materialized = node.relations.find("documents")->second.front();
    materialized.values.fields.insert_or_assign(String("scope_id", resource),
                                                Value(resource, std::uint64_t(2)));
    materialized.original_values->fields.insert_or_assign(String("scope_id", resource),
                                                          Value(resource, std::uint64_t(2)));
    violation(detail::validate_context_roots(*user_context, node, base, &state),
              resource,
              CheckRule::ContextRootMismatch,
              "batch[2].parent_list[1].documents[0].scope",
              "Product");
    node.relations.clear();
    violation(
        detail::validate_context_roots(*user_context, node, ObjectLocation::root(resource), &state),
        resource,
        CheckRule::ContextRootMismatch,
        "parent_list[1].documents[0].scope",
        "Product");
    check(state.current_change_set() == before,
          "Loaded-path diagnostics do not change mutation intent");
}

void layout_and_views() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    Ref<EntityRuntimeState> retained;
    {
        auto state =
            EntityRuntimeState(std::allocator_arg, Allocator(resource)).with_json_view(100);
        auto graph = EntityGraphBuilder::for_json_read(resource);
        auto parents = identities<cpp_examples::OrderLine>(resource, {10}, 1);
        auto second = identities<cpp_examples::OrderLine>(resource, {10}, 2);
        parents.data.emplace_back(std::move(second.data.front()));
        graph.install_json_relation_list(100, "Portfolio", 1, "parents", std::move(parents));
        graph.install_json_relation_list(
            2, "OrderLine", 10, "documents", identities<cpp_examples::Product>(resource, {9}, 3));
        check(state.freeze_graph(std::move(graph)).is_ok(), "JSON view graph freezes");
        EntityRuntimeState::Keys wanted(resource);
        wanted.emplace(key(resource, "Product", 9));
        auto locations = detail::EntityRuntimeAccess::loaded_object_locations(
            state, key(resource, "Portfolio", 1), wanted);
        check(locations.size() == 1 &&
                  locations.begin()->second.model_path(resource) == "parents[1].documents[0]",
              "Equal identities in distinct JSON views remain distinct traversal coordinates");
        retained = user_context->make_global<EntityRuntimeState>(state);
    }
    user_context.reset();
    auto next_user_context = global.make_user_context();
    auto& copied = next_user_context->get(next_user_context->rebind_global(retained));
    auto next_resource = next_user_context->memory_resource();
    EntityRuntimeState::Keys next_wanted(next_resource);
    next_wanted.emplace(key(next_resource, "Product", 9));
    auto copied_paths = detail::EntityRuntimeAccess::loaded_object_locations(
        copied, key(next_resource, "Portfolio", 1), next_wanted);
    check(
        copied_paths.size() == 1 &&
            copied_paths.begin()->second.model_path(next_resource) == "parents[1].documents[0]",
        "Explicit cross-domain graph copies preserve lazy identity visitors and independent storage");
}

void stable_shortest_paths() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& state = user_context->make<EntityRuntimeState>();
    EntityGraphBuilder graph(std::allocator_arg, Allocator(resource));
    graph.install_relation_list(
        "Portfolio", 1, "a_plain", identities<cpp_examples::Product>(resource, {9}));
    graph.install_typed_relation_list(
        "Portfolio", 1, "a_deep", identities<cpp_examples::OrderLine>(resource, {20}));
    graph.install_typed_relation_list(
        "OrderLine", 20, "documents", identities<cpp_examples::Product>(resource, {9}));
    graph.install_typed_relation_list(
        "Portfolio", 1, "z_list", identities<cpp_examples::Product>(resource, {9}));
    auto document = identities<cpp_examples::Product>(resource, {9});
    graph.install_typed_relation_option(
        "Portfolio",
        1,
        "document",
        std::optional<cpp_examples::Product>(std::move(document.data.front())));
    auto cycle = identities<cpp_examples::Product>(resource, {9});
    graph.install_typed_relation_option(
        "Product", 9, "loop", std::optional<cpp_examples::Product>(std::move(cycle.data.front())));
    check(state.freeze_graph(std::move(graph)).is_ok(), "A mixed-cardinality cyclic graph freezes");
    EntityRuntimeState::Keys wanted(resource);
    wanted.emplace(key(resource, "Product", 9));
    wanted.emplace(key(resource, "Product", 999));
    auto paths = detail::EntityRuntimeAccess::loaded_object_locations(
        state, key(resource, "Portfolio", 1), wanted);
    check(
        paths.size() == 1 && paths.begin()->second.model_path(resource) == "document",
        "Stable shortest paths skip untyped payloads, preserve to-one cardinality and terminate on cycles");
}

#if defined(__unix__)
struct ClosingProduct : cpp_examples::Product {
    using Product::Product;
    UserContext* user_context = nullptr;

    bool is_field_loaded(std::string_view name) const {
        if (name == "id" && user_context) {
            user_context->close();
        }
        return Product::is_field_loaded(name);
    }

    static Result<ClosingProduct, EntityError> from_compact_row(Memory, CompactRow) {
        throw std::logic_error("Identity callback fixture must not decode rows");
    }

    static Result<ClosingProduct, EntityError>
    from_compact_row_with_context(Memory, CompactRow, AnyRef) {
        throw std::logic_error("Identity callback fixture must not decode rows");
    }
};

void reentrant_identity() {
    auto process = fork();
    check(process >= 0, "Create an owned callback-lifecycle probe");
    if (process == 0) {
        std::set_terminate([] {
            std::_Exit(86);
        });
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        auto& state = user_context->make<EntityRuntimeState>();
        SmartList<ClosingProduct> children(std::allocator_arg, Allocator(resource));
        children.data.emplace_back();
        children.data.back().updateId(9);
        children.data.back().user_context = user_context.get();
        EntityGraphBuilder graph(std::allocator_arg, Allocator(resource));
        graph.install_typed_relation_list("Portfolio", 1, "items", std::move(children));
        check(state.freeze_graph(std::move(graph)).is_ok(), "Freeze the callback probe graph");
        EntityRuntimeState::Keys wanted(resource);
        wanted.emplace(key(resource, "Product", 9));
        (void)detail::EntityRuntimeAccess::loaded_object_locations(
            state, key(resource, "Portfolio", 1), wanted);
        std::_Exit(87);
    }
    int status = 0;
    check(waitpid(process, &status, 0) == process, "Reap only this probe's child process");
    check(WIFEXITED(status) && WEXITSTATUS(status) == 86,
          "Reentrant Context close terminates before an identity callback can free its own data");
}
#endif

void ledger_vocabulary() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto descriptor = document(resource);
    auto name = detail::canonical_field_from_storage(resource, descriptor, "scope_id");
    check(name && name.value() == "scope",
          "Storage fields resolve to canonical relationship names");
    MutationValues changes(resource);
    changes.fields.emplace(String("scope", resource), Value(resource, std::uint64_t(1)));
    auto mapped = detail::storage_values_from_ledger(resource, descriptor, changes);
    check(mapped && mapped.value().fields.contains("scope_id") && changes.fields.contains("scope"),
          "Canonical ledger fields map into independent storage values");
    changes.fields.emplace(String("scope_id", resource), Value(resource, std::uint64_t(1)));
    check(detail::storage_values_from_ledger(resource, descriptor, changes).is_err(),
          "Even equal-value aliases cannot erase duplicate mutation intent");
    descriptor.relation("other_scope", "Account").local("scope_id").foreign("id");
    check(detail::canonical_field_from_storage(resource, descriptor, "scope_id").is_err(),
          "Ambiguous canonical ownership is rejected explicitly");
}

struct RootedOrder : save_fixture::Model {
    using Base = save_fixture::Model;
    static constexpr std::string_view ENTITY_NAME = "Order";

    RootedOrder(std::allocator_arg_t, Allocator allocator) : Base(std::allocator_arg, allocator) {}

    RootedOrder(std::allocator_arg_t, Allocator allocator, const RootedOrder& other)
        : Base(std::allocator_arg, allocator, other) {}

    RootedOrder(RootedOrder&&) noexcept = default;

    static EntityDescriptor entity_descriptor(Memory resource) {
        auto descriptor = Base::entity_descriptor(resource);
        descriptor.name = ENTITY_NAME;
        descriptor.table("rooted_order");
        descriptor.property("scope_id", DataType::U64).context_root("Account");
        descriptor.relation("scope", "Account").local("scope_id").foreign("id");
        return descriptor;
    }

    static Result<RootedOrder, EntityError> from_compact_row(Memory resource, CompactRow row) {
        RootedOrder result(std::allocator_arg, Allocator(resource));
        result.values.fields = row.into_map(resource);
        return Result<RootedOrder, EntityError>::ok(resource, std::move(result));
    }

    static Result<RootedOrder, EntityError>
    from_compact_row_with_context(Memory resource, CompactRow row, AnyRef) {
        return from_compact_row(resource, std::move(row));
    }
};

static_assert(Entity<RootedOrder>);

class StatementTrace {
public:
    explicit StatementTrace(sqlite3* handle) : handle_(handle) {
        if (sqlite3_trace_v2(handle_, SQLITE_TRACE_STMT, &observe, this) != SQLITE_OK) {
            throw std::runtime_error("Install SQLite statement trace");
        }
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

void sqlite_save_admission() {
    using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;
    GlobalContext global;
    for (unsigned mode = 0; mode != 4; ++mode) {
        auto user_context = global.make_user_context();
        user_context->with_active_root("Account", mode == 0 ? 2 : 1);
        auto resource = user_context->memory_resource();
        auto& metadata = user_context->make<InMemoryMetadataStore>();
        metadata.register_entity(RootedOrder::entity_descriptor(resource));
        EntityDescriptor account(std::allocator_arg, Allocator(resource), "Account");
        account.property("id", DataType::U64).id();
        metadata.register_entity(std::move(account));
        user_context->set_metadata(*user_context, metadata);
        auto& connection = user_context->make_resource<SqliteConnection>();
        auto& transport = user_context->make<SqliteMutationExecutor>(connection);
        use_sqlite_provider(*user_context, *user_context, transport);
        auto dialect = user_context->require_resource<SqliteDialect>();
        check(dialect.is_ok(), "The SQLite provider installs its distinct SQL dialect");
        auto& state = user_context->make<SqlExecutorState>();
        auto& executor =
            user_context->make<Executor>(dialect.value().get(), transport, metadata, state);
        user_context->register_executor(*user_context, executor);
        auto& checker = user_context->make<save_fixture::Checker>("Order", "fill");
        auto& checkers = user_context->make<InMemoryCheckerRegistry>();
        checkers.register_checker(*user_context, checker);
        user_context->set_checker_registry(*user_context, checkers);
        unsigned policy_calls = 0;
        auto policies = user_context->make_ref<FunctionMutationPolicyRegistry>(
            [&](Memory, std::string_view) -> std::optional<MutationPolicyBorrow> {
                ++policy_calls;
                return {};
            });
        user_context->set_mutation_policy_registry(policies);
        auto* handle = connection.native_handle();
        check(
            sqlite3_exec(
                handle,
                "CREATE TABLE rooted_order(id INTEGER PRIMARY KEY,version INTEGER,name TEXT,scope_id INTEGER);"
                "INSERT INTO rooted_order VALUES(42,1,'old',1);"
                "CREATE TABLE account_data(id INTEGER PRIMARY KEY);INSERT INTO account_data VALUES(1),(2);",
                nullptr,
                nullptr,
                nullptr) == SQLITE_OK,
            "Initialize the retained-row SQLite fixture");
        auto& trace = user_context->make_resource<StatementTrace>(handle);
        RootedOrder order(std::allocator_arg, Allocator(resource));
        order.values.fields.emplace(String("id", resource), Value(resource, std::uint64_t(42)));
        order.values.fields.emplace(String("version", resource), Value(resource, std::int64_t(1)));
        order.values.fields.emplace(String("name", resource), Value(resource, "requested"));
        order.values.fields.emplace(String("scope_id", resource),
                                    Value(resource, std::uint64_t(mode < 2 ? 2 : 1)));
        order.dirty.emplace(resource);
        order.dirty->emplace("name");
        order.original.emplace(resource, order.values.fields);
        order.original->fields.insert_or_assign(String("name", resource), Value(resource, "old"));
        order.original->fields.insert_or_assign(String("scope_id", resource),
                                                Value(resource, std::uint64_t(1)));
        if (mode == 2) {
            order.original->fields.erase(String("scope_id", resource));
        }
        auto audited = Audited<RootedOrder>(std::allocator_arg,
                                            Allocator(resource),
                                            std::move(order),
                                            "Verify ownership before customizable execution");
        auto& result = AuditedSaveExt<RootedOrder>::save(std::move(audited), *user_context).wait();
        if (mode != 3) {
            check(!result && result.error().kind() == RuntimeError::Kind::Check &&
                      checker.calls.empty() && policy_calls == 0 && trace.calls == 0,
                  "Invalid ownership reaches no Fix, Policy lookup or physical SQLite statement");
        } else {
            if (!result) {
                std::cerr << result.error().to_string(resource) << '\n';
            }
            check(
                result.is_ok() && !checker.calls.empty() && policy_calls != 0 && trace.calls != 0,
                "Matching ownership continues through the real runtime, Policy and SQLite provider");
        }
        sqlite3_stmt* raw = nullptr;
        check(sqlite3_prepare_v2(handle,
                                 "SELECT name,version,scope_id FROM rooted_order WHERE id=42",
                                 -1,
                                 &raw,
                                 nullptr) == SQLITE_OK,
              "Read back the physical row");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw, sqlite3_finalize);
        check(sqlite3_step(statement.get()) == SQLITE_ROW,
              "The ownership fixture retains exactly its original document identity");
        auto name = std::string_view(
            reinterpret_cast<const char*>(sqlite3_column_text(statement.get(), 0)));
        check(
            name == (mode == 3 ? "fixed" : "old") &&
                sqlite3_column_int64(statement.get(), 1) == (mode == 3 ? 2 : 1) &&
                sqlite3_column_int64(statement.get(), 2) == 1,
            "Rejected saves leave the row/version/owner untouched; valid saves use optimistic versions");
    }
    check(global.live_user_bytes() == 0,
          "SQLite callbacks and resources close before all UserContext blocks return");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify one Context-root contract");
        }
        const auto mode = std::string_view(argv[1]);
        if (mode == "metadata") {
            metadata_contract();
        } else if (mode == "owners") {
            original_and_requested();
        } else if (mode == "missing") {
            missing_context();
        } else if (mode == "before_fix") {
            before_any_fix();
        } else if (mode == "pending") {
            pending_and_cancelled();
        } else if (mode == "dynamic") {
            dynamic_only();
        } else if (mode == "selected_paths") {
            selected_paths();
        } else if (mode == "views_retention") {
            layout_and_views();
        } else if (mode == "shortest_paths") {
            stable_shortest_paths();
        } else if (mode == "vocabulary") {
            ledger_vocabulary();
        } else if (mode == "sqlite_save") {
            sqlite_save_admission();
#if defined(__unix__)
        } else if (mode == "reentrant_identity") {
            reentrant_identity();
#endif
        } else {
            throw std::invalid_argument("Unknown Context-root contract");
        }
        std::cout << "Rust 8.2.0 Context-root contract passed: " << mode << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
