#include <cstdint>
#include <functional>
#include <iostream>
#include <memory_resource>
#include <optional>
#include <sqlite3.h>
#include <stdexcept>
#include <string_view>

#define TEAQL_USE_MODULES 1
#include <cpp_sample_operands_bool_optional_8_2_0.hpp>

namespace domain = cpp_sample_operands_bool_optional_8_2_0;

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        teaql::GlobalContext global;
        auto user_context = global.make_user_context();
        {
            auto& config = user_context->make<domain::ServiceRuntimeConfig>(":memory:");
            auto executor = domain::require_value(domain::serviceRuntime(*user_context, config));
            domain::require_value(user_context->ensure_schema().wait());
            auto* database = user_context->get(executor).transport.connection().native_handle();
            if (sqlite3_exec(
                    database,
                    "PRAGMA foreign_keys=OFF; DROP TABLE platform_data; PRAGMA foreign_keys=ON;",
                    nullptr,
                    nullptr,
                    nullptr) != SQLITE_OK) {
                throw std::runtime_error(sqlite3_errmsg(database));
            }
            user_context->enable_all_sql_log();
            user_context->clear_sql_logs();
            auto Q = user_context->queries<domain::query_factory>();
            const auto& result = Q.platforms()
                                     .comment("Observe a failed generated module query")
                                     .purpose("Verify current imported query observer delegation")
                                     .executeForList(*user_context)
                                     .wait();
            const auto& entries = user_context->sql_logs();
            if (result || entries.size() != 1 ||
                entries[0].log_context.execution_outcome != teaql::SqlExecutionOutcome::Failure ||
                entries[0].result_count || entries[0].trace_path.empty()) {
                throw std::runtime_error(
                    "Imported generated query lost its complete failure observation");
            }
        }
        user_context.reset();
        if (global.live_user_bytes() != 0) {
            throw std::runtime_error("Imported generated query retained a closed User Context");
        }
        std::cout << "Imported generated query failure observation and Context cleanup passed\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
