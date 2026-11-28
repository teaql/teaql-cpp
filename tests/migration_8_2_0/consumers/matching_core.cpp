#include <cpp_native_metadata.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/core/debug.hpp>
#include <teaql/core/request_matching.hpp>
#include <teaql/runtime/generated_query_matching.hpp>
#endif
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

void value(Json::Array& values,
           Memory memory,
           std::string_view id,
           const std::optional<String>& text) {
    Json::Object row(memory);
    row.emplace("id", Json(memory, id));
    row.emplace("value", text ? Json(memory, *text) : Json(memory));
    values.emplace_back(Json(memory, std::move(row)));
}

void helper(Json::Array& values,
            Memory memory,
            std::string_view id,
            std::optional<Expr> expression) {
    auto output = request::criteria_alternatives_excluding_version(memory, expression);
    value(values, memory, id, output ? std::optional(debug_string(memory, *output)) : std::nullopt);
}

template <class Query>
void query(Json::Array& values, Memory memory, std::string_view id, const Query& request) {
    value(values, memory, id, debug_string(memory, request.query()));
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
        helper(values, memory, "absent", {});
        helper(values, memory, "version", Expr::gt(memory, "version", std::int64_t(0)));
        helper(values, memory, "version_between", Expr::between(memory, "version", 1, 5));
        helper(values, memory, "version_null", Expr::is_null(memory, "version"));
        helper(values, memory, "version_not_null", Expr::is_not_null(memory, "version"));
        helper(values, memory, "ordinary", Expr::eq(memory, "name", "plain"));
        helper(values, memory, "empty_and", Expr(memory, Expr::Kind::And));
        Expr top(memory, Expr::Kind::And);
        top.args.emplace_back(Expr::gt(memory, "version", std::int64_t(0)));
        top.args.emplace_back(Expr::eq(memory, "name", "first"));
        top.args.emplace_back(Expr::gt(memory, "rank", 2));
        helper(values, memory, "top_alternatives", std::move(top));
        Expr nested(memory, Expr::Kind::And);
        Expr inner(memory, Expr::Kind::And);
        inner.args.emplace_back(Expr::gt(memory, "version", std::int64_t(0)));
        inner.args.emplace_back(Expr::eq(memory, "name", "nested"));
        nested.args.emplace_back(std::move(inner));
        nested.args.emplace_back(Expr::eq(memory, "name", "outer"));
        helper(values, memory, "nested_and", std::move(nested));
        Expr either(memory, Expr::Kind::Or);
        either.args.emplace_back(Expr::gt(memory, "version", std::int64_t(0)));
        either.args.emplace_back(Expr::eq(memory, "name", "nested"));
        helper(values, memory, "nested_or", std::move(either));
        helper(values,
               memory,
               "version_identity",
               Expr::binary(Expr::identity(Expr::column(memory, "version")),
                            BinaryOp::Gt,
                            Expr::value(memory, std::int64_t(0))));
        helper(values,
               memory,
               "reversed_version",
               Expr::binary(Expr::value(memory, std::int64_t(0)),
                            BinaryOp::Lt,
                            Expr::column(memory, "version")));
        helper(values, memory, "case_sensitive", Expr::gt(memory, "Version", std::int64_t(0)));

        using Leaf = EntityQuery<Enrollment, cpp_native_metadata::DataServiceExecutor>;
        auto child = Q.enrollments()
                         .withNoteContaining("alternative")
                         .andFilter(Expr::gt(memory, "id", std::int64_t(10)))
                         .pageOffset(1, 2)
                         .orderByIdDesc();
        Leaf parent(*user_context);
        parent.andFilter(Expr::contain(memory, "note", "parent"));
        detail::match_query_criteria(parent, child.runtimeQuery());
        query(values, memory, "leaf_criteria", parent);
        Leaf ids(*user_context);
        ids.andFilter(Expr::contain(memory, "note", "parent"));
        detail::match_query_ids(ids, child.runtimeQuery());
        query(values, memory, "leaf_ids", ids);
        auto aggregate_child =
            Q.enrollments()
                .groupByNote()
                .countAs("rows")
                .having(Expr::gt(memory, "rows", std::int64_t(1)))
                .addAggregate(NamedExpr(
                    std::allocator_arg, Allocator(memory), "counted", Expr::count_all(memory)));
        Leaf ignores(*user_context);
        ignores.andFilter(Expr::contain(memory, "note", "parent"));
        detail::match_query_criteria(ignores, aggregate_child.runtimeQuery());
        query(values, memory, "leaf_ignores_noncriteria", ignores);
        EntityQuery<School, cpp_native_metadata::DataServiceExecutor> family(*user_context);
        auto academy = Q.academies().withCampusCodeIs("lab").limit(2);
        detail::match_query_ids(family, academy.runtimeQuery());
        query(values, memory, "family_ids", family);
        EntityQuery<School, cpp_native_metadata::DataServiceExecutor> alternatives(*user_context);
        auto first = Q.academies().withCampusCodeIs("lab");
        auto second = Q.researchAcademies().withNameContaining("research");
        const std::array<int, 2> choices{0, 1};
        detail::match_query_alternatives(alternatives, choices, [&](int index) {
            if (index == 0) {
                return detail::matching_query_membership(alternatives, first.runtimeQuery());
            }
            return detail::matching_query_membership(alternatives, second.runtimeQuery());
        });
        query(values, memory, "family_alternatives", alternatives);
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
