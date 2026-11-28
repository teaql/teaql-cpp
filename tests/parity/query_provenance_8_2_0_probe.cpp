#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/query_keys.hpp>
#include <teaql/core/detail/query_provenance.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/request_debug.hpp>
#include "fixture_value.hpp"
#include <array>
#include <iostream>
#include <limits>

using namespace teaql;

static SelectQuery navigate(Memory memory, const SelectQuery& query) {
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "School");
    descriptor.property("id", DataType::U64).id();
    auto membership = Expr::in_subquery(memory, "kind_id", descriptor, query, "id");
    detail::QueryProvenanceAccess::mark_navigation_origin(membership.subquery_data->query, "kind");
    return std::move(membership.subquery_data->query);
}

static Json evaluate(UserContext& user_context, const Json& input) {
    auto r = user_context.memory_resource();
    auto root = QueryRequestScope::root(
        r, "School", QueryIntent::create(r, "Load schools", "Render dashboard").value());
    auto child = root.derive_child("Kind", "Local child").value();
    auto sibling = root.derive_child("Kind", "Local child").value();
    auto scope_name = text(field(input, "scope"));
    const QueryRequestScope* scope = nullptr;
    if (scope_name == "root") {
        scope = &root;
    } else if (scope_name == "child") {
        scope = &child;
    } else if (scope_name == "sibling") {
        scope = &sibling;
    } else if (scope_name != "none") {
        throw std::invalid_argument("Invalid query scope fixture");
    }
    auto flag = [&](std::string_view name) {
        return std::get<bool>(field(input, name).data);
    };
    SelectQuery query(std::allocator_arg, Allocator(r), "School");
    query.limit(7).offset(std::get<std::uint64_t>(field(input, "offset").data));
    if (scope) {
        query.with_request_scope(*scope);
    }
    if (flag("navigation")) {
        query = navigate(r, query);
    }
    auto shape = text(field(input, "shape"));
    if (shape == "expression") {
        auto predicate = Expr::eq(r, "name", "Café 学校\n\"");
        Value::List values(r);
        values.emplace_back(std::numeric_limits<std::uint64_t>::max());
        values.emplace_back(std::numeric_limits<std::int64_t>::min());
        values.emplace_back(std::uint64_t{0});
        values.emplace_back(std::uint64_t{0});
        auto membership =
            Expr::binary(Expr::column(r, "id"), BinaryOp::In, Expr::value(r, std::move(values)));
        auto inner = Expr::all_of(r, std::array{predicate.clone(r), std::move(membership)});
        query.filter(Expr::all_of(r, std::array{predicate.clone(r), std::move(inner)}));
        query.project_expr("identity", Expr::identity(Expr::column(r, "name")));
        query.project_expr("unique", Expr::count_distinct(Expr::column(r, "id")));
        query.count_distinct("name", "unique_names");
        query.having(Expr::gt(r, "unique", std::int64_t{0})).order_expr_desc(Expr::column(r, "id"));
    } else if (shape == "nested" || shape == "facets") {
        SelectQuery nested(std::allocator_arg, Allocator(r), "Kind");
        nested.with_request_scope(root)
            .comment("Nested note")
            .stream(3)
            .enable_aggregation_cache_for(91);
        nested = navigate(r, nested);
        if (shape == "nested") {
            EntityDescriptor descriptor(std::allocator_arg, Allocator(r), "Kind");
            descriptor.property("id", DataType::U64).id();
            query.filter(Expr::in_subquery(r, "kind_id", descriptor, nested, "id"));
            query.relation_query("kind", nested)
                .object_group_by("kind", "kind_id", nested)
                .child_enhancement(nested);
        } else {
            query.facets.emplace_back("names", "kind", nested, true);
            auto operation = QueryOperation::create(r, QueryOperationKind::Facet, "selectNames");
            operation.with_alias("private alias");
            query.facets.back().with_operation(operation);
            query.relation_aggregates.emplace_back("kind", "metric", nested, true);
        }
    } else if (shape == "dynamic_all" || shape == "dynamic_fields") {
        const std::array definitions{DynamicPropertyDefinitions::Field{"_a", DataType::Json},
                                     DynamicPropertyDefinitions::Field{"_z", DataType::Binary}};
        auto schema = DynamicPropertyDefinitions::from_fields(r, definitions).value();
        query.with_dynamic_property_definitions(schema);
        if (shape == "dynamic_all") {
            query.select_dynamic_fields(DynamicFieldSelection::all(r));
        } else {
            const std::array fields{DynamicFieldSelection::Field{"score", DataType::I64},
                                    DynamicFieldSelection::Field{"color", DataType::Text}};
            query.select_dynamic_fields(DynamicFieldSelection::fields(r, fields).value());
        }
    } else if (shape != "plain") {
        throw std::invalid_argument("Invalid query shape fixture");
    }
    auto before = debug_string(r, query);
    auto copied = query.clone(r);
    auto same_scope = scope && copied.request_scope() && *scope == *copied.request_scope();
    auto unrelated = root.derive_child("Kind", "Local child").value();
    auto sibling_same_scope = query.request_scope() && *query.request_scope() == unrelated;
    if (flag("clear")) {
        query.clear_request_scope();
    }
    std::optional<std::string_view> user_identifier;
    if (!std::holds_alternative<std::monostate>(field(input, "user").data)) {
        user_identifier = text(field(input, "user"));
    }
    std::optional<detail::PaginationKeyRoot> active_root;
    const auto& root_input = field(input, "root");
    if (!std::holds_alternative<std::monostate>(root_input.data)) {
        active_root = {text(field(root_input, "entity_type")),
                       std::get<std::uint64_t>(field(root_input, "id").data)};
    }
    auto namespace_name = text(field(input, "namespace"));
    auto result = detail::model_json(r);
    detail::model_put(result, "id", field(input, "id"));
    detail::model_put(result, "debug", debug_string(r, query));
    detail::model_put(result, "pretty", debug_string(r, query, {.pretty = true}));
    detail::model_put(
        result, "hex", debug_string(r, query, {.pretty = true, .numbers = DebugNumbers::LowerHex}));
    detail::model_put(
        result, "canonical", debug_string(r, detail::canonical_aggregation_query(r, query)));
    detail::model_put(
        result, "aggregation", detail::aggregation_cache_key(r, "cache", namespace_name, query));
    detail::model_put(result,
                      "continuous",
                      detail::continuous_page_query_key(r, query, namespace_name, user_identifier));
    detail::model_put(
        result,
        "id_set",
        detail::id_set_query_key(r, query, namespace_name, user_identifier, active_root));
    detail::model_put(result, "before_clear", before);
    detail::model_put(result, "copy_before_clear", debug_string(r, copied));
    detail::model_put(result, "same_scope", same_scope);
    detail::model_put(result, "sibling_same_scope", sibling_same_scope);
    return result;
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
        std::cout << evaluate(*user_context, input.value()).dump(user_context->memory_resource())
                  << '\n';
    }
}
