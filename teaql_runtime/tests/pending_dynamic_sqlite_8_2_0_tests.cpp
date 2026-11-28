#include "dynamic_hydration_fixture.hpp"
#if !defined(TEAQL_USE_MODULES)
#include <teaql/runtime/detail/data_service/audited_auto_save.hpp>
#include <teaql/runtime/mutation_policy_debug.hpp>
#endif
#include <sqlite3.h>
#include <cstdio>

namespace {
using namespace teaql;
using School = dynamic_hydration_fixture::SourceSchool;
using Executor = dynamic_hydration_fixture::Executor;

inline constexpr auto& model = ModelSymbols::literal<struct PendingSqliteGeneration, "Extra">();
inline constexpr auto& symbols =
    EntitySymbols::literal<struct PendingSqliteDefinition,
                           model,
                           EntityTypeId{0},
                           SymbolNames<"id", "name", "parent", "parent_id", "version">>();

struct Extra : TeaqlEntityDefaults<Extra> {
    static constexpr std::string_view ENTITY_NAME = "Extra";

    static constexpr const EntitySymbols* symbols() {
        return &::symbols;
    }
};

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void sql(SqliteConnection& connection, const char* command) {
    if (sqlite3_exec(connection.native_handle(), command, nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(connection.native_handle()));
    }
}

struct CheckerProbe final : Checker {
    using allocator_type = Allocator;
    mutable std::size_t calls = 0;
    mutable Vector<Record> inputs;
    bool deny;

    CheckerProbe(std::allocator_arg_t, Allocator a, bool deny) : inputs(a.resource()), deny(deny) {}

    std::string_view entity() const override {
        return "Extra";
    }

    void check_and_fix(const UserContext& user_context,
                       EntityValues& values,
                       const ObjectLocation& location,
                       CheckResults& results) const override {
        ++calls;
        inputs.emplace_back(values.fields);
        auto memory = user_context.memory_resource();
        if (deny) {
            results.emplace_back(
                CheckResult::required(memory, detail::clone_in(memory, location).member("name")));
        } else {
            values.insert_named("name", Value(memory, "fixed"));
        }
    }
};

struct PolicyProbe final : MutationPolicy {
    mutable std::size_t calls = 0;
    mutable bool canonical = true;
    bool deny = false;

    MutationPolicyIdentity identity(Memory memory) const override {
        return MutationPolicyIdentity(
            std::allocator_arg, Allocator(memory), "pending_relation", "1", "local");
    }

    MutationDecision
    review(Memory memory, const UserContext&, const MutationPlan& plan) const override {
        ++calls;
        canonical = canonical && plan.operations.size() == 1;
        for (const auto& operation : plan.operations) {
            canonical = canonical && operation.entity.entity == "Extra" &&
                        operation.changed_values.get("parent") &&
                        operation.changed_values.get("name") &&
                        operation.changed_values.get("#score") &&
                        !operation.changed_values.get("parent_id") &&
                        !operation.changed_values.get("Legacy Parent ID");
        }
        if (deny) {
            return MutationDecision::deny(
                memory, "PENDING_OWNER_DENIED", "Pending owner denied", {});
        }
        return MutationDecision::allow(memory);
    }
};

struct AuditProbe final : SafeAuditEventSink {
    using allocator_type = Allocator;
    SqliteConnection& connection;
    mutable Vector<SafeAuditEvent> events;

    AuditProbe(std::allocator_arg_t, Allocator a, SqliteConnection& connection)
        : connection(connection), events(a.resource()) {}

    Result<std::monostate, RuntimeError>
    on_safe_event(Memory memory, const UserContext&, const SafeAuditEvent& event) const override {
        check(sqlite3_get_autocommit(connection.native_handle()) != 0,
              "Business audit runs after SQLite commits");
        events.emplace_back(event);
        return Result<std::monostate, RuntimeError>::ok(memory, {});
    }
};

void run(bool indexed, std::string_view action) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    metadata.register_entity(School::entity_descriptor(memory));
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "Extra");
    if (indexed) {
        descriptor.with_symbols(symbols);
    }
    descriptor.table("extra_data");
    descriptor.property("id", DataType::U64).id().not_null();
    descriptor.property("version", DataType::I64).version().not_null();
    descriptor.property("name", DataType::Text);
    descriptor.property("parent_id", DataType::U64).column("Legacy Parent ID");
    auto& relation = descriptor.relation("parent", "School");
    relation.local_key = "parent_id";
    relation.foreign_key = "id";
    metadata.register_entity(std::move(descriptor));
    auto& registry = user_context->make<InMemoryEntityRegistry>();
    registry.register_entity("School");
    registry.register_entity("Extra");
    user_context->set_metadata(*user_context, metadata);
    user_context->set_entity_registry(*user_context, registry);
    auto& connection = user_context->make_resource<SqliteConnection>();
    auto& transport = user_context->make<SqliteMutationExecutor>(connection);
    auto& dialect = user_context->make_resource<SqliteDialect>();
    auto& state = user_context->make<SqlExecutorState>();
    auto& executor = user_context->make<Executor>(dialect, transport, metadata, state);
    user_context->register_executor(*user_context, executor);
    user_context->disable_sql_log();
    sql(connection,
        "CREATE TABLE school_data(id INTEGER PRIMARY KEY,name TEXT,version INTEGER);"
        "INSERT INTO school_data VALUES(7,'root',3),(8,'next',3);"
        "CREATE TABLE extra_data(id INTEGER PRIMARY KEY,version INTEGER,name TEXT,\"Legacy Parent ID\" INTEGER);"
        "INSERT INTO extra_data VALUES(20,3,'original',7)");
    const std::array fields{DynamicFieldDefinitions::Field{"score", DataType::I64}};
    auto definitions_result = DynamicFieldDefinitions::from_fields(memory, "Extra", "v1", fields);
    check(bool(definitions_result), "Create trusted extension definitions");
    auto& definitions =
        user_context->make<DynamicFieldDefinitions>(std::move(definitions_result).value());
    const std::array owners{&definitions};
    auto configured = DatabaseDynamicFieldsProvider<Executor>::create(memory, "pending", owners);
    check(bool(configured), "Configure SQLite extension storage");
    auto& provider =
        user_context->make<DatabaseDynamicFieldsProvider<Executor>>(std::move(configured).value());
    user_context->set_dynamic_fields_provider(*user_context, provider);
    check(bool(provider.ensure_schema(*user_context).wait()), "Initialize extension schema");
    Record root_row(memory);
    root_row.emplace(String("id", memory), Value(memory, std::uint64_t{7}));
    root_row.emplace(String("version", memory), Value(memory, std::int64_t{3}));
    root_row.emplace(String("name", memory), Value(memory, "root"));
    auto decoded = School::from_compact_row(
        memory, CompactRow(std::allocator_arg, Allocator(memory), root_row));
    check(bool(decoded), "Decode the unchanged root view");
    auto& entity = decoded.value();
    auto& extra = user_context->make<EntityRuntimeState>();
    Record extra_row(memory);
    extra_row.emplace(String("id", memory), Value(memory, std::uint64_t{20}));
    extra_row.emplace(String("version", memory), Value(memory, std::int64_t{3}));
    extra_row.emplace(String("name", memory), Value(memory, "original"));
    extra_row.emplace(String("parent_id", memory), Value(memory, std::uint64_t{7}));
    extra.set_original_compact_row("Extra",
                                   CompactRow(std::allocator_arg, Allocator(memory), extra_row));
    const std::array ids{std::uint64_t{20}};
    auto selection = DynamicFieldSelection::all(memory);
    auto intent = QueryIntent::create(memory,
                                      "Load the pending owner's extension",
                                      "Retain trusted SQLite provenance")
                      .value();
    auto& batch = user_context->load_dynamic_fields("Extra", ids, selection, intent).wait();
    check(bool(batch), "Load the trusted empty extension row");
    auto loaded =
        std::move(detail::clone_in(memory, batch.value())).into_values("Extra", ids, selection);
    check(bool(loaded), "Bind the extension batch to its owner");
    extra.install_loaded_dynamic_fields(loaded.value().front());
    auto key =
        indexed
            ? EntityKey::for_type<Extra>(memory, std::uint64_t{20})
            : EntityKey(
                  std::allocator_arg, Allocator(memory), "Extra", Value(memory, std::uint64_t{20}));
    extra.set(key, "parent", action == "null" ? Value(memory) : Value(memory, std::uint64_t{8}));
    check(bool(extra.update_dynamic_field(key, "score", Value(memory, std::int64_t{5}))),
          "Stage the extension change");
    check(bool(detail::EntityRuntimeAccess::compose(entity.root, extra)),
          "Compose the unrepresented owner's ledger");
    auto& checker = user_context->make_resource<CheckerProbe>(action == "reject");
    auto& checkers = user_context->make<InMemoryCheckerRegistry>();
    checkers.register_checker(*user_context, checker);
    user_context->set_checker_registry(*user_context, checkers);
    auto& policy = user_context->make_resource<PolicyProbe>();
    policy.deny = action == "policy_denied";
    auto* owner = &detail::resource_arena(memory);
    auto policies = user_context->make_ref<FunctionMutationPolicyRegistry>(
        [&policy, owner](Memory destination,
                         std::string_view) -> std::optional<MutationPolicyBorrow> {
            return MutationPolicyBorrow(std::allocator_arg, Allocator(destination), policy, *owner);
        });
    user_context->set_mutation_policy_registry(policies);
    auto& audit = user_context->make<AuditProbe>(connection);
    user_context->set_custom_event_sink(*user_context, audit);
    if (action == "retry") {
        sql(connection,
            "CREATE TRIGGER reject_extra BEFORE UPDATE ON extra_data BEGIN SELECT RAISE(ABORT,'retry pending owner'); END");
    }
    auto save = [&]() -> const Result<School, RuntimeError>& {
        return save_audited_ledger_entity(
                   Audited<School>(
                       std::allocator_arg,
                       Allocator(memory),
                       entity,
                       "Save a pending relation and extension through their canonical model"),
                   *user_context)
            .wait();
    };
    const auto& first = save();
    const bool denied = action == "reject" || action == "policy_denied";
    if (action == "retry" || denied) {
        check(!first && audit.events.empty(),
              "Failed preflight or SQL produces no committed audit");
        check(!entity.root.current_change_set(memory).is_empty(),
              "Failed Save retains pending intent");
        sqlite3_stmt* raw_before = nullptr;
        check(sqlite3_prepare_v2(
                  connection.native_handle(),
                  "SELECT version,name,\"Legacy Parent ID\" FROM extra_data WHERE id=20",
                  -1,
                  &raw_before,
                  nullptr) == SQLITE_OK,
              "Inspect the row before any retry");
        {
            std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> before(raw_before,
                                                                              sqlite3_finalize);
            check(sqlite3_step(before.get()) == SQLITE_ROW &&
                      sqlite3_column_int64(before.get(), 0) == 3 &&
                      std::string_view(reinterpret_cast<const char*>(
                          sqlite3_column_text(before.get(), 1))) == "original" &&
                      sqlite3_column_int64(before.get(), 2) == 7,
                  "Failed Save preserves every original native field before retry");
        }
        auto& unchanged_batch =
            user_context->load_dynamic_fields("Extra", ids, selection, intent).wait();
        check(bool(unchanged_batch), "Read extension storage after the failed attempt");
        auto unchanged = std::move(detail::clone_in(memory, unchanged_batch.value()))
                             .into_values("Extra", ids, selection);
        check(unchanged && !unchanged.value().front().values().contains("score"),
              "Failed Save leaves no extension row before retry");
    }
    if (action == "retry") {
        sql(connection, "DROP TRIGGER reject_extra");
        const auto& retry = save();
        if (!retry) {
            throw std::runtime_error(std::string(retry.error().to_string(memory)));
        }
    } else if (!denied && !first) {
        throw std::runtime_error(std::string(first.error().to_string(memory)));
    }
    check(checker.calls == (action == "retry" ? 2u : 1u),
          "Each attempt checks the pending owner once");
    check(policy.calls == (action == "reject"  ? 0u
                           : action == "retry" ? 2u
                                               : 1u) &&
              policy.canonical,
          "Policy sees canonical names and finalized native/dynamic values");
    for (const auto& input : checker.inputs) {
        check(input.contains("parent") && !input.contains("parent_id") &&
                  !input.contains("Legacy Parent ID"),
              "Checker receives the canonical relation namespace");
    }
    sqlite3_stmt* raw_statement = nullptr;
    check(sqlite3_prepare_v2(connection.native_handle(),
                             "SELECT version,name,\"Legacy Parent ID\" FROM extra_data WHERE id=20",
                             -1,
                             &raw_statement,
                             nullptr) == SQLITE_OK,
          "Inspect the mapped physical row");
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw_statement,
                                                                         sqlite3_finalize);
    check(sqlite3_step(statement.get()) == SQLITE_ROW, "The pending owner remains present");
    check(sqlite3_column_int64(statement.get(), 0) == (denied ? 3 : 4),
          "Only a committed Save increments the original version once");
    check(std::string_view(reinterpret_cast<const char*>(
              sqlite3_column_text(statement.get(), 1))) == (denied ? "original" : "fixed"),
          "The committed scalar value comes from Checker Fix");
    if (action == "null") {
        check(sqlite3_column_type(statement.get(), 2) == SQLITE_NULL,
              "An explicit canonical NULL clears the mapped foreign key");
    } else {
        check(sqlite3_column_int64(statement.get(), 2) == (denied ? 7 : 8),
              "The canonical relation updates its quoted physical column");
    }
    check(audit.events.size() == (denied ? 0u : 1u) &&
              (audit.events.empty() || audit.events.front().entity == "Extra"),
          "Only the changed pending owner emits a committed audit");
    auto& final_batch = user_context->load_dynamic_fields("Extra", ids, selection, intent).wait();
    check(bool(final_batch), "Read the actual committed extension storage");
    auto final_values = std::move(detail::clone_in(memory, final_batch.value()))
                            .into_values("Extra", ids, selection);
    check(bool(final_values), "Validate extension readback identity");
    const auto* score = final_values.value().front().values().contains("score")
                            ? &final_values.value().front().values().at(String("score", memory))
                            : nullptr;
    check(denied ? score == nullptr : score && score->try_i64() == 5,
          "Native rollback/retry and extension writes share one SQLite transaction");
    check(denied || entity.root.current_change_set(memory).is_empty(),
          "Only committed Save clears the composed mutation ledger");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 3, "Select named/indexed input and a pending Save action");
        const std::string_view layout(argv[1]), action(argv[2]);
        check(layout == "named" || layout == "indexed", "Unknown pending ledger layout");
        check(action == "changed" || action == "null" || action == "reject" || action == "retry" ||
                  action == "policy_denied",
              "Unknown pending Save action");
        run(layout == "indexed", action);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
