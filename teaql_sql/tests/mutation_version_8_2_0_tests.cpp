#include <teaql/core/mutation_version_debug.hpp>
#include <teaql/provider_sqlite/schema.hpp>
#include <teaql/runtime/data_service.hpp>
#include <teaql/sql/error_debug.hpp>
#include <teaql/sql/executor.hpp>
#include <iostream>
#include <limits>
#include <sqlite3.h>

namespace {
using namespace teaql;
constexpr auto low = std::numeric_limits<std::int64_t>::min();
constexpr auto high = std::numeric_limits<std::int64_t>::max();

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

EntityDescriptor model(Memory resource) {
    EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), "Document");
    descriptor.table("version_documents");
    descriptor.property("id", DataType::U64).id();
    descriptor.property("version", DataType::I64).version();
    descriptor.property("name", DataType::Text);
    return descriptor;
}

template <class Compile>
void rejected(Memory resource, Compile compile, SqlCompileError::Code code, std::int64_t version) {
    try {
        (void)compile();
    } catch (const SqlCompileError& error) {
        require(error.code == code && error.version == version,
                "SQL compilation preserves the typed version failure and original input");
        require(!error.to_string(resource).empty() && !debug_string(resource, error).empty(),
                "Every version diagnostic has display and debug output");
        return;
    }
    throw std::runtime_error("Invalid version did not produce a typed SQL compile error");
}

void arithmetic() {
    using Code = MutationVersionError::Code;
    GlobalContext global;
    auto resource = global.memory_resource();
    for (auto version : {low, std::int64_t(-1), std::int64_t(0)}) {
        auto result = mutation_version::updated(resource, version);
        require(!result && result.error().code == Code::InvalidUpdate &&
                    result.error().version() == version,
                "Update requires a positive original version");
        auto deletion = mutation_version::deleted(resource, version);
        require(!deletion && deletion.error().code == Code::InvalidDelete,
                "Soft deletion cannot update a tombstone or unpersisted version");
    }
    auto maximal = mutation_version::deleted(resource, high);
    require(maximal && maximal.value() == low,
            "The last live version has a representable tombstone");
    auto adjacent = mutation_version::recovered(resource, low + 2);
    require(adjacent && adjacent.value() == high,
            "The last recoverable tombstone maps exactly to MAX");
    for (auto version : {low, low + 1}) {
        auto recovery = mutation_version::recovered(resource, version);
        require(!recovery && recovery.error().code == Code::Exhausted &&
                    recovery.error().operation == MutationKind::Recover,
                "Recovery exhaustion is explicit in every build mode");
    }
}

void diagnostics() {
    GlobalContext global;
    auto resource = global.memory_resource();
    auto cause = mutation_version::updated(resource, high);
    require(
        !cause &&
            cause.error().to_string(resource) ==
                "Update cannot advance exhausted version 9223372036854775807 within signed 64-bit range",
        "The core error retains the locked natural-language diagnostic");
    require(debug_string(resource, cause.error()) ==
                "Exhausted { operation: Update, version: 9223372036854775807 }",
            "Core diagnostics preserve the operation and exhausted input");
    auto sql = SqlCompileError::from_mutation_version(resource, cause.error());
    require(debug_string(resource, sql) ==
                "VersionExhausted { operation: Update, version: 9223372036854775807 }",
            "SQL diagnostics preserve their own error variant");
    auto copy = detail::clone_in(resource, sql);
    require(copy == sql, "Version failure copies retain all active payloads");
    copy.operation = MutationKind::Recover;
    require(!(copy == sql), "The exhaustion operation participates in equality");
    auto user_context = global.make_user_context();
    auto invalid = mutation_version::recovered(user_context->memory_resource(), 0);
    auto retained = invalid.error();
    user_context.reset();
    require(retained.to_string(resource) == "recovery requires a negative original version, got 0",
            "Numeric failure payloads can be retained without borrowing Context memory");
}

void update(bool batch) {
    GlobalContext global;
    auto resource = global.memory_resource();
    SqliteDialect dialect;
    auto descriptor = model(resource);
    for (auto version : {low, std::int64_t(-1), std::int64_t(0), high}) {
        auto code = version == high ? SqlCompileError::Code::VersionExhausted
                                    : SqlCompileError::Code::InvalidUpdateVersion;
        rejected(
            resource,
            [&] {
                if (batch) {
                    BatchUpdateCommand command(std::allocator_arg, Allocator(resource), "Document");
                    command.update_fields.emplace_back("name");
                    command.batch_ids.emplace_back(std::uint64_t(7));
                    command.batch_values.emplace_back();
                    command.batch_values.back().fields.emplace(String("name", resource),
                                                               Value(resource, "edited"));
                    command.batch_expected_versions.emplace_back(version);
                    return dialect.compile_batch_update(resource, descriptor, command);
                }
                UpdateCommand command(
                    std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7));
                command.value("name", "edited").expected_version(version);
                return dialect.compile_update(resource, descriptor, command);
            },
            code,
            version);
    }
}

void deletion() {
    GlobalContext global;
    auto resource = global.memory_resource();
    SqliteDialect dialect;
    auto descriptor = model(resource);
    DeleteCommand command(std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7));
    for (auto version : {low, std::int64_t(-1), std::int64_t(0)}) {
        command.expected_version(version);
        rejected(
            resource,
            [&] {
                return dialect.compile_delete(resource, descriptor, command);
            },
            SqlCompileError::Code::InvalidDeleteVersion,
            version);
    }
    command.expected_version(high);
    auto compiled = dialect.compile_delete(resource, descriptor, command);
    require(compiled.params.front().try_i64() == low, "Soft deletion binds MIN without overflow");
    command.hard_delete().expected_version(low);
    auto hard = dialect.compile_delete(resource, descriptor, command);
    require(hard.params.back().try_i64() == low,
            "Explicit hard deletion keeps its tombstone predicate");
}

void recovery() {
    GlobalContext global;
    auto resource = global.memory_resource();
    SqliteDialect dialect;
    auto descriptor = model(resource);
    for (auto version : {low, low + 1, std::int64_t(0), high}) {
        RecoverCommand command(
            std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7), version);
        rejected(
            resource,
            [&] {
                return dialect.compile_recover(resource, descriptor, command);
            },
            version < 0 ? SqlCompileError::Code::VersionExhausted
                        : SqlCompileError::Code::InvalidRecoverVersion,
            version);
    }
    RecoverCommand command(
        std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7), low + 2);
    auto query = dialect.compile_guarded_recover(
        resource, descriptor, command, Expr::eq(resource, "name", "allowed"));
    require(query.params.front().try_i64() == high && query.params[2].try_i64() == low + 2 &&
                query.params.back().try_text() == "allowed",
            "Guarded recovery binds the exact successor, original version and guard");
}

class Counter {
public:
    explicit Counter(sqlite3* handle) : handle_(handle) {
        require(sqlite3_trace_v2(handle_, SQLITE_TRACE_STMT, &observe, this) == SQLITE_OK,
                "Install real SQLite observation");
    }

    ~Counter() {
        sqlite3_trace_v2(handle_, 0, nullptr, nullptr);
    }

    unsigned calls = 0;

private:
    sqlite3* handle_;

    static int observe(unsigned, void* owner, void*, void*) noexcept {
        ++static_cast<Counter*>(owner)->calls;
        return 0;
    }
};

void sqlite_execution() {
    using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& connection = user_context->make_resource<SqliteConnection>();
    auto& transport = user_context->make<SqliteMutationExecutor>(connection);
    auto& dialect = user_context->make_resource<SqliteDialect>();
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    metadata.register_entity(model(resource));
    auto& state = user_context->make<SqlExecutorState>();
    auto& executor = user_context->make<Executor>(dialect, transport, metadata, state);
    auto handle = connection.native_handle();
    require(sqlite3_exec(
                handle,
                "CREATE TABLE version_documents(id INTEGER PRIMARY KEY,version INTEGER,name TEXT);"
                "INSERT INTO version_documents VALUES(7,9223372036854775806,'old');"
                "INSERT INTO version_documents VALUES(8,-4,'recover');",
                nullptr,
                nullptr,
                nullptr) == SQLITE_OK,
            "Initialize boundary rows");
    auto intent =
        MutationIntent::from_optional(resource, std::string_view("Verify version lifecycle"));
    require(bool(intent), "The fixture has required mutation intent");
    Counter counter(handle);
    auto execute = [&](auto command) -> const auto& {
        MutationRequest request(
            std::allocator_arg, Allocator(resource), std::move(command), intent.value());
        return executor.mutate(resource, std::move(request)).wait();
    };
    UpdateCommand update(std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7));
    update.value("name", "edited").expected_version(high - 1);
    const auto& changed = execute(std::move(update));
    require(changed && changed.value().affected_rows == 1, "The final live successor persists");
    counter.calls = 0;
    UpdateCommand exhausted(std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7));
    exhausted.value("name", "invalid").expected_version(high);
    const auto& failure = execute(std::move(exhausted));
    require(!failure &&
                failure.error().kind() == SqlExecutorError<MutationExecutorError>::Kind::Compile &&
                failure.error().compile_error().code == SqlCompileError::Code::VersionExhausted &&
                counter.calls == 0,
            "The executor returns a typed exhaustion error before SQLite I/O");
    DeleteCommand remove(std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7));
    remove.expected_version(high);
    require(bool(execute(std::move(remove))), "MAX is softly deleted into MIN");
    counter.calls = 0;
    RecoverCommand impossible(
        std::allocator_arg, Allocator(resource), "Document", std::uint64_t(7), low);
    const auto& rejected_recovery = execute(std::move(impossible));
    require(!rejected_recovery &&
                rejected_recovery.error().compile_error().code ==
                    SqlCompileError::Code::VersionExhausted &&
                counter.calls == 0,
            "An exhausted tombstone never reaches the driver");
    RecoverCommand recover(
        std::allocator_arg, Allocator(resource), "Document", std::uint64_t(8), -4);
    const auto& restored = execute(std::move(recover));
    require(restored && restored.value().affected_rows == 1,
            "An admissible recovery persists once");
    sqlite3_stmt* query = nullptr;
    require(sqlite3_prepare_v2(
                handle, "SELECT version FROM version_documents ORDER BY id", -1, &query, nullptr) ==
                SQLITE_OK,
            "Read actual committed version values");
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> cleanup(query, &sqlite3_finalize);
    require(sqlite3_step(query) == SQLITE_ROW && sqlite3_column_int64(query, 0) == low &&
                sqlite3_step(query) == SQLITE_ROW && sqlite3_column_int64(query, 0) == 5,
            "SQLite retains MIN and the ordinary recovery successor exactly");
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Select one version contract");
        std::string_view contract(argv[1]);
        if (contract == "arithmetic") {
            arithmetic();
        } else if (contract == "diagnostics") {
            diagnostics();
        } else if (contract == "update") {
            update(false);
        } else if (contract == "batch") {
            update(true);
        } else if (contract == "delete") {
            deletion();
        } else if (contract == "recover") {
            recovery();
        } else if (contract == "sqlite") {
            sqlite_execution();
        } else {
            throw std::runtime_error("Unknown version contract");
        }
        std::cout << "PASS " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
