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

void seed(UserContext& user_context) {
    auto executor = setup(user_context);
    auto* database = user_context.get(executor).transport.connection().native_handle();
    check(
        sqlite3_exec(
            database,
            "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
            "VALUES(11,1,'base',1,NULL,NULL,NULL,1),"
            "(21,1,'academy',2,NULL,NULL,NULL,1),(22,1,'research',3,NULL,NULL,NULL,1);"
            "INSERT INTO academy_data(id,campus_code) VALUES(21,'lab'),(22,'lab');"
            "INSERT INTO research_academy_data(id,budget) VALUES(22,'12.50');"
            "INSERT INTO enrollment_data(id,school,note,version) "
            "VALUES(101,11,'parent',1),(102,11,'alternative',1),"
            "(103,11,'parent alternative',1),(104,11,'other',1),(105,11,'parent',1);",
            nullptr,
            nullptr,
            nullptr) == SQLITE_OK,
        "Seed distinct leaf and joined-family matching populations");
}

void workflow() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    seed(*user_context);
    seed(*next_user_context);
    std::optional<EnrollmentRequest<false>> retained;
    auto escaped = [&] {
        auto Q = user_context->queries<query_factory>();
        auto memory = user_context->memory_resource();
        auto child = Q.enrollments()
                         .withNoteContaining("alternative")
                         .andFilter(Expr::gt(memory, "id", std::int64_t(101)))
                         .pageOffset(0, 1)
                         .orderByIdDesc();
        auto criteria =
            Q.enrollments().withNoteContaining("parent").matchingAnyOf(child).orderByIdAsc();
        auto alias = Q.enrollments().withNoteContaining("parent").matchAnyOf(child).orderByIdAsc();
        check(alias.query() == criteria.query(),
              "The matching alias has identical request semantics before adding execution intent");
        const auto& alternatives = require_value(
            criteria.comment("Read generated criterion alternatives")
                .purpose("Preserve the parent filter without importing child pagination")
                .executeForList(*user_context)
                .wait());
        check(alternatives.data.size() == 2 && alternatives.data[0].id() == 103 &&
                  alternatives.data[1].id() == 105,
              "Generated leaf alternatives use OR while retaining the parent conjunction");
        auto ids = Q.enrollments().withNoteContaining("parent").matchingIdsOf(child);
        const auto& membership =
            require_value(ids.comment("Read generated matching identities")
                              .purpose("Retain the child conjunction, ordering and limit")
                              .executeForList(*user_context)
                              .wait());
        check(membership.data.size() == 1 && membership.data[0].id() == 103,
              "Generated ID matching preserves the complete child membership query");
        const auto& joined = require_value(
            Q.schools()
                .matchingIdsOf(Q.academies().withCampusCodeIs("lab").orderByIdDesc().limit(1))
                .comment("Read generated joined-family identities")
                .purpose("Resolve the child's real joined storage descriptor")
                .executeForList(*user_context)
                .wait());
        check(joined.data.size() == 1 && joined.data[0].id() == 22,
              "Generated family membership uses actual inherited storage");
        const std::array family{
            SchoolMatchingRequest(Q.schools().withIdIs(11)),
            SchoolMatchingRequest(Q.researchAcademies().withCampusCodeIs("lab").limit(1))};
        auto family_query = Q.schools().matchingAnyOf(family).orderByIdAsc();
        const auto& family_result =
            require_value(family_query.comment("Read heterogeneous generated matching alternatives")
                              .purpose("Combine root and deep descendant ID populations")
                              .executeForList(*user_context)
                              .wait());
        check(family_result.data.size() == 2 && family_result.data[0].id() == 11 &&
                  family_result.data[1].id() == 22,
              "Typed family alternatives retain their respective model metadata");
        const auto& wrapped_ids = require_value(
            Q.schools()
                .matchingIdsOf(family[1])
                .comment("Read IDs through an explicit family wrapper")
                .purpose("Accept the same typed family input as the original generated request")
                .executeForList(*user_context)
                .wait());
        check(wrapped_ids.data.size() == 1 && wrapped_ids.data[0].id() == 22,
              "A family wrapper is an ID-matching input independently of a concrete request type");
        auto unchanged = Q.schools();
        const auto before = unchanged.query().clone(memory);
        const std::array<SchoolMatchingRequest, 0> empty{};
        unchanged.matchAnyOf(empty);
        check(unchanged.query() == before, "An empty family list does not filter the destination");
        auto empty_leaf = Q.enrollments().withNoteContaining("parent");
        const auto leaf_before = empty_leaf.query().clone(memory);
        empty_leaf.matchingAnyOf(Q.enrollments());
        check(empty_leaf.query() == leaf_before,
              "The default version-only child adds no criterion");
        auto next_Q = next_user_context->queries<query_factory>();
        const std::array mixed{SchoolMatchingRequest(Q.academies().withCampusCodeIs("lab")),
                               SchoolMatchingRequest(next_Q.schools())};
        bool rejected = false;
        try {
            unchanged.matchingAnyOf(mixed);
        } catch (const ReferenceError&) {
            rejected = true;
        }
        check(rejected && unchanged.query() == before,
              "A foreign later family alternative rejects before destination mutation");
        auto copied_child = child.copyTo(*next_user_context);
        retained.emplace(
            next_Q.enrollments().withNoteContaining("parent").matchingIdsOf(copied_child));
        return std::pair(std::move(criteria), SchoolMatchingRequest(Q.academies()));
    }();
    user_context.reset();
    bool query_expired = false;
    bool family_expired = false;
    try {
        (void)escaped.first.query();
    } catch (const ReferenceError&) {
        query_expired = true;
    }
    try {
        auto next_Q = next_user_context->queries<query_factory>();
        (void)escaped.second.condition(next_Q.schools().runtimeQuery());
    } catch (const ReferenceError&) {
        family_expired = true;
    }
    check(query_expired && family_expired,
          "Neither a generated request nor a family wrapper extends Context lifetime");
    const auto& copied_result = require_value(
        retained->comment("Execute an explicit destination copy after source deletion")
            .purpose("Retain nested matching data only in the declared destination Context")
            .executeForList(*next_user_context)
            .wait());
    check(copied_result.data.size() == 1 && copied_result.data[0].id() == 103,
          "An explicit cross-Context copy survives source deletion and executes");
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "All generated matching Context blocks are reclaimed");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    workflow();
    std::cout << "Generated matching workflow 8.2.0 passed\n";
}
