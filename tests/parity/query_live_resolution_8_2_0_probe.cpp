#include <cpp_native_metadata.hpp>
#include <iostream>
#include <sqlite3.h>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Model>
using Query = EntityQuery<Model, cpp_native_metadata::DataServiceExecutor>;

}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    Json::Array observations(global.memory_resource());
    for (bool changed : {false, true}) {
        auto user_context = global.make_user_context();
        {
            auto memory = user_context->memory_resource();
            auto executor = setup(*user_context);
            auto* database = user_context->get(executor).transport.connection().native_handle();
            if (sqlite3_exec(
                    database,
                    "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
                    "VALUES(11,1,'excluded',1,NULL,NULL,NULL,1),"
                    "(21,1,'included',2,NULL,NULL,NULL,1);"
                    "INSERT INTO enrollment_data(id,school,note,version) "
                    "VALUES(101,21,'first',1),(102,11,'second',1),(103,21,'third',1);",
                    nullptr,
                    nullptr,
                    nullptr) != SQLITE_OK) {
                throw std::runtime_error("Seed the actual generated SQLite runtime");
            }
            user_context->clear_sql_logs();
            auto source = Query<Enrollment>(*user_context).aggregateCount("rows");
            auto parent = source
                              .rollUpTo("school",
                                        "school_id",
                                        Query<School>(*user_context).unlimited(),
                                        "roll_up_to_school")
                              .andFilter(Expr::eq(memory, "rank", std::int32_t(2)));
            auto request = std::move(source)
                               .comment("Read the live school population")
                               .purpose("Resolve linked targets when execution begins");
            auto& future = request.executeForRows(*user_context);
            auto before_poll = user_context->sql_logs().size();
            if (changed) {
                parent.andFilter(Expr::eq(memory, "rank", std::int32_t(9)));
            }
            const auto& rows = require_value(future.wait());
            Json::Array counts(memory);
            for (const auto& row : rows.data) {
                auto* value = row.get("rows");
                if (!value || !value->try_u64()) {
                    throw std::runtime_error("An exact scalar count is required");
                }
                counts.emplace_back(Json(memory, *value->try_u64()));
            }
            Json::Array statements(memory);
            for (const auto& entry : user_context->sql_logs()) {
                statements.emplace_back(Json(memory, entry.sql));
            }
            Json::Object observation(memory);
            observation.emplace("id",
                                Json(memory, changed ? "changed_before_poll" : "unchanged_target"));
            observation.emplace("before_poll_statements", Json(memory, std::uint64_t(before_poll)));
            observation.emplace("counts", Json(memory, std::move(counts)));
            observation.emplace("sql", Json(memory, std::move(statements)));
            observations.emplace_back(Json(memory, std::move(observation)));
        }
    }
    std::cout
        << Json(global.memory_resource(), std::move(observations)).dump(global.memory_resource())
        << '\n';
}
