#include "../parity/fixture_value.hpp"
#include "../support/statistical_execution_8_2_0_fixture.hpp"
#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/registry.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <iostream>

namespace {
using statistical_fixture::Executor;

struct Policy final : RequestPolicy {
    using allocator_type = Allocator;
    String mode;
    mutable Vector<String> entities, comments;

    Policy(std::allocator_arg_t, Allocator a, std::string_view mode)
        : mode(mode, a.resource()), entities(a.resource()), comments(a.resource()) {}

    RuntimeHookResult
    enforce_select(Memory memory, const UserContext&, SelectQuery& query) const override {
        entities.emplace_back(query.entity);
        comments.emplace_back(query.request_scope() ? query.request_scope()->comment()
                                                    : "<unbound>");
        if (query.entity == "Kind") {
            if (mode == "deny") {
                return RuntimeHookResult::err(memory,
                                              RuntimeError::policy(memory, "AUDIT_KIND_DENIED"));
            }
            if (mode == "restrict") {
                query.and_filter(Expr::eq(memory, "ordinal", 1));
            }
            if (mode == "rewrite") {
                query.entity = "Platform";
            }
        }
        return RuntimeHookResult::ok(memory, {});
    }
};

Json observe(UserContext& user_context, const Json& input) {
    auto memory = user_context.memory_resource();
    statistical_fixture::ExecutionFixture fixture(user_context);
    auto& metadata = user_context.make<InMemoryMetadataStore>();
    for (const auto& descriptor : fixture.descriptors) {
        metadata.register_entity(detail::clone_in(memory, descriptor));
    }
    user_context.set_metadata(user_context, metadata);
    user_context.set_sql_log_options(SqlLogOptions{.select = true, .mutation = false});
    auto mode = text(field(input, "policy"));
    auto& policy = user_context.make<Policy>(mode);
    user_context.set_request_policy(user_context, policy);
    auto child = statistical_fixture::query(memory, "Kind");
    child.comment("Read membership population");
    const bool statistical = std::get<bool>(field(input, "statistical").data);
    if (statistical) {
        child.project_expr("selected", Expr::max_expr(Expr::column(memory, "id")));
    } else {
        child.project("id").and_filter(Expr::eq(memory, "ordinal", 2));
    }
    auto membership = Expr::in_subquery(
        memory, "kind_id", *fixture.lookup("Kind"), child, statistical ? "selected" : "id");
    auto query = statistical_fixture::query(memory, "School");
    query.project("id").order_asc("id");
    auto location = text(field(input, "location"));
    if (location == "filter") {
        query.filter(std::move(membership));
    } else if (location == "projection") {
        query.project_expr("visible", membership);
    } else if (location == "order") {
        query.order_by.clear();
        query.order_by.emplace_back(OrderBy::asc_expr(membership));
        query.order_asc("id");
    } else if (location == "having") {
        query.projection.clear();
        query.order_by.clear();
        query.group_by("kind_id").count("schools").having(membership);
    } else {
        throw std::invalid_argument("Unknown membership audit location");
    }
    query.comment("Audit query");
    PurposedSelectQuery authorized(
        std::allocator_arg, Allocator(memory), query, "Verify population governance");
    auto& service = EntityDataService<Executor>::for_executor(
        user_context, "School", user_context, fixture.sql_executor);
    const auto& output = service.fetch_all(authorized).wait();
    auto result = detail::model_json(memory);
    Json::Array names(memory), comments(memory), rows(memory);
    for (const auto& name : policy.entities) {
        names.emplace_back(name);
    }
    for (const auto& comment : policy.comments) {
        comments.emplace_back(comment);
    }
    detail::model_put(result, "policy_entities", names);
    detail::model_put(result, "policy_comments", comments);
    detail::model_put(result, "statements", user_context.sql_logs().size());
    if (output) {
        for (const auto& row : output.value()) {
            rows.emplace_back(record_to_json_value(memory, row.copy_map(memory)));
        }
        detail::model_put(result, "rows", rows);
        detail::model_put(result, "error", Json(memory));
    } else {
        auto kind = output.error().kind();
        std::string_view category = kind == decltype(kind)::Runtime    ? "Runtime"
                                    : kind == decltype(kind)::Executor ? "Executor"
                                                                       : "Entity";
        detail::model_put(result, "error", category);
        detail::model_put(result, "rows", Json(memory));
        std::cerr << "AUDIT " << location << " " << mode << " " << statistical << ": "
                  << output.error().to_string(memory) << '\n';
    }
    return result;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    try {
        for (std::string line; std::getline(std::cin, line);) {
            auto user_context = global.make_user_context();
            auto input = Json::parse(user_context->memory_resource(), line);
            if (!input) {
                throw std::invalid_argument("Invalid membership input");
            }
            std::cout << observe(*user_context, *input).dump(user_context->memory_resource())
                      << '\n';
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
