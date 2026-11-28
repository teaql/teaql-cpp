#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/core/detail/decimal_parse.hpp>
#include <sqlite3.h>
#include <iostream>

using namespace teaql;

namespace {
void check(bool value, const char* message) {
    if (!value) {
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

String total(SqliteMutationExecutor& provider, Memory memory, std::string_view sql) {
    auto result = provider.fetch_all_compact(memory, query(memory, sql));
    check(result && result.value().size() == 1, "Exact SUM returns one row");
    const auto text = result.value()[0].get("answer")->try_text();
    check(bool(text), "Exact SUM retains TEXT storage");
    return String(*text, memory);
}

bool has_function(sqlite3* connection) {
    sqlite3_stmt* statement = nullptr;
    const auto code =
        sqlite3_prepare_v2(connection, "SELECT teaql_decimal_valid('1')", -1, &statement, nullptr);
    sqlite3_finalize(statement);
    return code == SQLITE_OK;
}

void registration() {
    Fixture fixture;
    auto* native = fixture.connection.native_handle();
    const auto memory = fixture.global.memory_resource();
    check(!has_function(native), "Decimal function registration is lazy");
    auto& pending = fixture.provider.fetch_all_compact_sql(
        memory, query(memory, "SELECT teaql_decimal_valid('1')"));
    check(!has_function(native), "An unpolled operation has no registration side effects");
    check(bool(pending.wait()), "The first operation registers Decimal before preparing SQL");
    check(total(fixture.provider, memory, "SELECT teaql_decimal_sum('1.00') AS answer") == "1.00",
          "The first aggregate retains its observed scale");
    check(sqlite3_create_function_v2(
              native,
              "teaql_decimal_valid",
              1,
              SQLITE_UTF8,
              nullptr,
              [](sqlite3_context* context, int, sqlite3_value**) noexcept {
                  sqlite3_result_int(context, 27);
              },
              nullptr,
              nullptr,
              nullptr) == SQLITE_OK,
          "Install a trusted post-registration override");
    auto& clone = fixture.global.make<SqliteMutationExecutor>(fixture.provider);
    auto row =
        clone.fetch_all_compact(memory, query(memory, "SELECT teaql_decimal_valid('1') AS answer"));
    check(row && row.value()[0].get("answer")->try_i64() == 27,
          "Clones share successful registration without overwriting native adapters");
    Fixture retry;
    auto* blocked = retry.connection.native_handle();
    check(sqlite3_create_function_v2(
              blocked,
              "teaql_decimal_sum",
              1,
              SQLITE_UTF8,
              nullptr,
              [](sqlite3_context* context, int, sqlite3_value**) noexcept {
                  sqlite3_result_int(context, 0);
              },
              nullptr,
              nullptr,
              nullptr) == SQLITE_OK,
          "Install a raw registration blocker");
    sqlite3_stmt* statement = nullptr;
    check(sqlite3_prepare_v2(
              blocked, "SELECT teaql_decimal_sum(1) UNION ALL SELECT 2", -1, &statement, nullptr) ==
              SQLITE_OK,
          "Prepare the registration blocker");

    struct Guard {
        sqlite3_stmt*& statement;

        ~Guard() {
            sqlite3_finalize(statement);
        }
    } guard{statement};

    check(sqlite3_step(statement) == SQLITE_ROW, "Keep the blocker active");
    const auto other_memory = retry.global.memory_resource();
    check(!retry.provider.fetch_all_compact(other_memory, query(other_memory, "SELECT 1")),
          "Partial Decimal registration fails explicitly");
    sqlite3_finalize(std::exchange(statement, nullptr));
    check(total(retry.provider, other_memory, "SELECT teaql_decimal_sum('1.20') AS answer") ==
              "1.20",
          "A failed registration releases the lease and remains retryable");
}

void precision() {
    Fixture fixture;
    auto user_context = fixture.global.make_user_context(fixture.logger);
    const auto memory = user_context->memory_resource();
    check(
        total(
            fixture.provider,
            memory,
            "SELECT teaql_decimal_sum(v) AS answer FROM (SELECT '79228162514264337593543950335' v UNION ALL SELECT '0.0000000000000000000000000001' UNION ALL SELECT '-79228162514264337593543950335')") ==
            "0.0000000000000000000000000001",
        "A growing intermediate coefficient preserves the smallest fractional unit");
    check(
        total(
            fixture.provider,
            memory,
            "SELECT teaql_decimal_sum(v) AS answer FROM (SELECT '792281625142643375935439503.35' v UNION ALL SELECT '792281625142643375935439503.35')") ==
            "1584563250285286751870879006.7",
        "Only trailing fractional zeros may be removed to fit final precision");
    check(
        total(
            fixture.provider,
            memory,
            "SELECT teaql_decimal_sum(v) AS answer FROM (SELECT '0.000' v UNION ALL SELECT '-0.00')") ==
            "0.000",
        "An exact zero retains the greatest observed scale");
    check(
        total(
            fixture.provider,
            memory,
            "SELECT teaql_decimal_sum(v) AS answer FROM (SELECT '-0.05' v UNION ALL SELECT '0.01')") ==
            "-0.04",
        "The SQLite display includes the sign outside Core's unsigned carrier");
    for (auto text : {"1.00",
                      "0.0000000000000000000000000001",
                      "1_2.3_4",
                      "1e2",
                      "79228162514264337593543950335.0",
                      "bad"}) {
        const auto parsed = detail::parse_decimal_exact(text);
        const auto public_result = Decimal::from_str_exact(memory, text);
        check(bool(parsed) == bool(public_result) && (!parsed || *parsed == public_result.value()),
              "Native exact parsing delegates to the existing Core parser");
    }
}

void errors() {
    Fixture fixture;
    auto user_context = fixture.global.make_user_context(fixture.logger);
    const auto memory = user_context->memory_resource();
    for (auto tail : {"KERNEL_PRIVATE_CANARY", "0.00000000000000000000000000001"}) {
        auto input = query(
            memory,
            "SELECT teaql_decimal_sum(v) AS answer FROM (SELECT '79228162514264337593543950335' v UNION ALL SELECT '0.0000000000000000000000000001' UNION ALL SELECT ?)");
        input.params.emplace_back(tail);
        auto result = fixture.provider.fetch_all_compact(memory, input);
        check(!result && result.error().detail() == "invalid decimal text" &&
                  result.error().to_string(memory).find(tail) == String::npos,
              "Invalid exact text frees a populated native accumulator without rendering input");
    }
    auto overflow = fixture.provider.fetch_all_compact(
        memory,
        query(
            memory,
            "SELECT teaql_decimal_sum(v) AS answer FROM (SELECT '79228162514264337593543950335' v UNION ALL SELECT '0.1')"));
    check(!overflow && overflow.error().detail() == "decimal sum exceeds runtime precision",
          "A nonzero final fractional unit cannot be rounded away");
    check(total(fixture.provider, memory, "SELECT teaql_decimal_sum('2.00') AS answer") == "2.00",
          "Failures leave fresh aggregate state and a reusable connection");
}

void lifetime() {
    const auto before = sqlite3_memory_used();
    {
        Fixture fixture;
        auto* native = fixture.connection.native_handle();
        for (int iteration = 0; iteration < 20; ++iteration) {
            auto user_context = fixture.global.make_user_context(fixture.logger);
            const auto memory = user_context->memory_resource();
            auto& stream = fixture.provider.stream_sql(
                memory,
                query(
                    memory,
                    "SELECT g,teaql_decimal_sum(v) AS answer FROM (SELECT 1 g,'79228162514264337593543950335' v UNION ALL SELECT 1,'0.0000000000000000000000000001' UNION ALL SELECT 1,'-79228162514264337593543950335' UNION ALL SELECT 2,'1.20' UNION ALL SELECT 3,'2.3') GROUP BY g ORDER BY g"),
                1);
            const auto* first = stream.wait_next();
            check(first && *first &&
                      first->value().rows[0].get("answer")->try_text() ==
                          "0.0000000000000000000000000001",
                  "The grouped stream uses the growing exact accumulator");
            if (iteration % 2 == 0) {
                stream.cancel();
            }
            user_context->close();
        }
        auto user_context = fixture.global.make_user_context(fixture.logger);
        const auto memory = user_context->memory_resource();
        unsigned progress = 0;
        sqlite3_progress_handler(
            native,
            10,
            [](void* value) noexcept {
                return ++*static_cast<unsigned*>(value) > 500 ? 1 : 0;
            },
            &progress);
        auto interrupted = fixture.provider.fetch_all_compact(
            memory,
            query(
                memory,
                "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<100000) SELECT teaql_decimal_sum('79228162514264337593543950335') AS answer FROM n"));
        sqlite3_progress_handler(native, 0, nullptr, nullptr);
        check(!interrupted && interrupted.error().detail() == "interrupted",
              "SQLite interruption finalizes a populated aggregate");
        check(total(fixture.provider, memory, "SELECT teaql_decimal_sum('1') AS answer") == "1",
              "Interrupted aggregation releases its native lease and state");
        user_context->close();
        check(fixture.global.live_user_bytes() == 0,
              "Closed UserContexts retain no result/stream allocations");
    }
    check(sqlite3_memory_used() == before,
          "All native Decimal coefficients and connections are reclaimed");
}

void allocation_failure() {
    const auto before = sqlite3_memory_used();
    {
        Fixture fixture;
        const auto memory = fixture.global.memory_resource();

        struct Pressure {
            bool armed = false;
            bool tripped = false;
            sqlite3_int64 previous = sqlite3_hard_heap_limit64(-1);

            ~Pressure() {
                sqlite3_hard_heap_limit64(previous);
            }
        } pressure;

        check(bool(fixture.provider.table_exists(memory, "absent")),
              "Bootstrap before native fault injection");
        check(sqlite3_create_function_v2(
                  fixture.connection.native_handle(),
                  "decimal_pressure",
                  0,
                  SQLITE_UTF8,
                  &pressure,
                  [](sqlite3_context* context, int, sqlite3_value**) noexcept {
                      auto& pressure = *static_cast<Pressure*>(sqlite3_user_data(context));
                      if (pressure.armed) {
                          pressure.tripped = true;
                          sqlite3_hard_heap_limit64(sqlite3_memory_used());
                      }
                      sqlite3_result_text(
                          context, "0.0000000000000000000000000001", -1, SQLITE_STATIC);
                  },
                  nullptr,
                  nullptr,
                  nullptr) == SQLITE_OK,
              "Install process-local native allocation pressure");
        const auto sql =
            "SELECT teaql_decimal_sum(CASE i WHEN 1 THEN '79228162514264337593543950335' ELSE decimal_pressure() END) AS answer FROM (SELECT 1 i UNION ALL SELECT 2 UNION ALL SELECT 3)";
        // The final sum overflows normally, but warms the same prepared query.
        check(!fixture.provider.fetch_all_compact(memory, query(memory, sql)),
              "Warm the fault-injection statement");
        pressure.armed = true;
        auto failed = fixture.provider.fetch_all_compact(memory, query(memory, sql));
        sqlite3_hard_heap_limit64(pressure.previous);
        pressure.armed = false;
        check(pressure.tripped && !failed && failed.error().detail() == "out of memory",
              "Growing coefficient allocation fails explicitly without retaining old storage");
        check(total(fixture.provider, memory, "SELECT teaql_decimal_sum('1.00') AS answer") ==
                  "1.00",
              "A native allocation failure does not poison the provider");
    }
    check(sqlite3_memory_used() == before,
          "Native allocation failure reclaims every coefficient buffer");
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "Select a Decimal-kernel contract");
        const std::string_view name(argv[1]);
        if (name == "registration") {
            registration();
        } else if (name == "precision") {
            precision();
        } else if (name == "errors") {
            errors();
        } else if (name == "lifetime") {
            lifetime();
        } else if (name == "allocation_failure") {
            allocation_failure();
        } else {
            throw std::invalid_argument("Unknown Decimal-kernel contract");
        }
        std::cout << name << " passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
