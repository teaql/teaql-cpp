#include <cpp_native_metadata.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Marker>
void record(Json::Array& values,
            Memory memory,
            std::string_view id,
            EnrollmentRequest<false, Marker> query) {
    String value("core: ", memory);
    value += debug_string(memory, query.coreQuery());
    value += "\noptions: ";
    value += debug_string(memory, query.queryOptions());
    value += "\nselection: ";
    value += debug_string(memory, query.selection());
    value += "\nconverted: ";
    value += debug_string(memory, std::move(query).intoQuery());
    Json::Object item(memory);
    item.emplace("id", Json(memory, id));
    item.emplace("value", Json(memory, value));
    values.emplace_back(Json(memory, std::move(item)));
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
        record(values, memory, "default", Q.enrollments());
        record(values, memory, "comment", Q.enrollments().comment("first").comment("last"));
        record(values, memory, "raw_sql", Q.enrollments().rawSql("SELECT id FROM enrollment_data"));
        record(values,
               memory,
               "raw_filters",
               Q.enrollments().rawSqlFilter("id > 1").rawSqlFilter("id < 9"));
        record(values, memory, "property", Q.enrollments().createPropertyAs("calculated", "7"));
        record(values, memory, "count", Q.enrollments().count());
        record(values, memory, "named_count", Q.enrollments().countAs("business_total"));
        record(values, memory, "aggregate_count", Q.enrollments().aggregateCount("rows"));
        record(values, memory, "page_zero", Q.enrollments().pageNumber(0, 3));
        record(values, memory, "page_number", Q.enrollments().pageNumber(3, 4));
        record(values, memory, "page_overflow", Q.enrollments().pageNumber(UINT64_MAX, UINT64_MAX));
        record(
            values, memory, "page_aliases", Q.enrollments().limit(7).offsetOnly(2).pageDefault(2));
        record(values, memory, "unlimited", Q.enrollments().pageOffset(2, 3).unlimited());
        record(values,
               memory,
               "continuous",
               Q.enrollments().optimizeForContinuousPageFetch().optimizeForContinuousPageFetchWith(
                   "board", 37));
        record(values,
               memory,
               "id_set",
               Q.enrollments().optimizePaginationWithIdSet().optimizePaginationWithIdSetConfig(
                   "board", 37, 123));
        record(values, memory, "stream", Q.enrollments().stream(3).topNProbeParentThreshold(0));
        record(values,
               memory,
               "relation",
               Q.enrollments().selectSchoolWith(
                   Q.schools().withNameContaining("parent").comment("related").limit(2)));
        record(values,
               memory,
               "relation_filter",
               Q.enrollments().withSchoolMatching(
                   Q.schools().withNameContaining("parent").comment("related").limit(2)));
        record(
            values,
            memory,
            "facet",
            Q.enrollments().facetBySchoolAs(
                "choices", Q.schools().withNameContaining("parent").comment("related").limit(2)));
        record(values,
               memory,
               "enhance",
               Q.enrollments().enhanceChild(
                   Q.schools().withNameContaining("parent").comment("related").limit(2)));
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
