#include <cpp_native_metadata.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/core/debug.hpp>
#include <teaql/runtime/error_debug.hpp>
#endif
#include <iostream>
#include <sqlite3.h>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

const Json* field(const Json& json, std::string_view name) {
    const auto& fields = std::get<Json::Object>(json.data);
    const auto found = fields.find(name);
    return found == fields.end() ? nullptr : &found->second;
}

template <class Request>
void observe(UserContext& user_context,
             Json::Array& observations,
             std::string_view id,
             Request request) {
    auto memory = user_context.memory_resource();
    const auto& result = request.orderByIdAsc()
                             .comment("Read generated readonly inheritance views")
                             .purpose("Qualify model, subtype and projection boundaries")
                             .executeForList(user_context)
                             .wait();
    Json error(memory);
    if (!result) {
        using Failure = DataServiceError<typename cpp_native_metadata::DataServiceExecutor::Error>;
        if (result.error().kind() != Failure::Kind::Runtime) {
            throw std::runtime_error(
                "The generated view probe requires the original runtime error boundary");
        }
        error = Json(memory, debug_string(memory, result.error().runtime_error()));
    }
    Json::Array values(memory);
    if (result) {
        for (const auto& entity : result.value().data) {
            using Model = std::remove_cvref_t<decltype(entity)>;
            Model presentation(std::allocator_arg, Allocator(memory), entity);
            auto json = std::move(presentation).into_json(memory);
            Json::Object row(memory);
            row.emplace("id", Json(memory, entity.id()));
            row.emplace("static_type", Json(memory, Model::ENTITY_NAME));
            row.emplace("runtime_type", Json(memory, entity.runtimeType()));
            row.emplace("type_property", Json(memory, entity.hasDynamicProperty("_type_")));
            Model carrier(std::allocator_arg, Allocator(memory), entity);
            row.emplace("mutation_has_type",
                        Json(memory, std::move(carrier).into_values().contains_key("_type_")));
            row.emplace("name_present", Json(memory, field(json, "name") != nullptr));
            for (auto [name, source] : {std::pair{"name", "name"},
                                        {"json_type", "_type_"},
                                        {"type_group", "_type_group_"}}) {
                const auto* value = field(json, source);
                row.emplace(name, value ? detail::clone_in(memory, *value) : Json(memory));
            }
            values.emplace_back(Json(memory, std::move(row)));
        }
    }
    Json::Array statements(memory);
    for (const auto& entry : user_context.sql_logs()) {
        statements.emplace_back(Json(memory, entry.sql));
    }
    Json::Object observation(memory);
    observation.emplace("id", Json(memory, id));
    observation.emplace("rows", result ? Json(memory, std::move(values)) : Json(memory));
    observation.emplace("error", std::move(error));
    observation.emplace("sql", Json(memory, std::move(statements)));
    observations.emplace_back(Json(memory, std::move(observation)));
    user_context.clear_sql_logs();
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    {
        auto executor = setup(*user_context);
        auto* database = user_context->get(executor).transport.connection().native_handle();
        if (sqlite3_exec(
                database,
                "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
                "VALUES(11,1,'base',1,NULL,NULL,NULL,1),"
                "(21,1,'academy',2,NULL,NULL,NULL,1),(22,1,'research',3,NULL,NULL,NULL,1);"
                "INSERT INTO academy_data(id,campus_code) VALUES(21,'lab'),(22,'lab');"
                "INSERT INTO research_academy_data(id,budget) VALUES(22,'12.50');",
                nullptr,
                nullptr,
                nullptr) != SQLITE_OK) {
            throw std::runtime_error("Seed the actual generated SQLite inheritance family");
        }
        user_context->clear_sql_logs();
        auto Q = user_context->queries<query_factory>();
        auto memory = user_context->memory_resource();
        Json::Array observations(memory);
        observe(*user_context, observations, "root_full", Q.schools());
        observe(*user_context, observations, "root_minimal", Q.schoolsMinimal().selectName());
        observe(*user_context, observations, "root_id_only", Q.schoolsMinimal());
        observe(*user_context, observations, "root_children", Q.schoolsWithChildren());
        observe(*user_context,
                observations,
                "root_type_group",
                Q.schoolsMinimal().selectName().withTypeGroup());
        observe(*user_context, observations, "child_full", Q.academies());
        observe(*user_context, observations, "child_children", Q.academiesWithChildren());
        observe(*user_context, observations, "deep_full", Q.researchAcademies());
        std::cout << Json(memory, std::move(observations)).dump(memory) << '\n';
    }
}
