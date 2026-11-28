#include <cpp_native_metadata.hpp>
#include <teaql/core/debug.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Request>
void record(Json::Array& values, Memory memory, std::string_view id, const Request& query) {
    Json::Object value(memory);
    value.emplace("id", Json(memory, id));
    value.emplace("query", Json(memory, debug_string(memory, query.query())));
    values.emplace_back(Json(memory, std::move(value)));
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    {
        module(*user_context).apply_to(*user_context);
        auto memory = user_context->memory_resource();
        auto Q = user_context->queries<query_factory>();
        Json::Array values(memory);
        record(values, memory, "default", Q.schools());
        record(values, memory, "minimal", Q.schoolsMinimal());
        NamedExpr total(std::allocator_arg,
                        Allocator(memory),
                        "rank_total",
                        Expr::sum_expr(Expr::column(memory, "rank")));
        record(values,
               memory,
               "statistics",
               Q.schools()
                   .groupByName()
                   .countDistinctRankAs("unique_ranks")
                   .addAggregate(total)
                   .having(Expr::lt(memory, "rank_total", 10))
                   .having(Expr::lte(memory, "unique_ranks", 3))
                   .addOrderByDescending("unique_ranks")
                   .addOrderByAscending("name"));
        record(values, memory, "foreign_key", Q.schools().countDistinctPlatform());
        record(values,
               memory,
               "nullable",
               Q.schools()
                   .countDistinctOptionalRankAs("optional_values")
                   .countDistinctPayloadAs("payload_values"));
        record(values, memory, "boolean", Q.specialists().countDistinctActive());
        record(values,
               memory,
               "gbk",
               Q.schools().groupByName().countAs("schools").addOrderByAscendingUsingGbk("name"));
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
