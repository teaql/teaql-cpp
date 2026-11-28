#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <sqlite3.h>
#include <cmath>
#include <iostream>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

CompiledQuery query(Memory memory, std::string_view sql) {
    CompiledQuery result(std::allocator_arg, Allocator(memory));
    result.sql = sql;
    return result;
}

struct Fixture {
    GlobalContext global;
    RuntimeLogger& logger;
    SqliteConnection& connection;
    SqliteMutationExecutor& provider;

    Fixture()
        : logger(make_logger()), connection(global.make_resource<SqliteConnection>()),
          provider(global.make<SqliteMutationExecutor>(connection)) {}

    RuntimeLogger& make_logger() {
        const auto memory = global.memory_resource();
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
        options.environment.emplace(memory);
        options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory), String("off", memory));
        return global.make_resource<RuntimeLogger>(options);
    }
};

bool has_function(sqlite3* connection, const char* sql) {
    sqlite3_stmt* statement = nullptr;
    const auto code = sqlite3_prepare_v2(connection, sql, -1, &statement, nullptr);
    sqlite3_finalize(statement);
    return code == SQLITE_OK;
}

double scalar(SqliteMutationExecutor& provider, Memory memory, std::string_view sql) {
    auto result = provider.fetch_all_compact(memory, query(memory, sql));
    check(bool(result) && result.value().size() == 1, "The provider must return one numeric row");
    const auto value = result.value()[0].get("answer")->try_f64();
    check(bool(value), "The statistical result must retain REAL storage");
    return *value;
}

void registration() {
    Fixture fixture;
    const auto memory = fixture.global.memory_resource();
    auto* native = fixture.connection.native_handle();
    check(!has_function(native, "SELECT var_pop(1)"), "Connection construction must remain lazy");
    auto& pending = fixture.provider.fetch_all_compact_sql(
        memory, query(memory, "SELECT var_pop(1) AS answer"));
    check(!has_function(native, "SELECT var_pop(1)"),
          "An unpolled operation must not install functions");
    check(bool(pending.wait()), "The first provider query installs kernels before prepare");
    check(scalar(fixture.provider, memory, "SELECT var_pop(1) AS answer") == 0.0,
          "Population variance of a singleton is zero");
    auto flags = fixture.provider.fetch_all_compact(
        memory,
        query(
            memory,
            "SELECT count(*) AS functions FROM pragma_function_list WHERE name IN ('stddev','stddev_samp','stddev_pop','var_samp','var_pop','bit_and','bit_or','bit_xor') AND narg=1 AND type='a' AND (flags & 2048)=2048"));
    check(flags && flags.value()[0].get("functions")->try_i64() == 8,
          "All eight kernels are deterministic one-argument regular aggregates");
    check(sqlite3_create_function_v2(
              native,
              "var_pop",
              1,
              SQLITE_UTF8,
              nullptr,
              [](sqlite3_context* context, int, sqlite3_value**) noexcept {
                  sqlite3_result_int(context, 19);
              },
              nullptr,
              nullptr,
              nullptr) == SQLITE_OK,
          "Install a trusted native override after bootstrap");
    auto& clone = fixture.global.make<SqliteMutationExecutor>(fixture.provider);
    auto retained = clone.fetch_all_compact(memory, query(memory, "SELECT var_pop(1) AS answer"));
    check(retained && retained.value()[0].get("answer")->try_i64() == 19,
          "A shared connection records registration once across clones");
    Fixture other;
    check(!has_function(other.connection.native_handle(), "SELECT var_pop(1)"),
          "Another connection has independent registration state");
    check(bool(other.provider.table_exists(other.global.memory_resource(), "absent")) &&
              has_function(other.connection.native_handle(), "SELECT bit_xor(1)"),
          "The synchronous metadata/ID access path also installs kernels");
}

void failure_order_and_retry() {
    Fixture fixture;
    auto* native = fixture.connection.native_handle();
    const auto memory = fixture.global.memory_resource();
    check(sqlite3_create_function_v2(
              native,
              "var_pop",
              1,
              SQLITE_UTF8,
              nullptr,
              [](sqlite3_context* context, int, sqlite3_value**) noexcept {
                  sqlite3_result_int(context, 0);
              },
              nullptr,
              nullptr,
              nullptr) == SQLITE_OK,
          "Install the raw-cursor registration blocker");
    sqlite3_stmt* statement = nullptr;
    check(sqlite3_prepare_v2(
              native, "SELECT var_pop(1) UNION ALL SELECT var_pop(2)", -1, &statement, nullptr) ==
              SQLITE_OK,
          "Prepare the raw blocker");

    struct Finalize {
        sqlite3_stmt*& statement;

        ~Finalize() {
            sqlite3_finalize(statement);
        }
    } cleanup{statement};

    check(sqlite3_step(statement) == SQLITE_ROW,
          "Keep the native statement active during bootstrap");
    auto invalid = query(memory, "SELECT ?");
    invalid.params.emplace_back(Value::Object(memory));
    check(fixture.provider.fetch_all_compact(memory, invalid).error().kind() ==
              MutationExecutorError::Kind::UnsupportedValue,
          "Synchronous binding failure precedes connection registration failure");
    auto& asynchronous = fixture.provider.fetch_all_compact_sql(memory, invalid);
    check(asynchronous.wait().error().kind() == MutationExecutorError::Kind::UnsupportedValue,
          "Asynchronous transaction-lease acquisition preserves bind-before-lock errors");
    auto& stream = fixture.provider.stream_sql(memory, query(memory, invalid.sql), 1);
    stream.cancel();
    check(!has_function(native, "SELECT stddev(1)"),
          "Unexecuted/cancelled work must not install functions");
    auto failed = fixture.provider.fetch_all_compact(memory, query(memory, "SELECT 1"));
    check(!failed && failed.error().kind() == MutationExecutorError::Kind::Sqlite,
          "Active native statements make partial registration fail explicitly");
    check(has_function(native, "SELECT stddev(1)"),
          "The failure fixture reaches partial registration");
    sqlite3_finalize(std::exchange(statement, nullptr));
    check(scalar(fixture.provider,
                 memory,
                 "SELECT var_pop(v) AS answer FROM (SELECT 1 v UNION ALL SELECT 3)") == 1.0,
          "A failed registration releases its lease and permits a complete retry");
}

void precision_and_privacy() {
    Fixture fixture;
    auto user_context = fixture.global.make_user_context(fixture.logger);
    const auto memory = user_context->memory_resource();
    for (auto population :
         {"SELECT 9007199254740992 v UNION ALL SELECT 9007199254740993",
          "SELECT 9223372036854775806 v UNION ALL SELECT 9223372036854775807",
          "SELECT -9223372036854775808 v UNION ALL SELECT -9223372036854775807",
          "SELECT 9007199254740993 v UNION ALL SELECT 9007199254740992.0",
          "SELECT 9007199254740992.0 v UNION ALL SELECT 9007199254740993",
          "SELECT 9223372036854775807 v UNION ALL SELECT 9223372036854775808.0"}) {
        String sql("SELECT var_pop(v) AS answer FROM (", memory);
        sql += population;
        sql += ')';
        check(scalar(fixture.provider, memory, sql) == 0.25,
              "Integer centering preserves unit differences at i64 and f64 boundaries");
    }
    check(
        scalar(
            fixture.provider,
            memory,
            "SELECT var_samp(v) AS answer FROM (SELECT 800 v UNION ALL SELECT 800 UNION ALL SELECT 800 UNION ALL SELECT 800 UNION ALL SELECT 100)") ==
            98000.0,
        "Sample statistics retain source observations");
    auto invalid = query(memory, "SELECT var_pop(?) AS answer");
    invalid.params.emplace_back("KERNEL_PRIVATE_CANARY");
    auto failed = fixture.provider.fetch_all_compact(memory, invalid);
    check(!failed &&
              failed.error().detail() ==
                  "SQLite statistical aggregate requires finite INTEGER or REAL values" &&
              failed.error().to_string(memory).find("KERNEL_PRIVATE_CANARY") == String::npos,
          "Storage rejection reports a static provider error without input data");
    invalid.params[0] = Value(memory, 1);
    check(bool(fixture.provider.fetch_all_compact(memory, invalid)),
          "A statement reset after aggregate failure has fresh state");
}

void lifetime() {
    const auto native_bytes_before = sqlite3_memory_used();
    {
        Fixture fixture;
        const auto memory = fixture.global.memory_resource();
        check(
            scalar(
                fixture.provider,
                memory,
                "WITH RECURSIVE numbers(v) AS (SELECT 1 UNION ALL SELECT v+1 FROM numbers WHERE v<100000) SELECT var_pop(v) AS answer FROM numbers") ==
                833333333.25,
            "A large input is aggregated without buffering observations");
        for (int iteration = 0; iteration < 20; ++iteration) {
            auto user_context = fixture.global.make_user_context(fixture.logger);
            const auto user_memory = user_context->memory_resource();
            auto& stream = fixture.provider.stream_sql(
                user_memory,
                query(
                    user_memory,
                    "SELECT g,var_pop(v) AS answer FROM (SELECT 1 g,1 v UNION ALL SELECT 1,3 UNION ALL SELECT 2,8 UNION ALL SELECT 3,9) GROUP BY g ORDER BY g"),
                1);
            const auto* first = stream.wait_next();
            check(first && *first && first->value().rows[0].get("answer")->try_f64() == 1.0,
                  "A grouped stream produces the first statistical population");
            if (iteration % 2 == 0) {
                stream.cancel();
            }
            user_context->close();
            check(scalar(fixture.provider,
                         memory,
                         "SELECT var_pop(v) AS answer FROM (SELECT 1 v UNION ALL SELECT 3)") == 1.0,
                  "Cancellation and UserContext close return the connection lease");
        }
        check(fixture.global.live_user_bytes() == 0,
              "No query/result/stream state retains a closed UserContext");
    }
    check(sqlite3_memory_used() == native_bytes_before,
          "All native statements, callback state and connections are reclaimed");
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "Select a statistical-kernel contract");
        const std::string_view name(argv[1]);
        if (name == "registration") {
            registration();
        } else if (name == "failure_order") {
            failure_order_and_retry();
        } else if (name == "precision") {
            precision_and_privacy();
        } else if (name == "lifetime") {
            lifetime();
        } else {
            throw std::invalid_argument("Unknown statistical-kernel contract");
        }
        std::cout << name << " passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
