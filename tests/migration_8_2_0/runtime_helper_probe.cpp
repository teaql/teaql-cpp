#include "../parity/fixture_value.hpp"
#include <teaql/runtime/generated_support.hpp>
#include <teaql/runtime/registry.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/query_debug.hpp>
#include <iostream>

namespace {
std::string_view option(const Json& input, std::string_view key, std::string_view fallback = {}) {
    const auto* value = optional(input, key);
    return value ? text(*value) : fallback;
}

bool flag(const Json& input, std::string_view key, bool fallback = false) {
    const auto* value = optional(input, key);
    return value ? std::get<bool>(value->data) : fallback;
}

unsigned depth(const Json& input) {
    const auto* value = optional(input, "nested");
    if (!value) {
        return 0;
    }
    if (auto* integer = std::get_if<std::uint64_t>(&value->data)) {
        return unsigned(*integer);
    }
    if (auto* integer = std::get_if<std::int64_t>(&value->data); integer && *integer >= 0) {
        return unsigned(*integer);
    }
    throw std::invalid_argument("Nonnegative facet depth required");
}

SelectQuery query(Memory memory, std::string_view name) {
    return SelectQuery(std::allocator_arg, Allocator(memory), name);
}

Json nullable(Memory memory, const std::optional<String>& value) {
    return value ? Json(memory, *value) : Json(memory);
}

Json operation(Memory memory, const QueryOperation* source) {
    if (!source) {
        return Json(memory);
    }
    auto result = detail::model_json(memory);
    detail::model_put(result, "kind", debug_string(memory, source->kind()));
    for (const auto& [name, value] : {std::pair{"method", source->method()},
                                      {"alias", source->alias()},
                                      {"relation", source->relation()}}) {
        detail::model_put(result, name, value ? Json(memory, *value) : Json(memory));
    }
    detail::model_put(result, "comment", source->comment());
    return result;
}

Json scope(Memory memory, const QueryRequestScope* source) {
    if (!source) {
        return Json(memory);
    }
    Json::Array values(memory);
    for (const auto* current = source; current; current = current->parent_request()) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "name", current->request_name());
        detail::model_put(value, "comment", current->comment());
        detail::model_put(value, "purpose", current->purpose());
        detail::model_put(value, "operation", operation(memory, current->operation()));
        values.emplace_back(std::move(value));
    }
    return Json(memory, values);
}

Json shape(Memory, const SelectQuery&, unsigned = 0);

Json expression(Memory memory, const Expr& source, unsigned level) {
    if (level > 64) {
        throw std::invalid_argument("Observer expression depth exceeds its fixture bound");
    }
    auto result = detail::model_json(memory);
    constexpr std::string_view kinds[]{"Column",
                                       "Value",
                                       "LikePattern",
                                       "Function",
                                       "Binary",
                                       "SubQuery",
                                       "Between",
                                       "IsNull",
                                       "IsNotNull",
                                       "And",
                                       "Or",
                                       "Not"};
    detail::model_put(result, "kind", kinds[unsigned(source.kind)]);
    if (source.kind == Expr::Kind::Column) {
        detail::model_put(result, "name", source.name);
    }
    if (source.kind == Expr::Kind::Value) {
        detail::model_put(result, "value", source.literal.to_json_value(memory));
    }
    if (source.kind == Expr::Kind::Binary || source.kind == Expr::Kind::SubQuery) {
        detail::model_put(result, "op", debug_string(memory, source.op));
    }
    if (source.kind == Expr::Kind::Function) {
        detail::model_put(result, "function", debug_string(memory, source.function_kind));
    }
    Json::Array args(memory);
    for (const auto& argument : source.args) {
        args.emplace_back(expression(memory, argument, level + 1));
    }
    detail::model_put(result, "args", args);
    if (source.subquery_data) {
        detail::model_put(result, "entity", source.subquery_data->entity.read().name);
        detail::model_put(result, "query", shape(memory, source.subquery_data->query, level + 1));
    }
    return result;
}

Json shape(Memory memory, const SelectQuery& source, unsigned level) {
    if (level > 64) {
        throw std::invalid_argument("Observer query depth exceeds its fixture bound");
    }
    auto result = detail::model_json(memory);
    detail::model_put(result, "entity", source.entity);
    detail::model_put(result, "comment", nullable(memory, source.comment_text));
    detail::model_put(result, "purpose", nullable(memory, source.purpose_text));
    detail::model_put(result, "scope", scope(memory, source.request_scope()));
    auto strings = [&](const auto& source) {
        Json::Array values(memory);
        for (const auto& value : source) {
            values.emplace_back(value);
        }
        return Json(memory, values);
    };
    detail::model_put(result, "projection", strings(source.projection));
    detail::model_put(result, "groups", strings(source.group_by_fields));
    detail::model_put(result, "partition", nullable(memory, source.partition_field));
    detail::model_put(result,
                      "filter",
                      source.predicate ? expression(memory, *source.predicate, level + 1)
                                       : Json(memory));
    detail::model_put(result,
                      "having",
                      source.having_predicate
                          ? expression(memory, *source.having_predicate, level + 1)
                          : Json(memory));
    detail::model_put(result,
                      "slice",
                      source.slice ? [&] {
                          auto slice = detail::model_json(memory);
                          detail::model_put(slice, "offset", source.slice->offset);
                          detail::model_put(slice,
                                            "limit",
                                            source.slice->limit ? Json(memory, *source.slice->limit)
                                                                : Json(memory));
                          return slice;
                      }()
                                   : Json(memory));
    Json::Array aggregates(memory), orders(memory), projections(memory), relations(memory),
        groups(memory), analyses(memory), traces(memory);
    for (const auto& aggregate : source.aggregates) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "function", debug_string(memory, aggregate.function));
        detail::model_put(value, "field", aggregate.field);
        detail::model_put(value, "alias", aggregate.alias);
        aggregates.emplace_back(std::move(value));
    }
    for (const auto& order : source.order_by) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "field", order.field);
        detail::model_put(value, "direction", debug_string(memory, order.direction));
        detail::model_put(
            value, "expr", order.expr ? expression(memory, *order.expr, level + 1) : Json(memory));
        orders.emplace_back(std::move(value));
    }
    for (const auto& projection : source.expr_projection) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "alias", projection.alias);
        detail::model_put(value, "expr", expression(memory, projection.expr, level + 1));
        projections.emplace_back(std::move(value));
    }
    for (const auto& relation : source.relations) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "name", relation.name);
        detail::model_put(value,
                          "operation",
                          operation(memory, relation.operation ? &*relation.operation : nullptr));
        detail::model_put(value,
                          "query",
                          relation.query ? shape(memory, *relation.query, level + 1)
                                         : Json(memory));
        relations.emplace_back(std::move(value));
    }
    for (const auto& group : source.object_group_bys) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "name", group.property_name);
        detail::model_put(value, "storage", group.storage_field);
        detail::model_put(
            value, "operation", operation(memory, group.operation ? &*group.operation : nullptr));
        detail::model_put(value, "query", shape(memory, group.query, level + 1));
        groups.emplace_back(std::move(value));
    }
    for (const auto& aggregate : source.relation_aggregates) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "relation", aggregate.relation_name);
        detail::model_put(value, "alias", aggregate.alias);
        detail::model_put(value, "single", aggregate.single_result);
        detail::model_put(value,
                          "operation",
                          operation(memory, aggregate.operation ? &*aggregate.operation : nullptr));
        detail::model_put(value, "query", shape(memory, aggregate.query, level + 1));
        analyses.emplace_back(std::move(value));
    }
    for (const auto& node : source.trace_chain) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "kind", debug_string(memory, node.kind));
        detail::model_put(value, "name", node.entity_type);
        detail::model_put(value, "comment", node.comment);
        traces.emplace_back(std::move(value));
    }
    detail::model_put(result, "aggregates", aggregates);
    detail::model_put(result, "orders", orders);
    detail::model_put(result, "expressions", projections);
    detail::model_put(result, "relations", relations);
    detail::model_put(result, "object_groups", groups);
    detail::model_put(result, "relation_aggregates", analyses);
    detail::model_put(result, "traces", traces);
    detail::model_put(result, "facets", source.facets.size());
    detail::model_put(result, "enhancements", source.child_enhancements.size());
    return result;
}

QueryOperation
native(Memory memory, QueryOperationKind kind, const Json& input, std::string_view fallback) {
    auto result = flag(input, "native", true)
                      ? QueryOperation::create(memory, kind, option(input, "method", fallback))
                      : QueryOperation::framework(memory, kind);
    if (const auto* value = optional(input, "operation_alias")) {
        result.with_alias(text(*value));
    }
    return result;
}

request::QuerySelection selection(Memory memory, std::string_view entity, const Json& input) {
    auto source = query(memory, entity);
    source.project("id");
    if (const auto* local = optional(input, "local_comment")) {
        source.comment(text(*local));
    }
    if (flag(input, "child_bound")) {
        auto intent = QueryIntent::create(
            memory, option(input, "local_comment", "Captured template"), "Another invocation");
        if (intent) {
            source.with_request_scope(QueryRequestScope::root(memory, entity, intent.value()));
        }
    }
    request::QuerySelection result(std::allocator_arg, Allocator(memory), source);
    if (const auto* local = optional(input, "selection_comment")) {
        result.query_options.comment.emplace(text(*local), memory);
    }
    return result;
}

void add_facets(request::QuerySelection& selected, const Json& input, unsigned nested) {
    auto memory = selected.memory_resource();
    auto child = selection(memory, selected.query.entity == "Parent" ? "Child" : "Parent", input);
    if (nested) {
        add_facets(child, input, nested - 1);
    }
    auto name = option(input, "alias", "items");
    auto relation = flag(input, "missing_relation")     ? "unknown"
                    : selected.query.entity == "Parent" ? "child"
                                                        : "parents";
    selected.query_options.facets.emplace_back(
        name, relation, child, flag(input, "include_all", true));
    if (flag(input, "native", true)) {
        auto operation = native(memory, QueryOperationKind::Facet, input, "facetBy");
        operation.with_alias(name).with_relation(relation);
        selected.query_options.facets.back().with_operation(operation);
    }
}

struct FacetAdapter final : TeaqlRuntime {
    using allocator_type = Allocator;
    const UserContext& context;
    mutable Json::Array calls;
    bool failure;

    FacetAdapter(std::allocator_arg_t, Allocator a, const UserContext& context, bool failure)
        : context(context), calls(a.resource()), failure(failure) {}

    const UserContext& user_context() const override {
        return context;
    }

    struct Work {
        using allocator_type = Allocator;
        using Output = Result<SmartList<CompactRow>, RuntimeError>;
        Output result;

        static Output make(Memory memory, std::size_t index, bool failure) {
            if (failure) {
                return Output::err(memory, RuntimeError::policy(memory, "FACET_ADAPTER_DENIED"));
            }
            SmartList<CompactRow> rows(std::allocator_arg, Allocator(memory));
            rows.data.emplace_back();
            rows.data.back().insert("id", Value(memory, std::uint64_t(index)));
            rows.total_count = index;
            return Output::ok(memory, std::move(rows));
        }

        Work(std::allocator_arg_t, Allocator a, std::size_t index, bool failure)
            : result(make(a.resource(), index, failure)) {}

        std::optional<Output> poll(WakeSignal&) {
            return std::move(result);
        }

        void finish_and_wait() noexcept {}

        void cancel_and_wait() noexcept {}
    };

    AsyncOperation<Result<SmartList<CompactRow>, RuntimeError>>&
    fetch_facet_smart_list(std::string_view entity,
                           const PurposedSelectQuery& authorized,
                           std::span<const RelationAggregate> aggregates,
                           std::span<const TraceNode> prefix) const override {
        auto memory = context.memory_resource();
        auto captured = authorized.as_query().clone(memory);
        captured.relation_aggregates =
            Vector<RelationAggregate>(aggregates.begin(), aggregates.end(), memory);
        auto call = detail::model_json(memory);
        detail::model_put(call, "entity", entity);
        detail::model_put(call, "query", shape(memory, captured));
        detail::model_put(call, "prefix", prefix.size());
        calls.emplace_back(std::move(call));
        return make_operation<Work::Output, Work>(memory, calls.size(), failure);
    }
};

Json facet_results(Memory memory, const FacetResults& facets) {
    auto result = detail::model_json(memory);
    for (const auto& [name, rows] : facets) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "rows", rows.data.size());
        detail::model_put(
            value, "total", rows.total_count ? Json(memory, *rows.total_count) : Json(memory));
        detail::model_put(value, "facets", facet_results(memory, rows.facets));
        detail::model_put(result, name, value);
    }
    return result;
}

Json observe(UserContext& user_context, const Json& input) {
    auto memory = user_context.memory_resource();
    auto result = detail::model_json(memory);
    auto comment = option(input, "comment", "Load matching parents");
    auto purpose = option(input, "purpose", "Render bounded results");
    auto intent = QueryIntent::create(memory, comment, purpose);
    if (!intent) {
        detail::model_put(result, "error", intent.error().code());
        return result;
    }
    auto source = query(memory, flag(input, "missing_entity") ? "Missing" : "Parent");
    source.comment(comment).project("id").project("name").order_asc("id").page(2, 3);
    source.and_filter(Expr::eq(memory, "status", "ACTIVE"));
    const auto alias = option(input, "alias", "count");
    if (flag(input, "count", true)) {
        if (flag(input, "field_count")) {
            source.count_field("name", alias);
        } else {
            source.count(alias);
        }
    }
    if (flag(input, "other_aggregate")) {
        source.sum("amount", "sum");
    }
    if (flag(input, "group")) {
        source.group_by("status");
    }
    if (flag(input, "having")) {
        source.having(Expr::gt(memory, "count", 1));
    }
    if (flag(input, "partition")) {
        source.partition_by("status");
    }
    if (flag(input, "expression")) {
        source.project_expr("literal", Expr::value(memory, 7));
    }
    auto child = selection(memory, "Child", input);
    if (flag(input, "relations")) {
        source.relation_query("child", child.query);
    }
    if (flag(input, "object_group")) {
        source.object_group_by("child", "child_id", child.query);
    }
    if (flag(input, "enhancements")) {
        source.child_enhancements.emplace_back(child.query);
    }
    request::QueryOptions options(std::allocator_arg, Allocator(memory));
    auto operation = native(memory, QueryOperationKind::NamedCount, input, "countAs");
    operation.with_alias(option(input, "marker_alias", alias));
    if (flag(input, "marker", true)) {
        options.page_count_operation.emplace(std::allocator_arg, Allocator(memory), operation);
    }
    if (flag(input, "root_bound")) {
        source.with_request_scope(QueryRequestScope::root(memory, source.entity, intent.value()));
    }
    const auto action = option(input, "action", "count");
    if (action == "adapters") {
        request::QuerySelection selected(std::allocator_arg, Allocator(memory), source);
        selected.relation_selections.emplace_back("child", child);
        selected.relation_selections.back().with_operation(
            native(memory, QueryOperationKind::RelationSelect, input, "selectChild"));
        selected.query_options.relation_aggregates.emplace_back("child", alias, child, true);
        selected.query_options.relation_aggregates.back().with_operation(
            native(memory, QueryOperationKind::Aggregate, input, "statsFromChild"));
        selected.query_options.object_group_bys.emplace_back("child", "child_id", child);
        selected.query_options.object_group_bys.back().with_operation(
            native(memory, QueryOperationKind::Aggregate, input, "groupByChild"));
        add_facets(selected, input, depth(input));
        detail::model_put(result, "query", shape(memory, std::move(selected).into_query()));
        return result;
    }
    PurposedSelectQuery authorized(std::allocator_arg, Allocator(memory), source, purpose);
    auto before = shape(memory, authorized.as_query());
    if (action == "facets") {
        auto& metadata = user_context.make<InMemoryMetadataStore>();
        EntityDescriptor parent(std::allocator_arg, Allocator(memory), "Parent");
        parent.property("id", DataType::U64).id();
        parent.relation("child", "Child").local("child_id");
        EntityDescriptor target(std::allocator_arg, Allocator(memory), "Child");
        target.property("id", DataType::U64).id();
        target.relation("parents", "Parent").local("id").foreign("child_id").to_many();
        metadata.register_entity(std::move(parent));
        metadata.register_entity(std::move(target));
        user_context.set_metadata(user_context, metadata);
        request::QuerySelection selected(
            std::allocator_arg, Allocator(memory), authorized.as_query());
        add_facets(selected, input, depth(input));
        auto& adapter = user_context.make<FacetAdapter>(user_context, flag(input, "failure"));
        const auto& output =
            execute_facets(adapter, authorized.as_query(), selected.query_options).wait();
        detail::model_put(result, "calls", adapter.calls);
        if (output) {
            detail::model_put(result, "facets", facet_results(memory, output.value()));
        } else {
            std::string_view kind =
                output.error().kind() == RuntimeError::Kind::MissingEntity     ? "MissingEntity"
                : output.error().kind() == RuntimeError::Kind::MissingRelation ? "MissingRelation"
                : output.error().kind() == RuntimeError::Kind::RequestIntent   ? "RequestIntent"
                : output.error().kind() == RuntimeError::Kind::Policy          ? "Policy"
                                                                               : "Graph";
            detail::model_put(result, "error", kind);
        }
        detail::model_put(
            result, "source_unchanged", before == shape(memory, authorized.as_query()));
        return result;
    }
    if (action == "exact") {
        authorized.for_exact_count_with_operation(alias, operation);
        detail::model_put(result, "query", shape(memory, authorized.as_query()));
    } else {
        auto count = authorized.take_requested_list_count(options);
        detail::model_put(result, "query", shape(memory, authorized.as_query()));
        detail::model_put(
            result, "count", count ? shape(memory, count->second.as_query()) : Json(memory));
        detail::model_put(result, "alias", count ? Json(memory, count->first) : Json(memory));
    }
    detail::model_put(result, "template", shape(memory, source));
    return result;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    try {
        for (std::string line; std::getline(std::cin, line);) {
            auto user_context = global.make_user_context();
            auto memory = user_context->memory_resource();
            auto input = Json::parse(memory, line);
            if (!input) {
                throw std::invalid_argument("Invalid helper observer input");
            }
            std::cout << observe(*user_context, *input).dump(memory) << '\n';
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
