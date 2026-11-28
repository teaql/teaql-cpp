#include "../../tests/support/runtime_mutation_fixture.hpp"
#include <teaql/core/mutation_debug.hpp>
#include <teaql/provider_sqlite/schema.hpp>
#include <teaql/sql/executor.hpp>
#include <iostream>
#include <memory>
#include <sqlite3.h>

namespace {
using namespace teaql;
using Access = detail::EntityDataServiceAccess;
using SqlExecutor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;
constexpr std::string_view secret = "SENSITIVE-RECOVERY";

void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

const Value& value_in(const Record& values, std::string_view name) {
    auto found = values.find(name);
    require(found != values.end(), "A required fixture field is present");
    return found->second;
}

EntityDescriptor model(Memory resource) {
    EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), "Document");
    descriptor.table("recovery_documents");
    descriptor.property("id", DataType::U64, "document_id").id();
    descriptor.property("version", DataType::I64, "document_version").version();
    descriptor.property("name", DataType::Text, "display_name");
    descriptor.property("note", DataType::Text, "note_text");
    descriptor.mask_fields({"note"});
    return descriptor;
}

struct Behavior final : EntityDataServiceBehavior {
    mutation_fixture::State& state;

    explicit Behavior(mutation_fixture::State& state) : state(state) {}

    RuntimeHookResult
    before_recover(Memory resource, const UserContext&, RecoverCommand& command) const override {
        state.note("behavior");
        command.value("note", "behavior correction");
        return RuntimeHookResult::ok(resource, {});
    }
};

struct Policy final : RequestPolicy {
    mutation_fixture::State& state;

    explicit Policy(mutation_fixture::State& state) : state(state) {}

    RuntimeHookResult
    enforce_recover(Memory resource, const UserContext&, RecoverCommand& command) const override {
        state.note("policy");
        command.value("note", secret);
        return RuntimeHookResult::ok(resource, {});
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
    mutation_fixture::State& state = user_context->make<mutation_fixture::State>();
    EntityDataService<SqlExecutor>* service = nullptr;

    explicit Fixture(bool callbacks = false) {
        user_context->disable_sql_log();
        metadata.register_entity(model(resource));
        user_context->set_metadata(*user_context, metadata);
        auto& sink = user_context->make_resource<mutation_fixture::Sink>(state);
        user_context->set_event_sink(*user_context, sink);
        if (callbacks) {
            auto& behavior = user_context->make_resource<Behavior>(state);
            auto& registry = user_context->make<InMemoryEntityDataServiceBehaviorRegistry>();
            registry.register_behavior("Document", *user_context, behavior);
            user_context->set_entity_data_service_behavior_registry(*user_context, registry);
            auto& policy = user_context->make_resource<Policy>(state);
            user_context->set_request_policy(*user_context, policy);
        }
        auto& executor = user_context->make<SqlExecutor>(dialect, transport, metadata, sql_state);
        service = &EntityDataService<SqlExecutor>::for_executor(
            *user_context, "Document", *user_context, executor);
        require(bool(Access::bind_mutation_intent(*service, "Recover the corrected document")),
                "The fixture binds explicit mutation intent");
        require(sqlite3_exec(connection.native_handle(),
                             "CREATE TABLE recovery_documents(document_id INTEGER PRIMARY KEY,"
                             "document_version INTEGER,display_name TEXT,note_text TEXT);"
                             "INSERT INTO recovery_documents VALUES(7,-6,'Old','Prior');",
                             nullptr,
                             nullptr,
                             nullptr) == SQLITE_OK,
                "Initialize one authoritative tombstone");
    }

    Record row() {
        sqlite3_stmt* statement = nullptr;
        require(sqlite3_prepare_v2(connection.native_handle(),
                                   "SELECT document_version,display_name,note_text FROM "
                                   "recovery_documents WHERE document_id=7",
                                   -1,
                                   &statement,
                                   nullptr) == SQLITE_OK,
                "Prepare an authoritative readback");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> cleanup(statement,
                                                                           &sqlite3_finalize);
        require(sqlite3_step(statement) == SQLITE_ROW, "The document still exists");
        Record values(resource);
        values.emplace("version",
                       Value(resource, std::int64_t(sqlite3_column_int64(statement, 0))));
        for (int column = 1; column != 3; ++column) {
            std::string_view name = column == 1 ? "name" : "note";
            if (sqlite3_column_type(statement, column) == SQLITE_NULL) {
                values.emplace(String(name, resource), Value(resource));
            } else {
                auto text = reinterpret_cast<const char*>(sqlite3_column_text(statement, column));
                values.emplace(
                    String(name, resource),
                    Value(resource,
                          std::string_view(text, sqlite3_column_bytes(statement, column))));
            }
        }
        return values;
    }
};

struct Counter {
    sqlite3* handle;
    unsigned calls = 0;

    explicit Counter(sqlite3* handle) : handle(handle) {
        require(sqlite3_trace_v2(handle, SQLITE_TRACE_STMT, &observe, this) == SQLITE_OK,
                "Observe real statement execution");
    }

    ~Counter() {
        sqlite3_trace_v2(handle, 0, nullptr, nullptr);
    }

    static int observe(unsigned, void* owner, void*, void*) noexcept {
        ++static_cast<Counter*>(owner)->calls;
        return 0;
    }
};

void command_ownership() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& command = user_context->make<RecoverCommand>("Document", std::uint64_t(7), -6);
    require(command.values.fields.empty(), "Recovery corrections are optional");
    Value::List payload(resource);
    payload.emplace_back(String(160, 'x', resource));
    command.value("payload", std::move(payload)).audit_as("Retain recovery corrections");
    auto retained = user_context->make_global<RecoverCommand>(command);
    auto& copy = user_context->get(retained);
    require(copy == command && copy.values.memory_resource() == global.memory_resource() &&
                value_in(copy.values.fields, "payload").as_list()->get_allocator().resource() ==
                    global.memory_resource() &&
                std::get<String>(value_in(copy.values.fields, "payload").as_list()->front().data)
                        .get_allocator()
                        .resource() == global.memory_resource(),
            "Explicit retention copies the command and nested corrections into Global");
    command.value("payload", "changed input");
    require(!(copy == command), "Recovery equality includes the correction values");
    user_context.reset();
    auto next_user_context = global.make_user_context();
    auto& surviving = next_user_context->get(next_user_context->rebind_global(retained));
    require(value_in(surviving.values.fields, "payload").as_list()->front().try_text()->size() ==
                    160 &&
                debug_string(global.memory_resource(), surviving).find("values:") != String::npos,
            "Retained corrections and diagnostics borrow no closed UserContext storage");
}

void compilation() {
    GlobalContext global;
    auto resource = global.memory_resource();
    auto descriptor = model(resource);
    SqliteDialect dialect;
    RecoverCommand command(
        std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7), -6);
    command.value("name", "Corrected").value("note", Value(resource));
    auto query = dialect.compile_recover(resource, descriptor, command);
    require(query.sql == "UPDATE recovery_documents SET document_version = ?, display_name = ?, "
                         "note_text = ? WHERE document_id = ? AND document_version = ?" &&
                query.params.size() == 5 && query.params[0].try_i64() == 7 &&
                query.params[1].try_text() == "Corrected" && query.params[2].is_null() &&
                query.params[3].try_u64() == 7 && query.params[4].try_i64() == -6,
            "One recovery binds its successor, mapped corrections and original version guard");
    auto guard = Expr::eq(resource, "name", "Old");
    auto guarded = dialect.compile_guarded_recover(resource, descriptor, command, guard);
    require(guarded.params.size() == 6 && guarded.params.back().try_text() == "Old" &&
                guarded.sql.find(" AND ") != String::npos,
            "An additional guard follows the complete recovery bindings");
}

void compiler_rejections() {
    GlobalContext global;
    auto resource = global.memory_resource();
    auto descriptor = model(resource);
    SqliteDialect dialect;
    for (std::string_view field : {"id", "version", "missing"}) {
        RecoverCommand command(
            std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7), -6);
        command.value(field, std::int64_t(999));
        bool rejected = false;
        try {
            (void)dialect.compile_recover(resource, descriptor, command);
        } catch (const SqlCompileError& error) {
            rejected = error.code == (field == "missing"
                                          ? SqlCompileError::Code::UnknownField
                                          : SqlCompileError::Code::InvalidFunctionArguments);
        }
        require(rejected, "Recovery rejects unknown fields and identity/successor overrides");
    }
}

void corrected_audit() {
    GlobalContext global;
    auto resource = global.memory_resource();
    std::optional<Record> original(std::in_place, resource);
    original->emplace("id", Value(resource, std::uint64_t(7)));
    original->emplace("version", Value(resource, std::int64_t(-6)));
    original->emplace("name", Value(resource, "Old"));
    original->emplace("note", Value(resource, "Prior"));
    Record corrections(resource);
    corrections.emplace("name", Value(resource, "Corrected"));
    corrections.emplace("note", Value(resource));
    auto event = RawAuditEvent::recovered_with_changes(
        resource, "Document", Value(resource, std::uint64_t(7)), -6, original, corrections);
    require(event && event.value().kind == RawAuditEventKind::Recovered &&
                value_in(event.value().values, "version").try_i64() == -6 &&
                value_in(*event.value().new_values, "version").try_i64() == 7 &&
                value_in(*event.value().old_values, "name").try_text() == "Old" &&
                value_in(*event.value().new_values, "name").try_text() == "Corrected" &&
                value_in(*event.value().new_values, "note").is_null() &&
                event.value().changes.size() == 3 && event.value().updated_fields.size() == 3 &&
                event.value().updated_fields.back() == "version",
            "A correction audit preserves old values, explicit NULL and one recovery transition");
    auto rejected = RawAuditEvent::recovered_with_changes(
        resource, "Document", Value(resource, std::uint64_t(7)), 0, original, corrections);
    require(!rejected && rejected.error().code == MutationVersionError::Code::InvalidRecovery,
            "Corrections do not bypass fallible recovery admission");
}

void runtime_save() {
    Fixture fixture;
    auto resource = fixture.resource;
    Counter counter(fixture.connection.native_handle());
    RecoverCommand command(
        std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7), -6);
    command.value("name", "Corrected")
        .value("note", Value(resource))
        .audit_as("Recover a corrected document");
    auto& result = Access::recover_internal(*fixture.service, command).wait();
    require(result && result.value() == 1 && counter.calls == 1 && fixture.state.events.size() == 1,
            "One runtime recovery executes one UPDATE and emits one audit without rereading");
    auto row = fixture.row();
    require(value_in(row, "version").try_i64() == 7 &&
                value_in(row, "name").try_text() == "Corrected" &&
                value_in(row, "note").is_null() &&
                fixture.state.events.front().changes.size() == 3 &&
                fixture.state.events.front().kind == RawAuditEventKind::Recovered,
            "SQLite and the recovery event retain the same corrections and one successor");
    auto& stale = Access::recover_internal(*fixture.service, command).wait();
    require(!stale && fixture.state.events.size() == 1,
            "A stale recovery conflicts and cannot emit a second audit");
}

void runtime_rejections() {
    for (std::string_view field : {"id", "version", "missing"}) {
        Fixture fixture;
        Counter counter(fixture.connection.native_handle());
        RecoverCommand command(
            std::allocator_arg, Allocator(fixture.resource), "Document", std::uint64_t(7), -6);
        command.value(field, std::int64_t(999));
        auto& result = Access::recover_internal(*fixture.service, command).wait();
        require(!result && counter.calls == 0 && fixture.state.events.empty(),
                "Rejected corrections reach neither SQLite execution nor audit delivery");
        auto row = fixture.row();
        require(value_in(row, "version").try_i64() == -6 &&
                    value_in(row, "name").try_text() == "Old",
                "Rejected corrections leave the tombstone unchanged");
    }
}

void callbacks_and_privacy() {
    Fixture fixture(true);
    auto resource = fixture.resource;
    RecoverCommand command(
        std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7), -6);
    command.value("name", "Corrected")
        .value("note", "caller input")
        .audit_as("Recover SENSITIVE-RECOVERY");
    auto& result = Access::recover_internal(*fixture.service, command).wait();
    require(result && fixture.state.notes.size() == 3 && fixture.state.notes[0] == "behavior" &&
                fixture.state.notes[1] == "policy" && fixture.state.notes[2] == "event" &&
                value_in(command.values.fields, "note").try_text() == "caller input",
            "Behavior and RequestPolicy review a copied command before the recovery audit");
    auto row = fixture.row();
    auto& event = fixture.state.events.front();
    require(value_in(row, "note").try_text() == secret &&
                value_in(*event.new_values, "note").try_text() == secret &&
                value_in(*event.new_values, "version").try_i64() == 7 &&
                event.trace_chain.front().comment == "Recover SENSITIVE-RECOVERY",
            "The actual reviewed correction and command lineage reach persistence and audit");
    Vector<String> masks(resource);
    masks.emplace_back("note");
    auto safe = event.build_safe_event(resource, masks, {});
    bool masked = false;
    for (const auto& field : safe.fields) {
        if (field.name == "note") {
            masked = field.masked && (!field.value || field.value->find(secret) == String::npos);
        }
    }
    require(masked && safe.trace_chain.front().comment.find(secret) == String::npos,
            "Correction changes remain available to field masking and trace redaction");
}

void pending_cleanup() {
    GlobalContext global;
    unsigned cancelled = 0;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    metadata.register_entity(model(resource));
    user_context->set_metadata(*user_context, metadata);
    auto& state = user_context->make<mutation_fixture::State>();
    state.pending = true;
    state.external_cancel = &cancelled;
    auto& executor = user_context->make_resource<mutation_fixture::Executor>(state);
    auto& service = EntityDataService<mutation_fixture::Executor>::for_executor(
        *user_context, "Document", *user_context, executor);
    require(bool(Access::bind_mutation_intent(service, "Cancel pending recovery corrections")),
            "Pending work retains explicit mutation intent");
    auto& command = user_context->make<RecoverCommand>("Document", std::uint64_t(7), -6);
    command.value("name", String(4096, 'x', resource));
    auto& operation = Access::recover_internal(service, command);
    require(
        operation.poll() == nullptr && state.requests.size() == 1 &&
            value_in(std::get<RecoverCommand>(state.requests.front().data).values.fields, "name")
                    .try_text()
                    ->size() == 4096,
        "The executor retains a Context-owned correction while recovery is pending");
    user_context->close();
    require(cancelled == 1,
            "Context closure cancels and reaps pending recovery before reclaiming its fields");
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Select one recovery command contract");
        std::string_view contract(argv[1]);
        if (contract == "command") {
            command_ownership();
        } else if (contract == "sql") {
            compilation();
        } else if (contract == "compiler_rejections") {
            compiler_rejections();
        } else if (contract == "audit") {
            corrected_audit();
        } else if (contract == "runtime") {
            runtime_save();
        } else if (contract == "runtime_rejections") {
            runtime_rejections();
        } else if (contract == "callbacks_privacy") {
            callbacks_and_privacy();
        } else if (contract == "pending_cleanup") {
            pending_cleanup();
        } else {
            throw std::runtime_error("Unknown recovery command contract");
        }
        std::cout << "PASS " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
