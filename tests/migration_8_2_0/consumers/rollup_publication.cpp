#include <cpp_native_metadata.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#endif
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Request>
void record(Json::Array& values, std::string_view id, const Request& query) {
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
        auto Q = user_context->queries<query_factory>();
        auto memory = user_context->memory_resource();
        Json::Array values(memory);
        auto ordinary = Q.enrollments().comment("Ordinary request");
        record(values, "ordinary", ordinary);
        auto source = Q.enrollments().aggregateCount("rows");
        auto parent = source.rollUpToSchool();
        record(values, "initial", source);
        parent.withRankIs(std::int32_t(2)).comment("Eligible schools");
        record(values, "live_update", source);
        auto clone = source;
        parent.limit(1).rawSqlFilter("id > 0");
        record(values, "clone_frozen", clone);
        record(values, "second_update", source);
        auto platform = parent.rollUpToPlatform().withNameContaining("edge");
        record(values, "nested_update", source);
        auto statistical = Q.schools().groupByRank().aggregateCount("schools");
        statistical = source.rollUpToSchoolWith(std::move(statistical));
        record(values, "statistical_parent", source);
        auto rebound = clone;
        auto statistical_copy = rebound.rollUpToSchoolWith(statistical);
        record(values, "rebound_navigation", rebound);
        auto protected_source = Q.enrollments();
        protected_source.withSchoolMatching(Q.schools().withRankIs(std::int32_t(9)));
        protected_source.aggregateCount("rows");
        auto protected_parent = protected_source.rollUpToSchool().withRankIs(std::int32_t(2));
        auto protected_frozen = protected_source;
        auto replacement = protected_frozen.rollUpToSchoolWith(statistical);
        record(values, "business_filter_preserved", protected_frozen);
        auto repeated = Q.enrollments().aggregateCount("rows");
        auto same_parent = repeated.rollUpToSchool();
        same_parent = repeated.rollUpToAlternateSchoolWith(std::move(same_parent));
        same_parent.withRankIs(std::int32_t(3));
        record(values, "repeated_target", repeated);
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
