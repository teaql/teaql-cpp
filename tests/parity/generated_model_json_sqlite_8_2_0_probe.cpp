#include <cpp_native_metadata.hpp>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
using namespace cpp_native_metadata;

namespace {
template <Entity T>
Json encoded(UserContext& user_context, const T& entity) {
    auto r = user_context.memory_resource();
    auto out = detail::model_json(r);
    auto value = user_context.encode_entity_json(entity, generatedJsonFieldNamingProfile());
    Json json(r);
    if (value) {
        auto parsed = Json::parse(r, value.value());
        if (!parsed) {
            throw std::runtime_error("The strict model codec must emit valid JSON");
        }
        json = std::move(*parsed);
    }
    detail::model_put(out, "ok", bool(value));
    detail::model_put(out, "text", value ? Json(r, value.value()) : Json(r));
    detail::model_put(out, "value", json);
    detail::model_put(out, "wire", value ? Json(r) : value.error().to_wire(r));
    detail::model_put(out, "human", value ? Json(r) : Json(r, value.error().to_string(r)));
    return out;
}

template <class T, class F>
Json observed(Memory r, const ExpressionEvaluation<T>& result, F&& encode) {
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", result.isOk());
    detail::model_put(
        out, "value", result.isOk() && result.value() ? encode(*result.value()) : Json(r));
    detail::model_put(out, "wire", result.isErr() ? result.error().to_wire(r).to_json(r) : Json(r));
    detail::model_put(
        out, "human", result.isErr() ? Json(r, result.error().to_string(r)) : Json(r));
    return out;
}

void statements(UserContext& user_context, Json& out, std::size_t before) {
    auto r = user_context.memory_resource();
    detail::model_put(out, "readStatements", user_context.sql_logs().size() - before);
    Json::Array sql(r);
    for (const auto& entry : user_context.sql_logs()) {
        sql.emplace_back(entry.sql);
    }
    detail::model_put(out, "sql", sql);
    user_context.clear_sql_logs();
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto executor = setup(*user_context);
    auto* database = user_context->get(executor).transport.connection().native_handle();
    if (sqlite3_exec(
            database,
            "UPDATE platform_data SET name='E platform' WHERE id=1;"
            "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version)"
            "VALUES(11,1,'E school',7,NULL,NULL,NULL,1);",
            nullptr,
            nullptr,
            nullptr) != SQLITE_OK) {
        throw std::runtime_error("Prepare generated SQLite E fixture");
    }
    user_context->clear_sql_logs();
    auto Q = user_context->queries<query_factory>();
    Json::Array observations(r);
    for (bool full : {false, true}) {
        const auto& result =
            full ? Q.schools()
                       .selectPlatformWith(Q.platformsMinimal().selectName())
                       .comment("Read a School with its selected Platform")
                       .purpose("Verify generated E reads loaded relationships and NULL")
                       .executeForOne(*user_context)
                       .wait()
                 : Q.schoolsMinimal()
                       .comment("Read identity-only School")
                       .purpose("Verify omitted fields remain NotLoaded")
                       .executeForOne(*user_context)
                       .wait();
        if (!result || !result.value()) {
            throw std::runtime_error("The actual generated School query must return its fixture");
        }
        const auto& school = *result.value();
        auto before = user_context->sql_logs().size();
        auto rank = E::school(school).getRank().tryEval();
        auto platform = E::school(school).getPlatform().getName().tryEval();
        auto advisor = E::school(school).getAdvisor().tryEval();
        auto out = detail::model_json(r);
        detail::model_put(out, "id", full ? "school/enhanced" : "school/minimal");
        detail::model_put(out, "rank", observed(r, rank, [r](std::int64_t v) {
                              return Json(r, v);
                          }));
        detail::model_put(out, "platform", observed(r, platform, [r](const String& v) {
                              return Json(r, v);
                          }));
        detail::model_put(
            out, "advisor", observed(r, advisor, [r](const EntityBorrow<Specialist>& v) {
                return Json(r, v.get().id());
            }));
        detail::model_put(out, "json", encoded(*user_context, school));
        statements(*user_context, out, before);
        observations.emplace_back(std::move(out));
    }
    const auto& result = Q.platformsMinimal()
                             .selectSchoolListWith(Q.schoolsMinimal().selectRank())
                             .comment("Read Platform with selected School ranks")
                             .purpose("Verify E list traversal preserves child load state")
                             .executeForOne(*user_context)
                             .wait();
    if (!result || !result.value()) {
        throw std::runtime_error("The actual generated Platform query must return its fixture");
    }
    const auto& platform = *result.value();
    auto before = user_context->sql_logs().size();
    auto size = E::platform(platform).getSchoolList().size().tryEval();
    auto rank = E::platform(platform).getSchoolList().first().getRank().tryEval();
    auto name = E::platform(platform).getSchoolList().first().getName().tryEval();
    auto out = detail::model_json(r);
    detail::model_put(out, "id", "platform/list");
    detail::model_put(out, "size", observed(r, size, [r](std::size_t v) {
                          return Json(r, v);
                      }));
    detail::model_put(out, "rank", observed(r, rank, [r](std::int64_t v) {
                          return Json(r, v);
                      }));
    detail::model_put(out, "name", observed(r, name, [r](const String& v) {
                          return Json(r, v);
                      }));
    detail::model_put(out, "json", encoded(*user_context, platform));
    statements(*user_context, out, before);
    observations.emplace_back(std::move(out));
    std::cout << Json(r, observations).dump(r) << '\n';
}
