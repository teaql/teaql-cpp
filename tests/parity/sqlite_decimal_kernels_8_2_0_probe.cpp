#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "fixture_value.hpp"
#include <sqlite3.h>
#include <bit>
#include <charconv>
#include <iostream>

namespace {
struct Statement {
    sqlite3* connection;
    sqlite3_stmt* handle = nullptr;
    int prepared;

    Statement(sqlite3* connection, std::string_view sql) : connection(connection) {
        prepared = sqlite3_prepare_v2(connection, sql.data(), int(sql.size()), &handle, nullptr);
    }

    ~Statement() {
        close();
    }

    void close() noexcept {
        sqlite3_finalize(std::exchange(handle, nullptr));
    }
};

Json observe(GlobalContext& global, sqlite3* connection, const Json& input) {
    const auto memory = global.memory_resource();
    for (const auto& setup : std::get<Json::Array>(field(input, "setup").data)) {
        const auto sql = text(setup);
        String statement(sql, memory);
        const auto code = sqlite3_exec(connection, statement.c_str(), nullptr, nullptr, nullptr);
        if (code != SQLITE_OK) {
            auto output = detail::model_json(memory);
            detail::model_put(output, "name", text(field(input, "name")));
            detail::model_put(output, "code", code & 0xff);
            detail::model_put(output, "error", sqlite3_errmsg(connection));
            return output;
        }
    }
    auto& statement = global.make_resource<Statement>(connection, text(field(input, "sql")));
    auto output = detail::model_json(memory);
    detail::model_put(output, "name", text(field(input, "name")));
    Json::Array rows(memory);
    auto code = statement.prepared;
    if (code == SQLITE_OK) {
        while ((code = sqlite3_step(statement.handle)) == SQLITE_ROW) {
            Json::Array row(memory);
            for (int index = 0; index < sqlite3_column_count(statement.handle); ++index) {
                auto cell = detail::model_json(memory);
                switch (sqlite3_column_type(statement.handle, index)) {
                case SQLITE_NULL:
                    detail::model_put(cell, "kind", "null");
                    break;
                case SQLITE_INTEGER: {
                    char buffer[32];
                    const auto end = std::to_chars(buffer,
                                                   buffer + sizeof(buffer),
                                                   sqlite3_column_int64(statement.handle, index))
                                         .ptr;
                    detail::model_put(cell, "kind", "integer");
                    detail::model_put(cell, "value", std::string_view(buffer, end));
                    break;
                }
                case SQLITE_FLOAT: {
                    char buffer[16];
                    const auto bits = std::bit_cast<std::uint64_t>(
                        sqlite3_column_double(statement.handle, index));
                    const auto end = std::to_chars(buffer, buffer + sizeof(buffer), bits, 16).ptr;
                    detail::model_put(cell, "kind", "real");
                    detail::model_put(cell, "bits", std::string_view(buffer, end));
                    break;
                }
                case SQLITE_TEXT:
                    detail::model_put(cell, "kind", "text");
                    detail::model_put(
                        cell,
                        "value",
                        std::string_view(reinterpret_cast<const char*>(
                                             sqlite3_column_text(statement.handle, index)),
                                         static_cast<std::size_t>(
                                             sqlite3_column_bytes(statement.handle, index))));
                    break;
                default:
                    throw std::runtime_error(
                        "The Decimal observer received an unexpected storage class");
                }
                row.emplace_back(std::move(cell));
            }
            rows.emplace_back(std::move(row));
        }
    }
    if (code == SQLITE_DONE) {
        detail::model_put(output, "rows", std::move(rows));
    } else {
        detail::model_put(output, "code", code & 0xff);
        detail::model_put(output, "error", sqlite3_errmsg(connection));
    }
    statement.close();
    return output;
}
}

int main() {
    for (std::string line; std::getline(std::cin, line);) {
        GlobalContext global;
        auto& connection = global.make_resource<SqliteConnection>();
        auto& provider = global.make<SqliteMutationExecutor>(connection);
        if (!provider.table_exists(global.memory_resource(), "absent_probe_table")) {
            throw std::runtime_error("Provider initialization failed");
        }
        auto input = Json::parse_result(global.memory_resource(), line);
        if (!input) {
            throw std::invalid_argument("The Decimal observer requires valid JSON lines");
        }
        std::cout << observe(global, connection.native_handle(), input.value())
                         .dump(global.memory_resource())
                  << '\n';
    }
}
