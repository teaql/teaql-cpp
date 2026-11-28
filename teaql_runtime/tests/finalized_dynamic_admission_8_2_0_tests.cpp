#include "dynamic_hydration_fixture.hpp"
#include <teaql/runtime/detail/data_service/audited_auto_save.hpp>
#include <teaql/runtime/entity_runtime_debug.hpp>
#include <sqlite3.h>
#include <cstdio>

namespace {
using namespace teaql;
using School = dynamic_hydration_fixture::SourceSchool;
using Executor = dynamic_hydration_fixture::Executor;

constexpr auto& trusted_model = ModelSymbols::literal<struct TrustedGeneration, "School">();
constexpr auto& foreign_model = ModelSymbols::literal<struct ForeignGeneration, "School">();
constexpr auto& trusted = EntitySymbols::literal<struct TrustedSchool,
                                                 trusted_model,
                                                 EntityTypeId{0},
                                                 SymbolNames<"id", "name", "version">>();
constexpr auto& foreign = EntitySymbols::literal<struct ForeignSchool,
                                                 foreign_model,
                                                 EntityTypeId{0},
                                                 SymbolNames<"id", "name", "version">>();

template <bool Trusted>
struct Identity {
    static constexpr std::string_view ENTITY_NAME = "School";

    static const EntitySymbols* symbols() {
        return Trusted ? &trusted : &foreign;
    }
};

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

class DenyPolicy final : public MutationPolicy {
public:
    mutable unsigned calls = 0;

    MutationPolicyIdentity identity(Memory memory) const override {
        return MutationPolicyIdentity(
            std::allocator_arg, Allocator(memory), "admission", "1", "local");
    }

    MutationDecision review(Memory memory, const UserContext&, const MutationPlan&) const override {
        ++calls;
        return MutationDecision::deny(
            memory, "DENIED", "A registered model reaches customer review", {});
    }
};

void run(std::string_view contract) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    SqliteConnection* connection = nullptr;
    auto& executor = dynamic_hydration_fixture::setup(*user_context, &connection, false, true);
    user_context->register_executor(*user_context, executor);
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    auto descriptor = School::entity_descriptor(memory);
    descriptor.with_symbols(trusted);
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    user_context->disable_sql_log();
    check(sqlite3_exec(connection->native_handle(),
                       "CREATE TABLE school_data(id INTEGER PRIMARY KEY,name TEXT,version INTEGER);"
                       "INSERT INTO school_data VALUES(7,'original',3)",
                       nullptr,
                       nullptr,
                       nullptr) == SQLITE_OK,
          "Initialize the isolated SQLite fixture");

    const std::array fields{DynamicFieldDefinitions::Field{"title", DataType::Text}};
    auto definitions_result = DynamicFieldDefinitions::from_fields(memory, "School", "v1", fields);
    check(bool(definitions_result), "Create trusted extension definitions");
    auto& definitions =
        user_context->make<DynamicFieldDefinitions>(std::move(definitions_result).value());
    const std::array owners{&definitions};
    auto configured = DatabaseDynamicFieldsProvider<Executor>::create(memory, "admission", owners);
    check(bool(configured), "Configure the real SQLite dynamic-field provider");
    auto& provider =
        user_context->make<DatabaseDynamicFieldsProvider<Executor>>(std::move(configured).value());
    user_context->set_dynamic_fields_provider(*user_context, provider);
    check(bool(provider.ensure_schema(*user_context).wait()), "Initialize trusted dynamic storage");

    Record row(memory);
    row.emplace(String("id", memory), Value(memory, std::uint64_t{7}));
    row.emplace(String("version", memory), Value(memory, std::int64_t{3}));
    row.emplace(String("name", memory), Value(memory, "original"));
    auto decoded =
        School::from_compact_row(memory, CompactRow(std::allocator_arg, Allocator(memory), row));
    check(bool(decoded), "Decode the authoritative native row");
    const std::array ids{std::uint64_t{7}};
    auto selection = DynamicFieldSelection::all(memory);
    auto intent = QueryIntent::create(
                      memory, "Load the original extension", "Bind trusted extension provenance")
                      .value();
    auto& batch = user_context->load_dynamic_fields("School", ids, selection, intent).wait();
    check(bool(batch), "Load trusted extension storage");
    auto extensions =
        std::move(detail::clone_in(memory, batch.value())).into_values("School", ids, selection);
    check(extensions && bool(detail::install_saved_dynamic_fields(
                            memory, decoded.value(), &extensions.value().front())),
          "Bind the dynamic snapshot to the loaded carrier");
    auto& entity = decoded.value();
    const bool trusted_owner = contract == "trusted_dynamic";
    auto key = trusted_owner ? EntityKey::for_type<Identity<true>>(memory, std::uint64_t{7})
                             : EntityKey::for_type<Identity<false>>(memory, std::uint64_t{7});
    if (contract == "named_first_foreign_dynamic") {
        EntityKey named(
            std::allocator_arg, Allocator(memory), "School", Value(memory, std::uint64_t{7}));
        entity.root.set(named, "name", Value(memory, "caller intent"));
    }
    entity.root.set_comment("Reject a foreign extension owner before Policy and writes");
    check(bool(entity.root.update_dynamic_field(key, "title", Value(memory, "pending extension"))),
          "Record the typed dynamic owner");
    auto before = entity.root.current_change_set(memory);
    auto& policy = user_context->make_resource<DenyPolicy>();
    auto* owner = &detail::resource_arena(memory);
    auto registry = user_context->make_ref<FunctionMutationPolicyRegistry>(
        [&policy, owner](Memory destination,
                         std::string_view) -> std::optional<MutationPolicyBorrow> {
            return MutationPolicyBorrow(std::allocator_arg, Allocator(destination), policy, *owner);
        });
    user_context->set_mutation_policy_registry(registry);

    struct StatementTrace {
        sqlite3* connection;
        unsigned writes = 0;

        explicit StatementTrace(SqliteConnection& source) : connection(source.native_handle()) {
            const int result = sqlite3_trace_v2(
                connection,
                SQLITE_TRACE_STMT,
                [](unsigned, void* state, void* statement, void*) -> int {
                    if (sqlite3_stmt_readonly(static_cast<sqlite3_stmt*>(statement)) == 0) {
                        ++static_cast<StatementTrace*>(state)->writes;
                    }
                    return 0;
                },
                this);
            check(result == SQLITE_OK, "Observe actual SQLite statements");
        }

        ~StatementTrace() {
            sqlite3_trace_v2(connection, 0, nullptr, nullptr);
        }
    };

    auto& trace = user_context->make_resource<StatementTrace>(*connection);
    const auto& result =
        save_audited_ledger_entity(
            Audited<School>(std::allocator_arg,
                            Allocator(memory),
                            entity,
                            "Validate generated ownership before the business policy"),
            *user_context)
            .wait();
    check(!result, "Both invalid ownership and explicit customer denial prevent Save");
    if (trusted_owner) {
        check(result.error().kind() == RuntimeError::Kind::Policy && policy.calls == 1,
              "A registered dynamic owner reaches the customer Policy exactly once");
    } else {
        check(result.error().kind() == RuntimeError::Kind::Graph && policy.calls == 0 &&
                  result.error().to_string(memory).find(
                      "generated symbol model is not registered for School") != String::npos,
              "A foreign dynamic owner rejects before customer Policy");
    }
    check(trace.writes == 0,
          "No mutable SQLite statement is executed after failed admission/review");
    check(entity.root.current_change_set(memory) == before,
          "Admission and Policy rejection retain pending native and dynamic intent");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select a typed dynamic admission contract");
        const std::string_view contract(argv[1]);
        check(contract == "trusted_dynamic" || contract == "foreign_dynamic" ||
                  contract == "named_first_foreign_dynamic",
              "Unknown dynamic admission contract");
        run(contract);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
