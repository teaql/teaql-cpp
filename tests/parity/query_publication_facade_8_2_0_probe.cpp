#include <cpp_native_metadata.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Model>
using Query = EntityQuery<Model, cpp_native_metadata::DataServiceExecutor>;

template <class Model>
void record(Json::Array& values, std::string_view id, const Query<Model>& query) {
    auto memory = query.memory_resource();
    Json::Object row(memory);
    row.emplace("id", Json(memory, id));
    row.emplace("value", Json(memory, debug_string(memory, query.selection())));
    values.emplace_back(Json(memory, std::move(row)));
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    {
        module(*user_context).apply_to(*user_context);
        auto memory = user_context->memory_resource();
        Json::Array values(memory);
        auto ordinary = Query<Enrollment>(*user_context).comment("Ordinary request");
        record(values, "ordinary", ordinary);
        auto source = Query<Enrollment>(*user_context).aggregateCount("rows");
        auto parent = source.rollUpTo(
            "school", "school_id", Query<School>(*user_context).unlimited(), "roll_up_to_school");
        record(values, "initial", source);
        parent.andFilter(Expr::eq(memory, "rank", std::int32_t(2))).comment("Eligible schools");
        record(values, "live_update", source);
        auto clone = source;
        parent.limit(1).rawSqlFilter("id > 0");
        record(values, "clone_frozen", clone);
        record(values, "second_update", source);
        auto platform = parent.rollUpTo("platform",
                                        "platform_id",
                                        Query<Platform>(*user_context)
                                            .unlimited()
                                            .andFilter(Expr::contain(memory, "name", "edge")),
                                        "roll_up_to_platform");
        record(values, "nested_update", source);
        auto statistical = Query<School>(*user_context).groupBy("rank").aggregateCount("schools");
        statistical = source.rollUpTo(
            "school", "school_id", std::move(statistical), "roll_up_to_school_with");
        record(values, "statistical_parent", source);
        auto rebound = clone;
        auto statistical_copy =
            rebound.rollUpTo("school", "school_id", statistical, "roll_up_to_school_with");
        record(values, "rebound_navigation", rebound);
        auto protected_source = Query<Enrollment>(*user_context);
        protected_source.filterRelation(
            "school_id",
            "id",
            School::entity_descriptor(memory),
            Query<School>(*user_context).andFilter(Expr::eq(memory, "rank", std::int32_t(9))),
            false,
            "school");
        protected_source.aggregateCount("rows");
        auto protected_parent =
            protected_source.rollUpTo("school",
                                      "school_id",
                                      Query<School>(*user_context)
                                          .unlimited()
                                          .andFilter(Expr::eq(memory, "rank", std::int32_t(2))),
                                      "roll_up_to_school");
        auto protected_frozen = protected_source;
        auto replacement =
            protected_frozen.rollUpTo("school", "school_id", statistical, "roll_up_to_school_with");
        record(values, "business_filter_preserved", protected_frozen);
        auto repeated = Query<Enrollment>(*user_context).aggregateCount("rows");
        auto same_parent = repeated.rollUpTo(
            "school", "school_id", Query<School>(*user_context).unlimited(), "roll_up_to_school");
        same_parent = repeated.rollUpTo("alternate_school",
                                        "alternate_school_id",
                                        std::move(same_parent),
                                        "roll_up_to_alternate_school_with");
        same_parent.andFilter(Expr::eq(memory, "rank", std::int32_t(3)));
        record(values, "repeated_target", repeated);
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
