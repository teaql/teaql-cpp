#include <cpp_native_metadata.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/core/debug.hpp>
#endif
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Request>
void record(Json::Array& values, Memory memory, std::string_view id, const Request& query) {
    Json::Object item(memory);
    item.emplace("id", Json(memory, id));
    item.emplace("value", Json(memory, debug_string(memory, query.query())));
    values.emplace_back(Json(memory, std::move(item)));
}

template <class Destination, class Source>
concept MatchingInput =
    requires(Destination destination, const Source& source) { destination.matchingIdsOf(source); };

static_assert(MatchingInput<SchoolRequest<false>, AcademyRequest<false>>);
static_assert(!MatchingInput<SchoolRequest<false>, EnrollmentRequest<false>>);
static_assert(!MatchingInput<EnrollmentRequest<false>, SchoolRequest<false>>);
static_assert(!MatchingInput<SchoolRequest<false>, AcademyRequest<true>>);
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
        auto child = Q.enrollments()
                         .withNoteContaining("alternative")
                         .andFilter(Expr::gt(memory, "id", std::int64_t(10)))
                         .pageOffset(1, 2)
                         .orderByIdDesc();
        record(values,
               memory,
               "leaf_criteria",
               Q.enrollments().withNoteContaining("parent").matchingAnyOf(child));
        record(values,
               memory,
               "leaf_ids",
               Q.enrollments().withNoteContaining("parent").matchingIdsOf(child));
        auto ignored =
            Q.enrollments()
                .groupByNote()
                .countAs("rows")
                .having(Expr::gt(memory, "rows", std::int64_t(1)))
                .addAggregate(NamedExpr(
                    std::allocator_arg, Allocator(memory), "counted", Expr::count_all(memory)));
        record(values,
               memory,
               "leaf_ignores_noncriteria",
               Q.enrollments().withNoteContaining("parent").matchingAnyOf(ignored));
        record(values,
               memory,
               "family_ids",
               Q.schools().matchingIdsOf(Q.academies().withCampusCodeIs("lab").limit(2)));
        const std::array family{
            SchoolMatchingRequest(Q.academies().withCampusCodeIs("lab")),
            SchoolMatchingRequest(Q.researchAcademies().withNameContaining("research"))};
        record(values, memory, "family_alternatives", Q.schools().matchingAnyOf(family));
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
