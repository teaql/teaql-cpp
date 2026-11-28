#include <cpp_native_metadata.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Model>
using Query = EntityQuery<Model, cpp_native_metadata::DataServiceExecutor>;

void record(Json::Array& values,
            std::string_view id,
            const Query<Enrollment>& source,
            std::string_view outcome) {
    auto memory = source.memory_resource();
    Json::Object row(memory);
    row.emplace("id", Json(memory, id));
    row.emplace("value", Json(memory, debug_string(memory, source.selection())));
    row.emplace("outcome", Json(memory, outcome));
    values.emplace_back(Json(memory, std::move(row)));
}

auto parent_for(Query<Enrollment>& source, UserContext& user_context) {
    return source
        .rollUpTo(
            "school", "school_id", Query<School>(user_context).unlimited(), "roll_up_to_school")
        .andFilter(Expr::eq(user_context.memory_resource(), "rank", std::int32_t(2)))
        .comment("Execute a configured parent")
        .limit(7)
        .purpose("Trace the executed parent");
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
        {
            auto source = Query<Enrollment>(*user_context).aggregateCount("rows");
            auto parent = parent_for(source, *user_context);
            record(values, "purpose_staged", source, "not_polled");
            auto& future = parent.executeForRows(*user_context);
            record(values, "future_created", source, "not_polled");
            future.cancel();
            record(values, "future_dropped", source, "dropped");
        }
        for (std::string_view entry :
             {"list", "rows", "count", "exists", "first", "one", "stream"}) {
            auto source = Query<Enrollment>(*user_context).aggregateCount("rows");
            auto parent = parent_for(source, *user_context);
            bool success;
            if (entry == "list") {
                success = bool(parent.executeForList(*user_context).wait());
            } else if (entry == "rows") {
                success = bool(parent.executeForRows(*user_context).wait());
            } else if (entry == "count") {
                success = bool(parent.executeForCount(*user_context).wait());
            } else if (entry == "exists") {
                success = bool(parent.executeForExists(*user_context).wait());
            } else if (entry == "first") {
                success = bool(parent.executeForFirst(*user_context).wait());
            } else if (entry == "one") {
                success = bool(parent.executeForOne(*user_context).wait());
            } else {
                success = bool(parent.executeForStream(*user_context).wait());
            }
            String id("executed_", memory);
            id += entry;
            record(values, id, source, success ? "ok" : "error");
        }
        {
            auto source = Query<Enrollment>(*user_context).aggregateCount("rows");
            auto parent = source
                              .rollUpTo("school",
                                        "school_id",
                                        Query<School>(*user_context).unlimited(),
                                        "roll_up_to_school")
                              .comment("   ")
                              .purpose("Reject an invalid comment before publication");
            record(values, "invalid_comment_before", source, "not_polled");
            String outcome(memory);
            try {
                (void)parent.executeForRows(*user_context).wait();
                throw std::runtime_error("A missing comment must fail before publication");
            } catch (const std::invalid_argument& error) {
                outcome = "panic:";
                outcome += error.what();
            }
            record(values, "invalid_comment_after", source, outcome);
        }
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
