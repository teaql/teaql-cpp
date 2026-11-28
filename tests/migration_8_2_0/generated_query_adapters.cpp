#include <cpp_native_metadata.hpp>
#include <iostream>
#include <sqlite3.h>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void integer(const CompactRow& row, std::string_view name, std::int64_t expected) {
    const auto* value = row.get(name);
    check(value && value->try_i64() == expected,
          "A selected generated statistic has the wrong value");
}

void generated_query_adapters() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto escaped = [&] {
        auto executor = setup(*user_context);
        auto* database = user_context->get(executor).transport.connection().native_handle();
        check(
            sqlite3_exec(
                database,
                "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
                "VALUES(11,1,'same',1,NULL,NULL,NULL,1),"
                "(12,1,'same',2,3,NULL,NULL,1),(13,1,'other',3,3,NULL,NULL,1),"
                "(14,1,'excluded',4,3,NULL,NULL,1),(15,1,'excluded',5,3,NULL,NULL,1),"
                "(16,1,'excluded',6,3,NULL,NULL,1)",
                nullptr,
                nullptr,
                nullptr) == SQLITE_OK,
            "Seed the real SQLite grouped-query fixture");
        auto memory = user_context->memory_resource();
        auto Q = user_context->queries<query_factory>();
        NamedExpr total(std::allocator_arg,
                        Allocator(memory),
                        "rank_total",
                        Expr::sum_expr(Expr::column(memory, "rank")));
        auto request = Q.schools()
                           .groupByName()
                           .countDistinctRankAs("unique_ranks")
                           .addAggregate(total)
                           .having(Expr::lt(memory, "rank_total", 10))
                           .having(Expr::lte(memory, "unique_ranks", 3))
                           .addOrderByDescending("unique_ranks")
                           .addOrderByAscending("name");
        check(request.query().having_predicate && request.query().order_by.size() == 2,
              "HAVING composes and statistical result orders append");
        const auto& rows =
            require_value(request.comment("Inspect two generated statistical cells")
                              .purpose("Qualify complete aggregate AST and result-key binding")
                              .executeForRows(*user_context)
                              .wait());
        check(rows.data.size() == 2 && rows.data[0].get("name")->try_text() == "same" &&
                  rows.data[1].get("name")->try_text() == "other",
              "Generated selected-result ordering uses the aggregate alias");
        integer(rows.data[0], "unique_ranks", 2);
        integer(rows.data[1], "unique_ranks", 1);
        integer(rows.data[0], "rank_total", 3);
        integer(rows.data[1], "rank_total", 3);
        const auto& references =
            require_value(Q.schools()
                              .countDistinctPlatform()
                              .comment("Count distinct generated foreign keys")
                              .purpose("Keep query identity separate from physical column")
                              .executeForRows(*user_context)
                              .wait());
        check(references.data.size() == 1, "An ungrouped distinct count has one output cell");
        integer(references.data[0], "platform_distinct_count", 1);
        const auto& nullable =
            require_value(Q.schools()
                              .countDistinctOptionalRankAs("optional_values")
                              .countDistinctPayloadAs("payload_values")
                              .comment("Count actual nullable scalar values")
                              .purpose("Preserve SQL NULL distinct-count semantics")
                              .executeForRows(*user_context)
                              .wait());
        integer(nullable.data[0], "optional_values", 1);
        integer(nullable.data[0], "payload_values", 0);
        const auto& booleans = require_value(Q.specialists()
                                                 .countDistinctActive()
                                                 .comment("Count an empty Boolean population")
                                                 .purpose("Retain modeled scalar classification")
                                                 .executeForRows(*user_context)
                                                 .wait());
        integer(booleans.data[0], "active_distinct_count", 0);

        auto other_user_context = global.make_user_context();
        {
            const auto other_memory = other_user_context->memory_resource();
            auto foreign_condition = Expr::gt(other_memory, "rank_total", 0);
            NamedExpr foreign_total(std::allocator_arg,
                                    Allocator(other_memory),
                                    "foreign_total",
                                    Expr::sum_expr(Expr::column(other_memory, "rank")));
            auto protected_request = Q.schools();
            bool having_rejected = false;
            try {
                protected_request.having(foreign_condition);
            } catch (const std::invalid_argument&) {
                having_rejected = true;
            }
            bool aggregate_rejected = false;
            try {
                protected_request.addAggregate(foreign_total);
            } catch (const std::invalid_argument&) {
                aggregate_rejected = true;
            }
            check(having_rejected && aggregate_rejected &&
                      !protected_request.query().having_predicate &&
                      !protected_request.query().has_aggregate_projection(),
                  "Foreign Context inputs reject before changing the query");
        }
        other_user_context.reset();
        const auto& gbk =
            Q.schools()
                .groupByName()
                .countAs("schools")
                .addOrderByAscendingUsingGbk("name")
                .comment("Check the explicit deferred collation boundary")
                .purpose("Reject unsupported GBK instead of substituting another order")
                .executeForRows(*user_context)
                .wait();
        check(!gbk && gbk.error().to_string(memory).find("GBK") != String::npos,
              "Deferred SQLite GBK ordering reports a capability error");
        return Q.schools().having(Expr::gt(memory, "rank_total", 0));
    }();
    user_context.reset();
    bool expired = false;
    try {
        (void)escaped.query();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired && global.live_user_bytes() == 0,
          "Escaped query wrappers reject after actual Context deletion and retain no User blocks");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    generated_query_adapters();
    std::cout << "Generated query adapters 8.2.0 passed\n";
}
