#include <teaql/runtime/context.hpp>
#include <teaql/core/request_debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "fixture_value.hpp"
#include <iostream>

using namespace teaql;

static Expr membership(Memory memory,
                       const QueryRequestScope& scope,
                       std::optional<std::string_view> relation,
                       bool nested) {
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "Kind");
    descriptor.property("id", DataType::U64).id();
    SelectQuery query(std::allocator_arg, Allocator(memory), "Kind");
    query.with_request_scope(scope).filter(Expr::eq(memory, "name", "eligible"));
    if (nested) {
        query.and_filter(membership(memory, scope, "kind", false));
    }
    return relation ? request::rollup_navigation_membership(
                          memory, *relation, "kind_id", descriptor, query)
                    : Expr::in_subquery(memory, "kind_id", descriptor, query, "id");
}

static Expr expression(Memory memory, const Json& input, const QueryRequestScope& scope) {
    auto kind = text(field(input, "kind"));
    if (kind == "navigation") {
        return membership(memory, scope, text(field(input, "relation")), false);
    }
    if (kind == "business" || kind == "nested_business") {
        return membership(memory, scope, {}, kind == "nested_business");
    }
    if (kind == "scalar") {
        return Expr::value(memory, std::int64_t{1});
    }
    if (kind == "column") {
        return Expr::column(memory, "id");
    }
    Expr::Kind tag;
    if (kind == "and") {
        tag = Expr::Kind::And;
    } else if (kind == "or") {
        tag = Expr::Kind::Or;
    } else if (kind == "not") {
        tag = Expr::Kind::Not;
    } else if (kind == "is_null") {
        tag = Expr::Kind::IsNull;
    } else if (kind == "is_not_null") {
        tag = Expr::Kind::IsNotNull;
    } else if (kind == "function") {
        tag = Expr::Kind::Function;
    } else if (kind == "binary") {
        tag = Expr::Kind::Binary;
    } else if (kind == "between") {
        tag = Expr::Kind::Between;
    } else {
        throw std::invalid_argument("Invalid navigation expression fixture");
    }
    Expr result(memory, tag);
    if (tag == Expr::Kind::Function) {
        auto function = text(field(input, "function"));
        result.function_kind = function == "Identity"        ? ExprFunction::Identity
                               : function == "CountDistinct" ? ExprFunction::CountDistinct
                                                             : ExprFunction::Soundex;
    }
    if (tag == Expr::Kind::Binary) {
        constexpr std::string_view names[]{"Eq",
                                           "Ne",
                                           "Gt",
                                           "Gte",
                                           "Lt",
                                           "Lte",
                                           "Like",
                                           "NotLike",
                                           "In",
                                           "NotIn",
                                           "InLarge",
                                           "NotInLarge"};
        auto operation = text(field(input, "op"));
        auto found = std::find(std::begin(names), std::end(names), operation);
        if (found == std::end(names)) {
            throw std::invalid_argument("Invalid navigation operator fixture");
        }
        result.op = BinaryOp(found - std::begin(names));
    }
    for (const auto& part : std::get<Json::Array>(field(input, "args").data)) {
        result.args.emplace_back(expression(memory, part, scope));
    }
    return result;
}

static Json observe(UserContext& user_context, const Json& input) {
    auto memory = user_context.memory_resource();
    auto intent = QueryIntent::create(memory, "Load schools", "Render dashboard").value();
    auto scope = QueryRequestScope::root(memory, "School", intent);
    SelectQuery query(std::allocator_arg, Allocator(memory), "School");
    query.with_request_scope(scope);
    if (!std::holds_alternative<std::monostate>(field(input, "tree").data)) {
        auto expr = expression(memory, field(input, "tree"), scope);
        auto depth = std::get<std::uint64_t>(field(input, "wrap_not").data);
        for (std::uint64_t index = 0; index < depth; ++index) {
            expr = Expr::negate(expr);
        }
        auto position = text(field(input, "position"));
        if (position == "filter") {
            query.filter(expr);
        } else if (position == "having") {
            query.having(expr);
        } else if (position == "projection") {
            query.project_expr("selection", expr);
        } else if (position == "order") {
            query.order_expr_asc(expr);
        } else {
            SelectQuery child(std::allocator_arg, Allocator(memory), "Kind");
            child.filter(expr);
            if (position == "relation") {
                query.relation_query("kind", child);
            } else if (position == "group") {
                query.object_group_by("kind", "kind_id", child);
            } else {
                throw std::invalid_argument("Invalid navigation position fixture");
            }
        }
    }
    auto count = std::get<std::uint64_t>(field(input, "graph_queries").data);
    if (count > 1) {
        SelectQuery child(std::allocator_arg, Allocator(memory), "Graph");
        for (std::uint64_t index = 2; index < count; ++index) {
            SelectQuery parent(std::allocator_arg, Allocator(memory), "Graph");
            parent.object_group_by("parent", "parent_id", child);
            child = std::move(parent);
        }
        query.object_group_by("graph", "graph_id", child);
    }
    auto before = debug_string(memory, query);
    auto copied = query.clone(memory);
    Json steps(memory);
    steps.data.emplace<Json::Array>(memory);
    for (unsigned index = 0; index < 2; ++index) {
        auto result = request::clear_rollup_navigation(
            query, text(field(input, "relation")), text(field(input, "identity")));
        auto step = detail::model_json(memory);
        detail::model_put(step, "error", result ? Json(memory) : Json(memory, result.error()));
        detail::model_put(step, "debug", debug_string(memory, query));
        detail::model_put(step, "pretty", debug_string(memory, query, {.pretty = true}));
        String filter(memory);
        DebugWriter writer(filter, {});
        request::debug_detail::range_debug_element(writer, query.predicate);
        detail::model_put(step, "filter", filter);
        std::get<Json::Array>(steps.data).emplace_back(std::move(step));
    }
    auto output = detail::model_json(memory);
    detail::model_put(output, "id", field(input, "id"));
    detail::model_put(output, "before", before);
    detail::model_put(output, "copy_after", debug_string(memory, copied));
    detail::model_put(output, "steps", std::move(steps));
    return output;
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    std::string line;
    while (std::getline(std::cin, line)) {
        auto user_context = global.make_user_context();
        auto input = Json::parse(user_context->memory_resource(), line);
        if (!input) {
            return 2;
        }
        std::cout << observe(*user_context, input.value()).dump(user_context->memory_resource())
                  << '\n';
    }
}
