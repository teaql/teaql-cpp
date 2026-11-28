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

void workflow() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    Ref<SelectQuery> retained;
    auto escaped = [&] {
        auto executor = setup(*user_context);
        auto* database = user_context->get(executor).transport.connection().native_handle();
        check(
            sqlite3_exec(
                database,
                "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
                "VALUES(11,1,'excluded',1,NULL,NULL,NULL,1),"
                "(21,1,'included',2,NULL,NULL,NULL,1);"
                "INSERT INTO enrollment_data(id,school,note,version) "
                "VALUES(101,21,'first',1),(102,11,'second',1),(103,21,'third',1);",
                nullptr,
                nullptr,
                nullptr) == SQLITE_OK,
            "Seed separate relation-filter and pagination populations");
        auto Q = user_context->queries<query_factory>();
        auto memory = user_context->memory_resource();
        auto child = Q.schools().rawSqlFilter("name = 'included'").comment("Eligible schools");
        const auto& selected = require_value(
            Q.enrollments()
                .withSchoolMatching(child)
                .orderByIdAsc()
                .comment("Read enrollments for the complete child selection")
                .purpose("Preserve child raw-filter options inside relation membership")
                .executeForList(*user_context)
                .wait());
        check(selected.data.size() == 2 && selected.data[0].id() == 101 &&
                  selected.data[1].id() == 103,
              "Relation membership applies the child's independent SQL-filter options");
        const auto& page = require_value(
            Q.enrollments()
                .orderByIdAsc()
                .pageNumber(2, 1)
                .comment("Read the second enrollment page")
                .purpose("Execute the source-shaped page offset through ordinary list execution")
                .executeForList(*user_context)
                .wait());
        check(page.data.size() == 1 && page.data[0].id() == 102,
              "Ordinary list execution honors the generated one-based page API");
        auto source = Q.enrollments().rawSqlFilter("id = 101").comment("Converted enrollment");
        auto converted = std::move(source).intoQuery();
        check(converted.raw_sql_search_criteria.size() == 1 &&
                  converted.raw_sql_search_criteria[0] == "id = 101" && converted.comment_text &&
                  *converted.comment_text == "Converted enrollment",
              "Consumption retains independent raw filters and request comments");
        bool consumed = false;
        try {
            (void)source.query();
        } catch (const std::logic_error&) {
            consumed = true;
        }
        check(consumed, "A consumed generated request rejects subsequent access");
        EntityQuery<Enrollment, cpp_native_metadata::DataServiceExecutor> executable(*user_context);
        executable.mutate_selection([&](SelectQuery& query) {
            query = converted.clone(memory);
        });
        const auto& converted_result = require_value(
            executable.purpose("Execute the converted selection through the existing runtime")
                .executeForList(*user_context)
                .wait());
        check(converted_result.data.size() == 1 && converted_result.data[0].id() == 101,
              "Converted options affect actual SQLite execution");
        auto relation = Q.enrollments().selectSchoolWith(Q.schools());
        check(relation.coreQuery().relations.back().operation->method() == "selectSchoolWith",
              "Generated relation metadata identifies the actual native model entry");
        auto facet = Q.enrollments().facetBySchoolAs("choices", Q.schools());
        check(facet.queryOptions().facets.back().operation->method() == "facetBySchoolAs",
              "Generated facet metadata retains the native method and model identity");
        check(Q.enrollments().countAs("total").queryOptions().page_count_operation->method() ==
                  "countAs",
              "Native operation spelling follows the agreed C++ application naming rule");
        auto enhanced = Q.enrollments().enhanceChild(Q.schools().comment("Enhanced school"));
        auto enhanced_core = std::move(enhanced).intoQuery();
        check(enhanced_core.child_enhancements.size() == 1 &&
                  enhanced_core.child_enhancements[0].comment_text &&
                  *enhanced_core.child_enhancements[0].comment_text == "Enhanced school",
              "The consuming conversion retains complete enhanced child queries");
        retained = user_context->make_global<SelectQuery>(converted);
        return relation;
    }();
    user_context.reset();
    bool expired = false;
    try {
        (void)escaped.query();
    } catch (const ReferenceError&) {
        expired = true;
    }
    auto next_user_context = global.make_user_context();
    const auto& copy = next_user_context->get(next_user_context->rebind_global(retained));
    check(expired && copy.raw_sql_search_criteria.size() == 1 && copy.comment_text &&
              *copy.comment_text == "Converted enrollment" &&
              copy.raw_sql_search_criteria[0].get_allocator().resource() ==
                  global.memory_resource(),
          "Only explicit Global deep copies retain converted query data after Context deletion");
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Every User arena block is reclaimed");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    workflow();
    std::cout << "Generated request state workflow 8.2.0 passed\n";
}
