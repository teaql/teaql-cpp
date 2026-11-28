#include "../../tests/support/audited_save_fixture.hpp"
#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/provider_sqlite/dialect.hpp>
#include <teaql/sql/executor.hpp>
#include <teaql/runtime/graph_debug.hpp>
#include <array>
#include <iostream>
#include <limits>
#include <memory>
#include <sqlite3.h>
#include <type_traits>

namespace {
using namespace teaql;
using Access = detail::EntityDataServiceAccess;
using Model = audited_fixture::Model;
using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;

void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

const Value& field(const Record& values, std::string_view name) {
    auto found = values.find(name);
    require(found != values.end(), "A required recovery fixture field is present");
    return found->second;
}

const Value& field(const MutationValues& values, std::string_view name) {
    const auto* found = values.get(name);
    require(found != nullptr, "A required recovery fixture field is present");
    return *found;
}

struct PolicyState {
    using allocator_type = Allocator;
    Vector<MutationPlan> plans;
    bool deny = false;
    EntityRuntimeState* mutation_root = nullptr;

    PolicyState(std::allocator_arg_t, Allocator allocator) : plans(allocator.resource()) {}
};

struct Policy final : MutationPolicy {
    PolicyState& state;

    explicit Policy(PolicyState& state) : state(state) {}

    MutationPolicyIdentity identity(Memory resource) const override {
        return MutationPolicyIdentity(
            std::allocator_arg, Allocator(resource), "recovery_policy", "1", "recovery_scope");
    }

    MutationDecision
    review(Memory resource, const UserContext&, const MutationPlan& plan) const override {
        state.plans.emplace_back(plan);
        if (state.mutation_root) {
            EntityKey key(std::allocator_arg,
                          Allocator(resource),
                          "Order",
                          Value(resource, std::uint64_t(7)));
            state.mutation_root->set(key, "name", Value(resource, "Unreviewed callback value"));
        }
        return state.deny
                   ? MutationDecision::deny(resource, "RECOVERY_DENIED", "Recovery denied", {})
                   : MutationDecision::allow(resource);
    }
};

struct Fixture {
    GlobalContext global;
    decltype(global.make_user_context()) user_context = global.make_user_context();
    Memory resource = user_context->memory_resource();
    SqliteConnection& connection = user_context->make_resource<SqliteConnection>();
    SqliteMutationExecutor& transport = user_context->make<SqliteMutationExecutor>(connection);
    SqliteDialect& dialect = user_context->make_resource<SqliteDialect>();
    InMemoryMetadataStore& metadata = user_context->make<InMemoryMetadataStore>();
    SqlExecutorState& sql_state = user_context->make<SqlExecutorState>();
    mutation_fixture::State& events = user_context->make<mutation_fixture::State>();
    PolicyState& policy = user_context->make<PolicyState>();
    Executor* executor = nullptr;

    explicit Fixture(bool relations = false, bool masked = false) {
        user_context->disable_sql_log();
        auto descriptor = Model::entity_descriptor(resource);
        descriptor.table("recovery_orders");
        if (masked) {
            descriptor.mask_fields({"name"});
        }
        if (relations) {
            descriptor.property("parent_id", DataType::U64);
            auto& children = descriptor.relation("children", "Order");
            children.local_key = "id";
            children.foreign_key = "parent_id";
            children.many = true;
        }
        metadata.register_entity(std::move(descriptor));
        user_context->set_metadata(*user_context, metadata);
        auto& sink = user_context->make_resource<mutation_fixture::Sink>(events);
        user_context->set_event_sink(*user_context, sink);
        auto& reviewer = user_context->make_resource<Policy>(policy);
        auto owner = &detail::resource_arena(resource);
        auto registry = user_context->make_ref<FunctionMutationPolicyRegistry>(
            [&reviewer, owner](Memory destination,
                               std::string_view) -> std::optional<MutationPolicyBorrow> {
                return MutationPolicyBorrow(
                    std::allocator_arg, Allocator(destination), reviewer, *owner);
            });
        user_context->set_mutation_policy_registry(registry);
        executor = &user_context->make<Executor>(dialect, transport, metadata, sql_state);
        user_context->register_executor(*user_context, *executor);
        sql("CREATE TABLE recovery_orders(id INTEGER PRIMARY KEY,version INTEGER,name TEXT,parent_id INTEGER);"
            "INSERT INTO recovery_orders VALUES(7,-6,'Old',NULL);"
            "INSERT INTO recovery_orders VALUES(8,-8,'Child',7)");
    }

    void sql(const char* text) {
        require(sqlite3_exec(connection.native_handle(), text, nullptr, nullptr, nullptr) ==
                    SQLITE_OK,
                "Execute recovery fixture setup");
    }

    EntityKey key(std::uint64_t id = 7, std::string_view entity = "Order") const {
        return EntityKey(std::allocator_arg, Allocator(resource), entity, Value(resource, id));
    }

    Record read_row(std::string_view table, std::uint64_t id, std::string_view foreign = {}) const {
        String query("SELECT version,name", resource);
        if (!foreign.empty()) {
            query += ',';
            query += foreign;
        }
        query += " FROM ";
        query += table;
        query += " WHERE id=?";
        sqlite3_stmt* statement = nullptr;
        require(sqlite3_prepare_v2(
                    connection.native_handle(), query.c_str(), -1, &statement, nullptr) ==
                    SQLITE_OK,
                "Prepare recovery readback");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> cleanup(statement,
                                                                           &sqlite3_finalize);
        sqlite3_bind_int64(statement, 1, static_cast<sqlite3_int64>(id));
        require(sqlite3_step(statement) == SQLITE_ROW, "The selected recovery row exists");
        Record result(resource);
        result.emplace("id", Value(resource, id));
        result.emplace("version",
                       Value(resource, std::int64_t(sqlite3_column_int64(statement, 0))));
        auto text = reinterpret_cast<const char*>(sqlite3_column_text(statement, 1));
        result.emplace("name",
                       Value(resource, std::string_view(text, sqlite3_column_bytes(statement, 1))));
        if (!foreign.empty()) {
            result.emplace(String(foreign, resource),
                           Value(resource, std::uint64_t(sqlite3_column_int64(statement, 2))));
        }
        return result;
    }

    Record row(std::uint64_t id = 7) const {
        return read_row("recovery_orders", id);
    }

    Record line_row(std::uint64_t id) const {
        return read_row("recovery_lines", id, "order_id");
    }

    bool line_exists(std::uint64_t id) const {
        sqlite3_stmt* statement = nullptr;
        require(sqlite3_prepare_v2(connection.native_handle(),
                                   "SELECT COUNT(*) FROM recovery_lines WHERE id=?",
                                   -1,
                                   &statement,
                                   nullptr) == SQLITE_OK,
                "Prepare line existence check");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> cleanup(statement,
                                                                           &sqlite3_finalize);
        sqlite3_bind_int64(statement, 1, static_cast<sqlite3_int64>(id));
        require(sqlite3_step(statement) == SQLITE_ROW, "Read line existence");
        return sqlite3_column_int64(statement, 0) != 0;
    }

    void install_lines() {
        auto descriptor = Model::entity_descriptor(resource);
        descriptor.table("recovery_orders");
        auto& lines = descriptor.relation("lines", "Line");
        lines.local_key = "id";
        lines.foreign_key = "order_id";
        lines.many = true;
        metadata.register_entity(std::move(descriptor));
        EntityDescriptor line(std::allocator_arg, Allocator(resource), "Line");
        line.table("recovery_lines");
        line.property("id", DataType::U64).id();
        line.property("version", DataType::I64).version();
        line.property("name", DataType::Text);
        line.property("order_id", DataType::U64);
        metadata.register_entity(std::move(line));
        sql("CREATE TABLE recovery_lines(id INTEGER PRIMARY KEY,version INTEGER,name TEXT,order_id INTEGER)");
        sql("INSERT INTO recovery_lines VALUES(7,-8,'Archived line',7),(9,3,'Old line',7),(10,2,'Removed line',7)");
    }

    Model input(EntityRuntimeState& root,
                bool edited = false,
                GraphOperation operation = GraphOperation::Recover) {
        Model model(std::allocator_arg, Allocator(resource));
        model.values.fields = row();
        model.original.emplace(resource, model.values.fields);
        root.set_original_snapshot(*model.original);
        root.set_original_compact_row(
            "Order", CompactRow(std::allocator_arg, Allocator(resource), model.values.fields));
        root.set_original_version(key(), *field(model.values.fields, "version").try_i64());
        if (operation == GraphOperation::Recover) {
            root.mark_as_recover(key());
        }
        model.runtime.emplace(std::allocator_arg, Allocator(resource), root);
        model.dirty.emplace(resource);
        if (edited) {
            model.values.fields.insert_or_assign(String("name", resource),
                                                 Value(resource, "Corrected"));
            model.dirty->emplace("name");
            root.set(key(), "name", Value(resource, "Corrected"));
        }
        return model;
    }

    GraphNode graph(bool nested = false) const {
        GraphNode node(std::allocator_arg, Allocator(resource), "Order");
        node.recover()
            .value("id", std::uint64_t(7))
            .value("version", std::int64_t(-6))
            .value("name", "Corrected");
        node.set_comment("Recover the selected graph");
        node.dirty_fields.emplace(resource);
        node.dirty_fields->emplace("name");
        if (nested) {
            GraphNode child(std::allocator_arg, Allocator(resource), "Order");
            child.recover()
                .value("id", std::uint64_t(8))
                .value("version", std::int64_t(-8))
                .value("name", "Corrected child");
            child.dirty_fields.emplace(resource);
            child.dirty_fields->emplace("name");
            node.relation("children", std::move(child));
        }
        return node;
    }

    void original_version(std::int64_t version) {
        sqlite3_stmt* statement = nullptr;
        require(sqlite3_prepare_v2(connection.native_handle(),
                                   "UPDATE recovery_orders SET version=? WHERE id=7",
                                   -1,
                                   &statement,
                                   nullptr) == SQLITE_OK,
                "Prepare an original lifecycle state");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> cleanup(statement,
                                                                           &sqlite3_finalize);
        sqlite3_bind_int64(statement, 1, version);
        require(sqlite3_step(statement) == SQLITE_DONE, "Install the original lifecycle state");
    }
};

struct Trace {
    sqlite3* handle;
    unsigned statements = 0, updates = 0;
    unsigned row_updates = 0, row_inserts = 0, row_deletes = 0;
    unsigned reads = 0, begins = 0, commits = 0, rollbacks = 0;

    explicit Trace(sqlite3* handle) : handle(handle) {
        require(sqlite3_trace_v2(handle, SQLITE_TRACE_STMT, &observe, this) == SQLITE_OK,
                "Observe actual recovery SQL");
        sqlite3_update_hook(handle, &observe_row, this);
    }

    ~Trace() {
        sqlite3_trace_v2(handle, 0, nullptr, nullptr);
        sqlite3_update_hook(handle, nullptr, nullptr);
    }

    static int observe(unsigned, void* owner, void* statement, void*) noexcept {
        auto& trace = *static_cast<Trace*>(owner);
        ++trace.statements;
        const char* sql = sqlite3_sql(static_cast<sqlite3_stmt*>(statement));
        if (sql) {
            const auto text = std::string_view(sql);
            if (text.starts_with("UPDATE recovery_orders")) {
                ++trace.updates;
            } else if (text.starts_with("SELECT")) {
                ++trace.reads;
            } else if (text.starts_with("BEGIN")) {
                ++trace.begins;
            } else if (text.starts_with("COMMIT")) {
                ++trace.commits;
            } else if (text.starts_with("ROLLBACK")) {
                ++trace.rollbacks;
            }
        }
        return 0;
    }

    static void observe_row(
        void* owner, int operation, const char*, const char* table, sqlite3_int64) noexcept {
        if (!table || (std::string_view(table) != "recovery_orders" &&
                       std::string_view(table) != "recovery_lines")) {
            return;
        }
        auto& trace = *static_cast<Trace*>(owner);
        if (operation == SQLITE_UPDATE) {
            ++trace.row_updates;
        } else if (operation == SQLITE_INSERT) {
            ++trace.row_inserts;
        } else if (operation == SQLITE_DELETE) {
            ++trace.row_deletes;
        }
    }
};

struct LifecycleChecks {
    using allocator_type = Allocator;
    Vector<EntityKey> fixed;

    LifecycleChecks(std::allocator_arg_t, Allocator allocator) : fixed(allocator.resource()) {}
};

struct LifecycleChecker final : Checker {
    LifecycleChecks& state;
    std::string_view name;

    LifecycleChecker(LifecycleChecks& state, std::string_view name) : state(state), name(name) {}

    std::string_view entity() const override {
        return name;
    }

    void check_and_fix(const UserContext&,
                       EntityValues&,
                       const ObjectLocation&,
                       CheckResults&) const override {}

    void check_and_fix_for_mutation(const UserContext&,
                                    EntityValues& values,
                                    const ObjectLocation&,
                                    CheckResults&,
                                    bool changed) const override {
        if (changed || check_object_status(values) == CheckObjectStatus::Create) {
            state.fixed.emplace_back(name, field(values.fields, "id"));
        }
    }
};

struct MixedLifecycle {
    Fixture fixture;
    EntityRuntimeState& root = fixture.user_context->make<EntityRuntimeState>();
    Model model;
    LifecycleChecks& checks = fixture.user_context->make<LifecycleChecks>();

    static Model prepare(Fixture& fixture, EntityRuntimeState& root, bool edited) {
        fixture.install_lines();
        fixture.original_version(1);
        return fixture.input(root, edited, GraphOperation::Upsert);
    }

    explicit MixedLifecycle(bool edited = true) : model(prepare(fixture, root, edited)) {
        auto& registry = fixture.user_context->make<InMemoryCheckerRegistry>();
        for (auto name : {std::string_view("Order"), std::string_view("Line")}) {
            auto& checker = fixture.user_context->make_resource<LifecycleChecker>(checks, name);
            registry.register_checker(*fixture.user_context, checker);
        }
        fixture.user_context->set_checker_registry(*fixture.user_context, registry);
    }

    void persisted(std::uint64_t id, GraphOperation operation, std::string_view name = {}) {
        auto& child = fixture.user_context->make<EntityRuntimeState>();
        auto values = fixture.line_row(id);
        auto key = fixture.key(id, "Line");
        child.set_original_compact_row(
            "Line", CompactRow(std::allocator_arg, Allocator(fixture.resource), values));
        child.set_original_version(key, *field(values, "version").try_i64());
        if (operation == GraphOperation::Remove) {
            child.mark_as_delete(key);
        } else {
            if (operation == GraphOperation::Recover) {
                child.mark_as_recover(key);
            }
            child.set(key, "name", Value(fixture.resource, name));
        }
        root.adopt_mutations_from(child);
    }

    void created(std::uint64_t id, bool cancelled = false) {
        auto& child = fixture.user_context->make<EntityRuntimeState>();
        auto key = fixture.key(id, "Line");
        Record original(fixture.resource);
        original.emplace("id", Value(fixture.resource, id));
        original.emplace("version", Value(fixture.resource, std::int64_t(0)));
        original.emplace("order_id", Value(fixture.resource, std::uint64_t(7)));
        original.emplace("name",
                         Value(fixture.resource, cancelled ? "Cancelled line" : "Created line"));
        child.set_original_compact_row(
            "Line", CompactRow(std::allocator_arg, Allocator(fixture.resource), original));
        child.mark_as_new(key);
        for (const auto& [name, value] : original) {
            child.set(key, name, value);
        }
        if (cancelled) {
            child.set(key, "name", Value(fixture.resource, false));
            child.mark_as_delete(key);
        }
        root.adopt_mutations_from(child);
    }

    void stage() {
        persisted(7, GraphOperation::Recover, "Recovered line");
        persisted(9, GraphOperation::Upsert, "Updated line");
        persisted(10, GraphOperation::Remove);
        created(11);
        created(12, true);
    }

    auto& save(std::string_view reason) {
        Audited<Model> audited(
            std::allocator_arg, Allocator(fixture.resource), std::move(model), reason);
        return AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context);
    }

    void persisted_outcome() const {
        require(
            field(fixture.row(), "version").try_i64() == 2 &&
                field(fixture.row(), "name").try_text() == "Corrected" &&
                field(fixture.line_row(7), "version").try_i64() == 9 &&
                field(fixture.line_row(7), "name").try_text() == "Recovered line" &&
                field(fixture.line_row(9), "version").try_i64() == 4 &&
                field(fixture.line_row(9), "name").try_text() == "Updated line" &&
                field(fixture.line_row(10), "version").try_i64() == -3 &&
                field(fixture.line_row(11), "version").try_i64() == 1 &&
                field(fixture.line_row(11), "order_id").try_u64() == 7 && !fixture.line_exists(12),
            "Each effective lifecycle role persists its own type-qualified identity and version");
    }

    void retry_outcome() const {
        require(field(fixture.row(), "version").try_i64() == 1 &&
                    field(fixture.line_row(7), "version").try_i64() == -8 &&
                    field(fixture.line_row(10), "version").try_i64() == 2 &&
                    !fixture.line_exists(11) && !fixture.line_exists(12) &&
                    root.is_marked_as_recover(fixture.key(7, "Line")) &&
                    root.is_marked_as_delete(fixture.key(10, "Line")) &&
                    root.new_keys().contains(fixture.key(11, "Line")) &&
                    root.get(fixture.key(9, "Line"), "name")->try_text() == "Updated line" &&
                    fixture.events.events.empty(),
                "Failure retains all retry intentions and exposes no partial rows or audits");
    }
};

void markers() {
    Fixture fixture;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto key = fixture.key();
    root.set(key, "name", Value(fixture.resource, "Pending"));
    root.mark_as_recover(key);
    require(root.is_marked_as_recover(key) && root.get(key, "name") &&
                !root.is_marked_as_recover(fixture.key(7, "Other")),
            "Recovery is type-qualified local intent and preserves field edits");
    root.mark_as_delete(key);
    require(!root.is_marked_as_recover(key) && root.is_marked_as_delete(key) &&
                !root.get(key, "name"),
            "Deletion clears irrelevant fields and recovery intent");
    root.mark_as_recover(key);
    require(!root.is_marked_as_delete(key) && root.recovered_keys().size() == 1,
            "Recovery removes deletion intent");
    root.clear_committed();
    require(root.recovered_keys().empty(), "Commit clears recovery intent");
}

void ownership() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& root = user_context->make<EntityRuntimeState>();
    EntityKey key(std::allocator_arg,
                  Allocator(global.memory_resource()),
                  "Order",
                  Value(global.memory_resource(), std::uint64_t(7)));
    root.set_original_version(key, -6);
    root.mark_as_recover(key);
    auto retained = user_context->make_global<EntityRuntimeState>(root);
    user_context.reset();
    auto next_user_context = global.make_user_context();
    auto& copy = next_user_context->get(next_user_context->rebind_global(retained));
    require(copy.is_marked_as_recover(key) && copy.get_original_version(key) == -6 &&
                copy.recovered_keys().begin()->memory_resource() == global.memory_resource(),
            "Explicit Global copying retains recovery keys without the closed UserContext");
}

void planning() {
    Fixture fixture(true);
    auto& service = EntityDataService<Executor>::for_executor(
        *fixture.user_context, "Order", *fixture.user_context, *fixture.executor);
    Trace trace(fixture.connection.native_handle());
    auto& result = service.plan_graph(fixture.graph(true)).wait();
    require(result && trace.statements == 0 && result.value().items.size() == 2 &&
                result.value().batches.size() == 1 &&
                result.value().batches.front().update_fields.size() == 1,
            "Recovery planning preserves correction fields and performs no existence reads");
    auto plan = detail::graph_policy_plan(*fixture.user_context, result.value());
    require(plan && plan.value().operations.size() == 2 &&
                plan.value().operations.front().kind == MutationOperationKind::Recover &&
                plan.value().operations.front().original_version == -6 &&
                field(plan.value().operations.front().changed_values, "name").try_text() ==
                    "Corrected" &&
                debug_string(fixture.resource, GraphMutationKind::Recover) == "Recover",
            "Graph Policy retains the recovery role, original version and reviewed correction");
}

void graph_save() {
    Fixture fixture(true);
    auto saver = fixture.user_context->require_resource<detail::DynGraphSaver>();
    require(bool(saver), "Executor registration installs the graph owner");
    Trace trace(fixture.connection.native_handle());
    const auto& result =
        saver.value().get().save_graph_dyn(*fixture.user_context, fixture.graph(true)).wait();
    require(result && field(result.value().values.fields, "version").try_i64() == 7 &&
                trace.updates == 2 && fixture.events.events.size() == 2 &&
                fixture.policy.plans.size() == 1,
            "The transaction owner commits one recovery per node and reads the authoritative root");
    require(field(fixture.row(8), "version").try_i64() == 9 &&
                field(fixture.row(8), "name").try_text() == "Corrected child",
            "The nested recovery persists its own corrections and one successor");
    for (const auto& event : fixture.events.events) {
        require(event.kind == RawAuditEventKind::Recovered, "Graph audits retain the Recover kind");
    }
}

void ledger_save() {
    for (bool edited : {false, true}) {
        Fixture fixture;
        auto& root = fixture.user_context->make<EntityRuntimeState>();
        auto input = fixture.input(root, edited);
        Audited<Model> audited(std::allocator_arg,
                               Allocator(fixture.resource),
                               std::move(input),
                               "Recover the selected ledger entity");
        Trace trace(fixture.connection.native_handle());
        const auto& result =
            AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
        require(
            result && field(result.value().values.fields, "version").try_i64() == 7 &&
                trace.updates == 1 && fixture.events.events.size() == 1 &&
                fixture.policy.plans.size() == 1 && root.recovered_keys().empty(),
            "An owned ledger recovery is effective even without scalar changes and clears only after commit");
        const auto& operation = fixture.policy.plans.front().operations.front();
        require(
            operation.kind == MutationOperationKind::Recover && operation.original_version == -6 &&
                operation.changed_values.empty() == !edited &&
                field(fixture.row(), "name").try_text() == (edited ? "Corrected" : "Old"),
            "Mutation Policy reviews the distinct recovery operation and its actual field intent");
    }
}

void denied_policy() {
    Fixture fixture;
    fixture.policy.deny = true;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto input = fixture.input(root, true);
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(input),
                           "Review recovery before persistence");
    Trace trace(fixture.connection.native_handle());
    const auto& result =
        AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
    require(!result && trace.statements == 0 && fixture.events.events.empty() &&
                fixture.policy.plans.size() == 1 && root.is_marked_as_recover(fixture.key()) &&
                root.get(fixture.key(), "name"),
            "Policy denial precedes SQL and retains the complete retry intent");
}

void rollback_retry() {
    Fixture fixture(true);
    fixture.sql("CREATE TRIGGER reject_child BEFORE UPDATE ON recovery_orders WHEN NEW.id=8 "
                "BEGIN SELECT RAISE(ABORT,'recovery fixture rejection'); END");
    auto saver = fixture.user_context->require_resource<detail::DynGraphSaver>();
    auto& failed =
        saver.value().get().save_graph_dyn(*fixture.user_context, fixture.graph(true)).wait();
    require(!failed && field(fixture.row(), "version").try_i64() == -6 &&
                field(fixture.row(8), "version").try_i64() == -8 && fixture.events.events.empty(),
            "A later child failure rolls back earlier recovery and discards pending audits");
    fixture.sql("DROP TRIGGER reject_child");
    auto& retried =
        saver.value().get().save_graph_dyn(*fixture.user_context, fixture.graph(true)).wait();
    require(retried && fixture.events.events.size() == 2 &&
                field(fixture.row(), "version").try_i64() == 7 &&
                field(fixture.row(8), "version").try_i64() == 9,
            "The original tombstones remain usable for an explicit retry after rollback");
}

void outer_owner() {
    Fixture fixture;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto input = fixture.input(root, true);
    const auto& begun = fixture.executor->begin(fixture.resource).wait();
    require(bool(begun), "The application begins its transaction");
    auto& transaction = begun.value().get();
    using Transaction = std::remove_reference_t<decltype(transaction)>;
    ResourceBorrow<Transaction> borrow(std::allocator_arg,
                                       Allocator(fixture.resource),
                                       transaction,
                                       detail::resource_arena(fixture.resource));
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(input),
                           "Recover within an application-owned transaction");
    auto& batch = fixture.user_context->make<detail::PendingAuditBatch>(*fixture.user_context);
    auto& work =
        save_audited_ledger_entity_with_executor(std::move(audited), *fixture.user_context, borrow);
    {
        detail::AuditActivation activation(*fixture.user_context, batch);
        const auto& result = work.wait();
        require(
            result && result.value().ledger && !transaction.consumed() &&
                field(result.value().entity.values.fields, "version").try_i64() == 7 &&
                root.is_marked_as_recover(fixture.key()) && fixture.events.events.empty(),
            "Outer Save returns a pending ledger and leaves commit/audit ownership with its caller");
    }
    require(bool(transaction.rollback(fixture.resource).wait()),
            "The application rolls back explicitly");
    batch.events.clear();
    require(field(fixture.row(), "version").try_i64() == -6 &&
                root.is_marked_as_recover(fixture.key()) && fixture.events.events.empty(),
            "Outer rollback preserves retry state and discards the caller-owned audit batch");
}

void admission() {
    for (auto version :
         {std::int64_t(0), std::int64_t(1), std::numeric_limits<std::int64_t>::min()}) {
        for (bool deny : {false, true}) {
            Fixture fixture;
            fixture.original_version(version);
            fixture.policy.deny = deny;
            auto& root = fixture.user_context->make<EntityRuntimeState>();
            auto input = fixture.input(root);
            Audited<Model> audited(std::allocator_arg,
                                   Allocator(fixture.resource),
                                   std::move(input),
                                   "Reject invalid recovery admission");
            Trace trace(fixture.connection.native_handle());
            const auto& result =
                AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
            require(
                !result && fixture.policy.plans.empty() && trace.statements == 0 &&
                    trace.row_updates == 0 && trace.row_inserts == 0 && trace.row_deletes == 0 &&
                    fixture.events.events.empty() && root.is_marked_as_recover(fixture.key()) &&
                    root.get_original_version(fixture.key()) == version,
                "Invalid ledger recovery retains its exact retry version before Policy or provider access");
            auto error = result.error().to_string(fixture.resource);
            require(error.find("RECOVERY_DENIED") == String::npos,
                    "Invalid ledger recovery takes precedence over customer Policy denial");
        }
        Fixture fixture;
        auto node = fixture.graph();
        node.value("version", version);
        auto saver = fixture.user_context->require_resource<detail::DynGraphSaver>();
        require(bool(saver), "The graph saver is installed");
        Trace trace(fixture.connection.native_handle());
        const auto& result =
            saver.value().get().save_graph_dyn(*fixture.user_context, std::move(node)).wait();
        require(
            !result && trace.statements == 0 && fixture.policy.plans.empty() &&
                fixture.events.events.empty(),
            "Graph recovery rejects invalid versions before Policy, protected reads and transactions");
    }
}

void committed_audit_failure() {
    Fixture fixture;
    fixture.events.event_failure = 0;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto input = fixture.input(root, true);
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(input),
                           "Keep committed recovery after audit delivery failure");
    const auto& result =
        AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
    require(
        !result && result.error().kind() == RuntimeError::Kind::AuditAfterCommit &&
            root.recovered_keys().empty() && root.current_change_set().is_empty() &&
            field(fixture.row(), "version").try_i64() == 7,
        "Post-commit audit failure cannot restore tombstone retry intent or undo committed data");
}

void snapshot_owned() {
    Fixture fixture;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto input = fixture.input(root, true);
    fixture.policy.mutation_root = &root;
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(input),
                           "Execute only the reviewed recovery corrections");
    Trace trace(fixture.connection.native_handle());
    const auto& result =
        AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
    require(result && trace.updates == 1 && fixture.policy.plans.size() == 1 &&
                fixture.events.events.size() == 1,
            "The owned saver reviews and executes one recovery");
    require(
        field(fixture.policy.plans.front().operations.front().changed_values, "name").try_text() ==
                "Corrected" &&
            field(fixture.row(), "name").try_text() == "Corrected",
        "Policy mutations of the source ledger cannot replace the frozen recovery correction");
}

void snapshot_outer() {
    Fixture fixture;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto input = fixture.input(root, true);
    fixture.policy.mutation_root = &root;
    const auto& begun = fixture.executor->begin(fixture.resource).wait();
    require(bool(begun), "Begin the caller-owned snapshot transaction");
    auto& transaction = begun.value().get();
    using Transaction = std::remove_reference_t<decltype(transaction)>;
    ResourceBorrow<Transaction> borrow(std::allocator_arg,
                                       Allocator(fixture.resource),
                                       transaction,
                                       detail::resource_arena(fixture.resource));
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(input),
                           "Keep reviewed values in an outer transaction");
    auto& batch = fixture.user_context->make<detail::PendingAuditBatch>(*fixture.user_context);
    auto& work =
        save_audited_ledger_entity_with_executor(std::move(audited), *fixture.user_context, borrow);
    {
        detail::AuditActivation activation(*fixture.user_context, batch);
        const auto& result = work.wait();
        require(
            result && result.value().ledger && !transaction.consumed() &&
                field(fixture.row(), "name").try_text() == "Corrected" &&
                root.get(fixture.key(), "name")->try_text() == "Unreviewed callback value",
            "Outer execution uses the frozen correction while caller-owned ledger state remains live");
    }
    require(bool(transaction.rollback(fixture.resource).wait()),
            "Roll back the caller-owned snapshot transaction");
    batch.events.clear();
    require(field(fixture.row(), "version").try_i64() == -6 && fixture.events.events.empty(),
            "The outer transaction still owns rollback and audit delivery");
}

void snapshot_privacy() {
    Fixture fixture(false, true);
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto key = fixture.key();
    root.set_original_version(key, 1);
    root.set(key, "name", Value(fixture.resource, "REVIEWED_SNAPSHOT_SECRET_73"));
    auto captured =
        fixture.user_context->make_ref<EntityChangeSet>(root.current_change_set(fixture.resource));
    Ref<const EntityChangeSet> frozen(captured.id());
    root.set(key, "name", Value(fixture.resource, "UNREVIEWED_LATER_SECRET_91"));
    const auto& changes = fixture.user_context->get(frozen);
    GraphNode node(std::allocator_arg, Allocator(fixture.resource), "Order");
    node.value("id", std::uint64_t(7)).value("version", std::int64_t(1));
    node.set_comment("Review an immutable update snapshot");
    auto plan = detail::ledger_policy_plan_from(*fixture.user_context, node, root, changes);
    require(plan && field(plan.value().operations.front().changed_values, "name").try_text() ==
                        "REVIEWED_SNAPSHOT_SECRET_73",
            "Policy reads the supplied snapshot rather than recapturing the mutable ledger");
    auto privacy = detail::entity_ledger_privacy_from(*fixture.user_context, root, changes);
    require(bool(privacy), "Classify the frozen ledger's privacy bindings");
    Vector<String> secrets(fixture.resource);
    privacy.value().extend_secrets(false, secrets);
    bool reviewed = false;
    bool later = false;
    for (const auto& secret : secrets) {
        reviewed |= secret == "REVIEWED_SNAPSHOT_SECRET_73";
        later |= secret == "UNREVIEWED_LATER_SECRET_91";
    }
    require(reviewed && !later,
            "Privacy classifies exactly the frozen correction used by Policy and execution");
}

void snapshot_lifetime() {
    Fixture fixture;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    root.set(fixture.key(), "name", Value(fixture.resource, "A captured value with heap storage"));
    auto captured =
        fixture.user_context->make_ref<EntityChangeSet>(root.current_change_set(fixture.resource));
    Ref<const EntityChangeSet> frozen(captured.id());
    static_assert(
        std::is_const_v<std::remove_reference_t<decltype(fixture.user_context->get(frozen))>>);
    require(fixture.user_context->get(frozen).memory_resource() == fixture.resource,
            "The immutable snapshot belongs to its executing UserContext");
    auto other_user_context = fixture.global.make_user_context();
    auto foreign = other_user_context->make_ref<EntityChangeSet>();
    auto& service = EntityDataService<Executor>::for_executor(
        *fixture.user_context, "Order", *fixture.user_context, *fixture.executor);
    detail::LedgerObjectLocations locations(fixture.resource);
    {
        Trace trace(fixture.connection.native_handle());
        bool rejected_foreign = false;
        try {
            Access::execute_ledger_plan_internal_with_changes(
                service, root, locations, Ref<const EntityChangeSet>(foreign.id()));
        } catch (const ReferenceError& error) {
            rejected_foreign = error.kind() == ReferenceError::Kind::ForeignContext;
        }
        fixture.user_context->destroy(captured);
        bool rejected_dead = false;
        try {
            Access::execute_ledger_plan_internal_with_changes(service, root, locations, frozen);
        } catch (const ReferenceError& error) {
            rejected_dead = error.kind() == ReferenceError::Kind::Dead;
        }
        require(rejected_foreign && rejected_dead && trace.statements == 0,
                "Invalid snapshot identities reject before execution or protected I/O");
    }
    fixture.user_context->close();
    bool rejected_closed = false;
    try {
        (void)fixture.user_context->get(frozen);
    } catch (const ReferenceError& error) {
        rejected_closed = error.kind() == ReferenceError::Kind::Closed;
    }
    require(rejected_closed, "A snapshot handle never extends the UserContext lifetime");
}

void snapshot_dynamic() {
    Fixture fixture;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    const std::array fields{DynamicFieldDefinitions::Field{"extension", DataType::Text}};
    auto schema = DynamicFieldDefinitions::from_fields(
        fixture.resource, "Order", "snapshot_revision", fields);
    require(bool(schema), "Validate trusted dynamic snapshot definitions");
    auto& definitions =
        fixture.user_context->make<DynamicFieldDefinitions>(std::move(schema).value());
    DynamicFieldValues::Values initial(fixture.resource);
    auto payload = DynamicFieldValues::from_values(fixture.resource, definitions, initial);
    require(bool(payload), "Create the dynamic snapshot payload");
    auto& loaded = fixture.user_context->make<DynamicFieldValues>(std::move(payload).value());
    require(bool(loaded.assign("extension", Value(fixture.resource, "Original dynamic"))),
            "Load the original dynamic field");
    root.install_loaded_dynamic_fields(loaded);
    require(bool(root.update_dynamic_field(
                fixture.key(), "extension", Value(fixture.resource, "Reviewed dynamic"))),
            "Stage the reviewed dynamic field");
    auto& retained = fixture.global.make<EntityChangeSet>(
        root.current_change_set(fixture.global.memory_resource()));
    require(bool(root.update_dynamic_field(
                fixture.key(), "extension", Value(fixture.resource, "Later dynamic"))),
            "Mutate only the source ledger after capture");
    fixture.user_context->close();
    auto memory = fixture.global.memory_resource();
    EntityKey key(std::allocator_arg, Allocator(memory), "Order", Value(memory, std::uint64_t(7)));
    const auto* mutations = retained.dynamic_changes();
    const auto* originals = detail::EntityRuntimeAccess::dynamic_originals(retained, key);
    const auto* copied_definitions =
        detail::EntityRuntimeAccess::dynamic_definitions(retained, key);
    require(
        mutations && mutations->at(key).at("extension").value()->try_text() == "Reviewed dynamic" &&
            originals && originals->at("extension")->try_text() == "Original dynamic" &&
            copied_definitions && copied_definitions->memory_resource() == memory,
        "Explicit Global snapshots retain frozen dynamic values, originals and copied metadata after UserContext close");
}

void lifecycle_mixed() {
    MixedLifecycle scenario;
    scenario.stage();
    auto& fixture = scenario.fixture;
    Trace trace(fixture.connection.native_handle());
    const auto& result = scenario.save("Apply one reviewed mixed lifecycle graph").wait();
    if (!result) {
        std::cerr << result.error().to_string(fixture.resource) << '\n';
    }
    require(bool(result), "The mixed lifecycle graph commits");
    scenario.persisted_outcome();
    require(trace.row_updates == 4 && trace.row_inserts == 1 && trace.row_deletes == 0,
            "Five effective rows change regardless of provider batching");
    require(fixture.policy.plans.size() == 1 && fixture.policy.plans.front().operations.size() == 5,
            "Mutation Policy reviews one complete plan without the cancelled child");
    for (const auto& operation : fixture.policy.plans.front().operations) {
        auto id = operation.entity.id.try_u64();
        require(bool(id) && *id != 12, "Cancelled identities are absent from the write plan");
        if (operation.entity.entity == "Order") {
            require(*id == 7 && operation.kind == MutationOperationKind::Update &&
                        operation.original_version == 1,
                    "The root keeps its own version despite a same-ID recovering child");
        } else {
            require(operation.entity.entity == "Line", "Every planned entity has a known type");
            auto expected = *id == 7    ? MutationOperationKind::Recover
                            : *id == 9  ? MutationOperationKind::Update
                            : *id == 10 ? MutationOperationKind::Delete
                                        : MutationOperationKind::Create;
            require((*id == 7 || *id == 9 || *id == 10 || *id == 11) && operation.kind == expected,
                    "Each child retains its lifecycle operation through governance");
        }
    }
    EntityRuntimeState::Keys fixed(fixture.resource);
    for (const auto& key : scenario.checks.fixed) {
        fixed.emplace(key);
    }
    require(scenario.checks.fixed.size() == 4 && fixed.size() == 4 &&
                fixed.contains(fixture.key()) && fixed.contains(fixture.key(7, "Line")) &&
                fixed.contains(fixture.key(9, "Line")) && fixed.contains(fixture.key(11, "Line")),
            "Fix sees each effective business change once and ignores deleted/cancelled children");
    unsigned root_updates = 0, line_updates = 0, creates = 0, deletes = 0, recoveries = 0;
    for (const auto& event : fixture.events.events) {
        if (event.entity == "Order" && event.kind == RawAuditEventKind::Updated) {
            ++root_updates;
        } else if (event.entity == "Line" && event.kind == RawAuditEventKind::Updated) {
            ++line_updates;
        } else if (event.entity == "Line" && event.kind == RawAuditEventKind::Created) {
            ++creates;
        } else if (event.entity == "Line" && event.kind == RawAuditEventKind::Deleted) {
            ++deletes;
        } else if (event.entity == "Line" && event.kind == RawAuditEventKind::Recovered) {
            ++recoveries;
        } else {
            require(false, "The committed audit contains no unknown entity or lifecycle role");
        }
    }
    require(root_updates == 1 && line_updates == 1 && creates == 1 && deletes == 1 &&
                recoveries == 1 && scenario.root.current_change_set().is_empty() &&
                scenario.root.new_keys().empty() && scenario.root.deleted_keys().empty() &&
                scenario.root.recovered_keys().empty(),
            "Commit delivers exactly the effective typed audits and clears the ledger");
    std::cout
        << "CPP_LEDGER_LIFECYCLE|mixed|root=2|recover=9|update=4|delete=-3|create=1|cancel=absent|audits=5|plan=5\n";
}

void lifecycle_cancelled_child() {
    MixedLifecycle scenario(false);
    scenario.created(12, true);
    auto& fixture = scenario.fixture;
    Trace trace(fixture.connection.native_handle());
    const auto& result = scenario.save("Discard a cancelled child without business changes").wait();
    if (!result) {
        std::cerr << result.error().to_string(fixture.resource) << '\n';
    }
    require(result && field(result.value().values.fields, "version").try_i64() == 1 &&
                trace.row_updates == 0 && trace.row_inserts == 0 && trace.row_deletes == 0 &&
                fixture.events.events.empty() && scenario.checks.fixed.empty() &&
                !fixture.line_exists(12),
            "A cancelled new child causes no write, version bump, Fix or audit");
    for (const auto& plan : fixture.policy.plans) {
        require(plan.operations.empty(),
                "A cancelled-only graph exposes no effective Policy writes");
    }
    require(fixture.policy.plans.size() == 1,
            "The reference reviews one empty plan for a cancelled-only graph");
    std::cout << "CPP_LEDGER_LIFECYCLE|cancelled_child|root=1|writes=0|audits=0|plans=1\n";
}

void lifecycle_cancelled_root() {
    Fixture fixture;
    auto& root = fixture.user_context->make<EntityRuntimeState>();
    auto key = fixture.key(77);
    root.mark_as_new(key);
    root.mark_as_delete(key);
    Model model(std::allocator_arg, Allocator(fixture.resource));
    model.fresh = true;
    model.removed = true;
    model.values.fields.emplace("id", Value(fixture.resource, std::uint64_t(77)));
    model.values.fields.emplace("version", Value(fixture.resource, std::int64_t(0)));
    model.values.fields.emplace("name", Value(fixture.resource, "Cancelled root"));
    model.runtime.emplace(std::allocator_arg, Allocator(fixture.resource), root);
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(model),
                           "Reject a cancelled new root");
    Trace trace(fixture.connection.native_handle());
    const auto& result =
        AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
    require(!result &&
                result.error().to_string(fixture.resource).find("cancelled new root") !=
                    String::npos &&
                trace.statements == 0 && fixture.policy.plans.empty() &&
                fixture.events.events.empty() && root.new_keys().contains(key) &&
                root.deleted_keys().contains(key),
            "A cancelled new root cannot manufacture a persisted result or consume its intent");
    std::cout << "CPP_LEDGER_LIFECYCLE|cancelled_root|writes=0|policy=0|audits=0\n";
}

void lifecycle_rollback() {
    MixedLifecycle scenario;
    scenario.stage();
    auto& fixture = scenario.fixture;
    fixture.sql("CREATE TRIGGER reject_line BEFORE UPDATE ON recovery_lines WHEN OLD.id=9 "
                "BEGIN SELECT RAISE(ABORT,'reject final line update'); END");
    const auto& failed = scenario.save("Keep a failed mixed graph retryable").wait();
    require(!failed, "A later child update can reject the mixed graph");
    scenario.retry_outcome();
    fixture.sql("DROP TRIGGER reject_line");
    auto retry = fixture.input(scenario.root, true, GraphOperation::Upsert);
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(retry),
                           "Retry the rolled-back mixed graph");
    const auto& saved =
        AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
    if (!saved) {
        std::cerr << saved.error().to_string(fixture.resource) << '\n';
    }
    require(bool(saved), "The same original versions remain valid for an explicit retry");
    scenario.persisted_outcome();
    require(fixture.events.events.size() == 5, "Only the committed retry delivers its audits");
}

void lifecycle_stale_child() {
    MixedLifecycle scenario;
    scenario.stage();
    auto& fixture = scenario.fixture;
    fixture.sql("UPDATE recovery_lines SET version=4,name='Concurrent line' WHERE id=9");
    const auto& result = scenario.save("Reject a stale child in a mixed graph").wait();
    require(!result, "A stale child rejects the complete save");
    scenario.retry_outcome();
    require(field(fixture.line_row(9), "version").try_i64() == 4 &&
                field(fixture.line_row(9), "name").try_text() == "Concurrent line",
            "Rollback preserves the concurrent writer and never overwrites a stale child");
    std::cout
        << "CPP_LEDGER_LIFECYCLE|stale_child|root=1|recover=-8|concurrent=4|delete=2|audits=0|retry=true\n";
}

void lifecycle_outer() {
    MixedLifecycle scenario;
    scenario.stage();
    auto& fixture = scenario.fixture;
    const auto& begun = fixture.executor->begin(fixture.resource).wait();
    require(bool(begun), "The caller starts the mixed transaction");
    auto& transaction = begun.value().get();
    using Transaction = std::remove_reference_t<decltype(transaction)>;
    ResourceBorrow<Transaction> borrow(std::allocator_arg,
                                       Allocator(fixture.resource),
                                       transaction,
                                       detail::resource_arena(fixture.resource));
    auto& batch = fixture.user_context->make<detail::PendingAuditBatch>(*fixture.user_context);
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(scenario.model),
                           "Stage mixed changes in an outer transaction");
    auto& work =
        save_audited_ledger_entity_with_executor(std::move(audited), *fixture.user_context, borrow);
    {
        detail::AuditActivation activation(*fixture.user_context, batch);
        const auto& result = work.wait();
        if (!result) {
            std::cerr << result.error().to_string(fixture.resource) << '\n';
        }
        require(result && result.value().ledger && !transaction.consumed() &&
                    fixture.events.events.empty() && batch.events.size() == 5,
                "Outer Save retains caller ownership and buffers exactly five audits");
        scenario.persisted_outcome();
    }
    require(bool(transaction.rollback(fixture.resource).wait()), "The caller chooses rollback");
    batch.events.clear();
    scenario.retry_outcome();
}

struct RejectCommit {
    sqlite3* handle;
    unsigned calls = 0;

    explicit RejectCommit(sqlite3* handle) : handle(handle) {
        sqlite3_commit_hook(handle, &reject, this);
    }

    ~RejectCommit() {
        sqlite3_commit_hook(handle, nullptr, nullptr);
    }

    static int reject(void* owner) noexcept {
        ++static_cast<RejectCommit*>(owner)->calls;
        return 1;
    }
};

void lifecycle_commit_failure() {
    MixedLifecycle scenario;
    scenario.stage();
    auto& fixture = scenario.fixture;
    {
        RejectCommit rejection(fixture.connection.native_handle());
        const auto& result = scenario.save("Retain mixed intent when commit fails").wait();
        require(!result && result.error().kind() != RuntimeError::Kind::AuditAfterCommit &&
                    rejection.calls == 1 &&
                    sqlite3_get_autocommit(fixture.connection.native_handle()),
                "A rejected commit is a transaction failure and releases its SQLite transaction");
    }
    scenario.retry_outcome();
    auto retry = fixture.input(scenario.root, true, GraphOperation::Upsert);
    Audited<Model> audited(std::allocator_arg,
                           Allocator(fixture.resource),
                           std::move(retry),
                           "Retry after the rejected commit");
    const auto& saved =
        AuditedSaveExt<Model>::save(std::move(audited), *fixture.user_context).wait();
    require(bool(saved), "The failed commit retains usable retry versions");
    scenario.persisted_outcome();
    require(fixture.events.events.size() == 5, "Failed commit audits are discarded before retry");
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Select one graph recovery contract");
        std::string_view contract(argv[1]);
        if (contract == "markers") {
            markers();
        } else if (contract == "ownership") {
            ownership();
        } else if (contract == "plan") {
            planning();
        } else if (contract == "graph") {
            graph_save();
        } else if (contract == "ledger") {
            ledger_save();
        } else if (contract == "policy") {
            denied_policy();
        } else if (contract == "rollback") {
            rollback_retry();
        } else if (contract == "outer") {
            outer_owner();
        } else if (contract == "admission") {
            admission();
        } else if (contract == "committed_audit") {
            committed_audit_failure();
        } else if (contract == "snapshot_owned") {
            snapshot_owned();
        } else if (contract == "snapshot_outer") {
            snapshot_outer();
        } else if (contract == "snapshot_privacy") {
            snapshot_privacy();
        } else if (contract == "snapshot_lifetime") {
            snapshot_lifetime();
        } else if (contract == "snapshot_dynamic") {
            snapshot_dynamic();
        } else if (contract == "lifecycle_mixed") {
            lifecycle_mixed();
        } else if (contract == "lifecycle_cancelled_child") {
            lifecycle_cancelled_child();
        } else if (contract == "lifecycle_cancelled_root") {
            lifecycle_cancelled_root();
        } else if (contract == "lifecycle_rollback") {
            lifecycle_rollback();
        } else if (contract == "lifecycle_stale_child") {
            lifecycle_stale_child();
        } else if (contract == "lifecycle_outer") {
            lifecycle_outer();
        } else if (contract == "lifecycle_commit_failure") {
            lifecycle_commit_failure();
        } else {
            throw std::runtime_error("Unknown graph recovery contract");
        }
        std::cout << "PASS " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
