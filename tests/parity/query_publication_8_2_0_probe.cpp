#include <cpp_native_metadata.hpp>
#include <teaql/runtime/detail/query_publication.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;
using Publication = detail::QueryPublication;

request::QuerySelection resolved(const Publication& publication) {
    auto result = publication.resolve();
    if (!result) {
        throw std::runtime_error(std::string(result.error().message()));
    }
    return std::move(result).value();
}

Publication frozen(const Publication& publication, UserContext& user_context) {
    auto result = publication.freeze_to(user_context);
    if (!result) {
        throw std::runtime_error(std::string(result.error().message()));
    }
    return std::move(result).value();
}

template <class Model>
void bind(const Publication& source,
          const Publication& target,
          std::string_view property,
          std::string_view storage,
          std::string_view method) {
    auto memory = source.memory_resource();
    auto descriptor = Model::entity_descriptor(memory);
    auto operation = QueryOperation::create(memory, QueryOperationKind::Aggregate, method);
    operation.with_relation(property);
    auto result = source.bind(property, storage, descriptor, operation, target);
    if (!result) {
        throw std::runtime_error(std::string(result.error().message()));
    }
}

void record(Json::Array& values,
            Memory memory,
            std::string_view id,
            const Publication& publication) {
    auto selection = resolved(publication);
    Json::Object row(memory);
    row.emplace("id", Json(memory, id));
    row.emplace("value", Json(memory, debug_string(memory, selection)));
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
        auto ordinary = Publication::create(
            *user_context, Q.enrollments().comment("Ordinary request").selection());
        record(values, memory, "ordinary", ordinary);
        auto source =
            Publication::create(*user_context, Q.enrollments().aggregateCount("rows").selection());
        auto parent_request = Q.schools().unlimited();
        auto parent = Publication::create(*user_context, parent_request.selection());
        bind<School>(source, parent, "school", "school_id", "roll_up_to_school");
        record(values, memory, "initial", source);
        parent_request.withRankIs(std::int32_t(2)).comment("Eligible schools");
        parent.publish(parent_request.selection());
        record(values, memory, "live_update", source);
        auto clone = frozen(source, *user_context);
        parent_request.limit(1).rawSqlFilter("id > 0");
        parent.publish(parent_request.selection());
        record(values, memory, "clone_frozen", clone);
        record(values, memory, "second_update", source);
        auto platform = Publication::create(
            *user_context, Q.platforms().unlimited().withNameContaining("edge").selection());
        bind<Platform>(parent, platform, "platform", "platform_id", "roll_up_to_platform");
        record(values, memory, "nested_update", source);
        auto statistical = Publication::create(
            *user_context, Q.schools().groupByRank().aggregateCount("schools").selection());
        bind<School>(source, statistical, "school", "school_id", "roll_up_to_school_with");
        record(values, memory, "statistical_parent", source);
        auto rebound = frozen(clone, *user_context);
        bind<School>(rebound, statistical, "school", "school_id", "roll_up_to_school_with");
        record(values, memory, "rebound_navigation", rebound);
        auto protected_source =
            Publication::create(*user_context,
                                Q.enrollments()
                                    .withSchoolMatching(Q.schools().withRankIs(std::int32_t(9)))
                                    .aggregateCount("rows")
                                    .selection());
        auto protected_parent = Publication::create(
            *user_context, Q.schools().unlimited().withRankIs(std::int32_t(2)).selection());
        bind<School>(
            protected_source, protected_parent, "school", "school_id", "roll_up_to_school");
        auto protected_frozen = frozen(protected_source, *user_context);
        bind<School>(
            protected_frozen, statistical, "school", "school_id", "roll_up_to_school_with");
        record(values, memory, "business_filter_preserved", protected_frozen);
        auto repeated =
            Publication::create(*user_context, Q.enrollments().aggregateCount("rows").selection());
        auto same_parent_request = Q.schools().unlimited();
        auto same_parent = Publication::create(*user_context, same_parent_request.selection());
        bind<School>(repeated, same_parent, "school", "school_id", "roll_up_to_school");
        bind<School>(repeated,
                     same_parent,
                     "alternate_school",
                     "alternate_school_id",
                     "roll_up_to_alternate_school_with");
        same_parent_request.withRankIs(std::int32_t(3));
        same_parent.publish(same_parent_request.selection());
        record(values, memory, "repeated_target", repeated);
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
