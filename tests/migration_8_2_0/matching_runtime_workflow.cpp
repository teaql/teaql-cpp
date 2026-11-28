#include <cpp_native_metadata.hpp>
#include <teaql/runtime/generated_query_matching.hpp>
#include <iostream>
#include <sqlite3.h>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;
using Leaf = EntityQuery<Enrollment, cpp_native_metadata::DataServiceExecutor>;
using Family = EntityQuery<School, cpp_native_metadata::DataServiceExecutor>;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void workflow() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    Ref<Expr> retained;
    auto escaped = [&] {
        auto executor = setup(*user_context);
        auto* database = user_context->get(executor).transport.connection().native_handle();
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
            "Seed leaf and joined-family matching populations");
        auto memory = user_context->memory_resource();
        auto Q = user_context->queries<query_factory>();
        auto child = Q.enrollments()
                         .withNoteContaining("alternative")
                         .andFilter(Expr::gt(memory, "id", std::int64_t(101)))
                         .pageOffset(0, 1)
                         .orderByIdDesc();
        Leaf criteria(*user_context);
        criteria.andFilter(Expr::contain(memory, "note", "parent"));
        detail::match_query_criteria(criteria, child.runtimeQuery());
        criteria.mutate_selection([](SelectQuery& query) {
            query.order_asc("id");
        });
        const auto& alternatives =
            require_value(criteria.comment("Read top-level criterion alternatives")
                              .purpose("Separate criterion matching from membership pagination")
                              .executeForList(*user_context)
                              .wait());
        check(alternatives.data.size() == 2 && alternatives.data[0].id() == 103 &&
                  alternatives.data[1].id() == 105,
              "Criterion alternatives ignore child paging and retain the parent's business filter");
        Leaf ids(*user_context);
        ids.andFilter(Expr::contain(memory, "note", "parent"));
        detail::match_query_ids(ids, child.runtimeQuery());
        const auto& membership =
            require_value(ids.comment("Read selected child identities")
                              .purpose("Retain the child conjunction and limit")
                              .executeForList(*user_context)
                              .wait());
        check(membership.data.size() == 1 && membership.data[0].id() == 103,
              "ID matching preserves the complete child membership query");
        Family joined(*user_context);
        auto academy = Q.academies().withCampusCodeIs("lab").orderByIdDesc().limit(1);
        detail::match_query_ids(joined, academy.runtimeQuery());
        const auto& family =
            require_value(joined.comment("Match a joined child family's IDs")
                              .purpose("Use actual child table and inherited field metadata")
                              .executeForList(*user_context)
                              .wait());
        check(family.data.size() == 1 && family.data[0].id() == 22,
              "A child descriptor resolves joined storage instead of a placeholder table");

        auto other_user_context = global.make_user_context();
        {
            module(*other_user_context).apply_to(*other_user_context);
            auto other_Q = other_user_context->queries<query_factory>();
            auto foreign = other_Q.enrollments();
            Leaf protected_query(*user_context);
            const auto before = protected_query.query().clone(memory);
            bool rejected = false;
            const std::array<int, 2> choices{0, 1};
            try {
                detail::match_query_alternatives(protected_query, choices, [&](int index) {
                    if (index == 0) {
                        return detail::matching_query_membership(protected_query,
                                                                 child.runtimeQuery());
                    }
                    return detail::matching_query_membership(protected_query,
                                                             foreign.runtimeQuery());
                });
            } catch (const ReferenceError&) {
                rejected = true;
            }
            check(rejected && protected_query.query() == before,
                  "A foreign later alternative rejects before any destination mutation");
        }
        other_user_context.reset();
        String text(8192, 'x', memory);
        std::optional<Expr> source(Expr::eq(memory, "label", text));
        auto copy =
            request::criteria_alternatives_excluding_version(global.memory_resource(), source);
        check(bool(copy), "A retained criterion is present");
        retained = global.make_ref<Expr>(std::move(*copy));
        return criteria;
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
    check(expired && copy.args[1].literal.try_text()->size() == 8192 &&
              copy.args[1].literal.memory_resource() == global.memory_resource(),
          "Actual User deletion invalidates queries while explicit Global nested copies survive");
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Both User Contexts release their arena blocks");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    workflow();
    std::cout << "Matching runtime workflow 8.2.0 passed\n";
}
