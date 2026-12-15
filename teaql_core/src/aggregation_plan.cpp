#include <teaql/core/aggregation_plan.hpp>
#include <teaql/core/detail/measure_expression.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/detail/text.hpp>
#include <algorithm>

namespace teaql {
namespace {
Vector<String> copy_path(Memory memory, std::span<const String> path) {
    Vector<String> result(memory);
    result.reserve(path.size());
    for (const auto& part : path) {
        result.emplace_back(part);
    }
    return result;
}

Vector<String> result_path(Memory memory, std::span<const String> path, std::string_view field) {
    auto result = copy_path(memory, path);
    result.emplace_back(field);
    return result;
}

StatisticalPlanError invalid(Memory memory, std::string_view text) {
    return StatisticalPlanError(std::allocator_arg, Allocator(memory), text);
}

template <class T>
Result<T, StatisticalPlanError> failure(Memory memory, std::string_view text) {
    return Result<T, StatisticalPlanError>::err(memory, invalid(memory, text));
}

String field_message(Memory memory,
                     std::string_view prefix,
                     std::string_view entity,
                     std::string_view field) {
    String message(prefix, memory);
    message.append(entity);
    message.push_back('.');
    message.append(field);
    return message;
}

std::optional<StatisticalPlanError>
append_query(Memory memory, Vector<const SelectQuery*>& queries, const SelectQuery& query) {
    if (queries.size() >= 64) {
        return invalid(memory, "statistical request graph exceeds 64 queries");
    }
    queries.push_back(&query);
    return {};
}

std::optional<StatisticalPlanError> expression_queries(Memory memory,
                                                       const Expr& expression,
                                                       Vector<const SelectQuery*>& queries,
                                                       std::size_t depth) {
    if (depth > 64) {
        return invalid(memory, "statistical request expression exceeds 64 levels");
    }
    switch (expression.kind) {
    case Expr::Kind::SubQuery:
        if (expression.args.size() != 1 || !expression.subquery_data) {
            return invalid(memory, "malformed statistical subquery expression");
        }
        if (auto error = expression_queries(memory, expression.args.front(), queries, depth + 1)) {
            return error;
        }
        return append_query(memory, queries, expression.subquery_data->query);
    case Expr::Kind::Column:
    case Expr::Kind::Value:
    case Expr::Kind::LikePattern:
        return {};
    default:
        for (const auto& arg : expression.args) {
            if (auto error = expression_queries(memory, arg, queries, depth + 1)) {
                return error;
            }
        }
        return {};
    }
}

Result<bool, StatisticalPlanError>
contains_query(Memory memory, const Expr& expression, std::size_t depth) {
    if (depth > 64) {
        return failure<bool>(memory, "statistical request expression exceeds 64 levels");
    }
    if (expression.kind == Expr::Kind::SubQuery) {
        return Result<bool, StatisticalPlanError>::ok(memory, true);
    }
    if (expression.kind == Expr::Kind::Column || expression.kind == Expr::Kind::Value ||
        expression.kind == Expr::Kind::LikePattern) {
        return Result<bool, StatisticalPlanError>::ok(memory, false);
    }
    bool found = false;
    for (const auto& arg : expression.args) {
        auto child = contains_query(memory, arg, depth + 1);
        if (!child) {
            return child;
        }
        found |= child.value();
    }
    return Result<bool, StatisticalPlanError>::ok(memory, found);
}

template <class Visitor>
std::optional<StatisticalPlanError> visit_request_expressions(const SelectQuery& query,
                                                              Visitor&& visitor) {
    if (query.predicate) {
        if (auto error = visitor(*query.predicate)) {
            return error;
        }
    }
    if (query.having_predicate) {
        if (auto error = visitor(*query.having_predicate)) {
            return error;
        }
    }
    for (const auto& projection : query.expr_projection) {
        if (auto error = visitor(projection.expr)) {
            return error;
        }
    }
    for (const auto& order : query.order_by) {
        if (order.expr) {
            if (auto error = visitor(*order.expr)) {
                return error;
            }
        }
    }
    return {};
}

using GroupSource = std::pair<std::string_view, DataType>;

Result<GroupSource, StatisticalPlanError> bind_grouping(Memory memory,
                                                        const EntityDescriptor& descriptor,
                                                        const Expr& expression,
                                                        std::size_t depth) {
    if (depth > 64) {
        return failure<GroupSource>(memory, "statistical grouping expression exceeds 64 levels");
    }
    if (expression.kind == Expr::Kind::Column) {
        if (const auto* property = descriptor.property_by_name(expression.name)) {
            return Result<GroupSource, StatisticalPlanError>::ok(
                memory, {expression.name, property->data_type});
        }
        return failure<GroupSource>(
            memory,
            field_message(
                memory, "unknown logical grouping field ", descriptor.name, expression.name));
    }
    if (expression.kind == Expr::Kind::Function && expression.args.size() == 1) {
        const auto function = expression.function_kind;
        if (function == ExprFunction::Identity || function == ExprFunction::Soundex ||
            function == ExprFunction::Gbk) {
            auto input = bind_grouping(memory, descriptor, expression.args.front(), depth + 1);
            if (!input || function == ExprFunction::Identity) {
                return input;
            }
            const auto type = input.value().second;
            if (type != DataType::Text && type != DataType::LargeText) {
                return failure<GroupSource>(memory,
                                            function == ExprFunction::Soundex
                                                ? "SOUNDEX grouping requires a text field"
                                                : "GBK grouping requires a text field");
            }
            input.value().second =
                function == ExprFunction::Soundex ? DataType::Text : DataType::Binary;
            return input;
        }
    }
    return failure<GroupSource>(
        memory,
        "unsupported statistical grouping expression; a scalar field transform is required");
}

bool contains(std::span<const String> fields, std::string_view field) {
    return std::ranges::any_of(fields, [&](const auto& existing) {
        return existing == field;
    });
}

bool path_prefix(std::span<const String> prefix, std::span<const String> path) {
    return prefix.size() <= path.size() && std::equal(prefix.begin(), prefix.end(), path.begin());
}

String dotted_path(Memory memory, std::span<const String> path) {
    String result(memory);
    for (const auto& part : path) {
        if (&part != path.data()) {
            result.push_back('.');
        }
        result.append(part);
    }
    return result;
}

String debug_path(Memory memory, std::span<const String> path) {
    String result("[", memory);
    for (const auto& part : path) {
        if (&part != path.data()) {
            result.append(", ");
        }
        // Match Rust Debug's quoted path representation without rendering values.
        result.append(debug_string(memory, std::string_view(part)));
    }
    result.push_back(']');
    return result;
}

std::optional<StatisticalPlanError>
add_layer(StatisticalPlan& plan,
          const SelectQuery& query,
          const std::optional<RollupEdge>& incoming,
          std::span<const String> path,
          FunctionRef<const EntityDescriptor*(std::string_view)> lookup) {
    const auto memory = plan.memory_resource();
    if (plan.layers.size() >= 64) {
        return invalid(memory, "statistical plan exceeds 64 layers");
    }
    const auto* descriptor = lookup(query.entity);
    if (!descriptor) {
        String message("missing statistics metadata for ", memory);
        message.append(query.entity);
        return invalid(memory, message);
    }
    if (!plan.layers.empty() &&
        plan.layers.front().descriptor.data_service != descriptor->data_service) {
        return invalid(memory, "statistical SQL populations must use the same data service");
    }
    const auto* identity = descriptor->id_property();
    if (!identity) {
        String message("statistics layer ", memory);
        message.append(query.entity).append(" has no identity grain");
        return invalid(memory, message);
    }
    const auto owner = plan.layers.size();
    plan.layers.emplace_back(*descriptor, query, incoming, path, identity->name);
    auto field_error = [&](std::string_view field) -> std::optional<StatisticalPlanError> {
        if (!descriptor->property_by_name(field)) {
            return invalid(
                memory,
                field_message(memory, "unknown logical statistics field ", query.entity, field));
        }
        return {};
    };
    auto rolled = [&](std::string_view field) {
        return std::ranges::any_of(query.object_group_bys, [&](const auto& group) {
            return group.storage_field == field;
        });
    };
    for (const auto& field : query.group_by_fields) {
        const NamedExpr* projection = nullptr;
        for (const auto& item : query.expr_projection) {
            if (item.alias == field) {
                if (projection) {
                    String message("ambiguous grouping expression alias: ", memory);
                    message.append(field);
                    return invalid(memory, message);
                }
                projection = &item;
            }
        }
        auto output = result_path(memory, path, field);
        if (projection) {
            std::string_view trimmed = field;
            detail::trim(trimmed);
            if (trimmed.empty() || rolled(field)) {
                return invalid(memory,
                               "grouping expression cannot replace an intermediate roll-up key");
            }
            auto source = bind_grouping(memory, *descriptor, projection->expr, 0);
            if (!source) {
                return std::move(source).error();
            }
            plan.dimensions.emplace_back(
                owner,
                source.value().first,
                output,
                projection->expr.kind == Expr::Kind::Column ? nullptr : &projection->expr,
                source.value().second);
            continue;
        }
        if (auto error = field_error(field)) {
            return error;
        }
        if (!rolled(field)) {
            plan.dimensions.emplace_back(
                owner, field, output, nullptr, descriptor->property_by_name(field)->data_type);
        }
    }
    for (const auto& projection : query.expr_projection) {
        if (contains(query.group_by_fields, projection.alias)) {
            continue;
        }
        auto output = result_path(memory, path, projection.alias);
        auto bound = detail::bind_statistical_measure(
            memory, *descriptor, owner, output, projection.alias, projection.expr);
        if (!bound) {
            return std::move(bound).error();
        }
        if (bound.value()) {
            plan.measures.emplace_back(std::move(*bound.value()));
            continue;
        }
        if (projection.expr.kind != Expr::Kind::Column) {
            return invalid(memory, "statistical expression projection requires further lowering");
        }
        const auto& field = projection.expr.name;
        if (auto error = field_error(field)) {
            return error;
        }
        if (!contains(query.group_by_fields, field) || rolled(field)) {
            String message("statistical alias ", memory);
            message.append(projection.alias).append(" must refer to a final grouping key");
            return invalid(memory, message);
        }
        std::string_view trimmed = projection.alias;
        detail::trim(trimmed);
        if (trimmed.empty()) {
            return invalid(memory, "statistical dimension alias must not be empty");
        }
        if (projection.alias != field) {
            plan.dimensions.emplace_back(
                owner, field, output, nullptr, descriptor->property_by_name(field)->data_type);
        }
    }
    for (const auto& aggregate : query.aggregates) {
        if (aggregate.field == "*" && aggregate.function != AggregateFunction::Count) {
            return invalid(memory, "only COUNT accepts the all-rows operand");
        }
        if (aggregate.field != "*") {
            if (auto error = field_error(aggregate.field)) {
                return error;
            }
        }
        std::string_view trimmed = aggregate.alias;
        detail::trim(trimmed);
        if (trimmed.empty()) {
            return invalid(memory, "statistical measure alias must not be empty");
        }
        auto output = result_path(memory, path, aggregate.alias);
        const auto* property = descriptor->property_by_name(aggregate.field);
        plan.measures.emplace_back(owner,
                                   aggregate,
                                   output,
                                   nullptr,
                                   aggregate.field == "*"
                                       ? std::nullopt
                                       : std::optional<std::string_view>(aggregate.field),
                                   property ? property->data_type : DataType::I64);
    }
    const bool owner_has_measures = std::ranges::any_of(plan.measures, [&](const auto& measure) {
        return measure.owner_layer == owner;
    });
    if (owner != 0 && query.group_by_fields.empty() && query.object_group_bys.empty() &&
        query.aggregates.empty() && !owner_has_measures) {
        auto output = result_path(memory, path, identity->name);
        plan.dimensions.emplace_back(owner, identity->name, output, nullptr, identity->data_type);
        auto add_parent_field = [&](std::string_view field) -> std::optional<StatisticalPlanError> {
            if (auto error = field_error(field)) {
                return error;
            }
            if (field != identity->name) {
                auto field_path = result_path(memory, path, field);
                plan.dimensions.emplace_back(owner,
                                             field,
                                             field_path,
                                             nullptr,
                                             descriptor->property_by_name(field)->data_type);
            }
            return {};
        };
        const auto collect_parent_fields = [&]() -> std::optional<StatisticalPlanError> {
            if (query.projection.empty()) {
                for (const auto& property : descriptor->properties) {
                    if (auto error = add_parent_field(property.name)) {
                        return error;
                    }
                }
                return {};
            }
            for (const auto& field : query.projection) {
                if (auto error = add_parent_field(field)) {
                    return error;
                }
            }
            return {};
        };
        if (auto result = collect_parent_fields()) {
            return result;
        }
    }
    Vector<std::string_view> relation_outputs(memory);
    for (const auto& group : query.object_group_bys) {
        if (std::ranges::find(relation_outputs, std::string_view(group.property_name)) !=
            relation_outputs.end()) {
            return invalid(
                memory,
                field_message(
                    memory, "duplicate roll-up relation ", query.entity, group.property_name));
        }
        relation_outputs.emplace_back(group.property_name);
        const auto* relation = descriptor->relation_by_name(group.property_name);
        if (!relation) {
            return invalid(
                memory,
                field_message(
                    memory, "unknown roll-up relation ", query.entity, group.property_name));
        }
        if (relation->many || relation->target_entity != group.query.entity ||
            relation->local_key != group.storage_field) {
            auto message =
                field_message(memory, "roll-up relation ", query.entity, group.property_name);
            message.append(" must be a matching to-one relation");
            return invalid(memory, message);
        }
        if (auto error = field_error(relation->local_key)) {
            return error;
        }
        const auto* target = lookup(relation->target_entity);
        if (!target) {
            String message("missing statistics metadata for ", memory);
            message.append(relation->target_entity);
            return invalid(memory, message);
        }
        if (!target->id_property() || target->id_property()->name != relation->foreign_key) {
            auto message =
                field_message(memory, "roll-up relation ", query.entity, group.property_name);
            message.append(" must reference target identity");
            return invalid(memory, message);
        }
        auto child_path = result_path(memory, path, group.property_name);
        std::optional<RollupEdge> edge(std::in_place,
                                       std::allocator_arg,
                                       Allocator(memory),
                                       owner,
                                       relation->local_key,
                                       relation->foreign_key);
        if (auto error = add_layer(plan, group.query, edge, child_path, lookup)) {
            return error;
        }
    }
    return {};
}
}

RollupEdge::RollupEdge(std::allocator_arg_t,
                       Allocator a,
                       std::size_t owner,
                       std::string_view source,
                       std::string_view target)
    : source_layer(owner), source_field(source, a.resource()), target_field(target, a.resource()) {}

RollupEdge::RollupEdge(std::allocator_arg_t, Allocator a, const RollupEdge& other)
    : RollupEdge(
          std::allocator_arg, a, other.source_layer, other.source_field, other.target_field) {}

StatisticalLayer::StatisticalLayer(std::allocator_arg_t,
                                   Allocator a,
                                   const EntityDescriptor& descriptor,
                                   const SelectQuery& request,
                                   const std::optional<RollupEdge>& incoming,
                                   std::span<const String> path,
                                   std::string_view identity)
    : descriptor(std::allocator_arg, a, descriptor), request(std::allocator_arg, a, request),
      incoming(detail::clone_in(a.resource(), incoming)),
      output_path(copy_path(a.resource(), path)), identity_field(identity, a.resource()) {}

StatisticalLayer::StatisticalLayer(std::allocator_arg_t, Allocator a, const StatisticalLayer& other)
    : StatisticalLayer(std::allocator_arg,
                       a,
                       other.descriptor,
                       other.request,
                       other.incoming,
                       other.output_path,
                       other.identity_field) {}

DimensionBinding::DimensionBinding(std::allocator_arg_t,
                                   Allocator a,
                                   std::size_t owner,
                                   std::string_view field,
                                   std::span<const String> path,
                                   const Expr* expression,
                                   DataType type)
    : owner_layer(owner), field(field, a.resource()), output_path(copy_path(a.resource(), path)),
      result_type(type) {
    if (expression) {
        this->expression.emplace(std::allocator_arg, a, *expression);
    }
}

DimensionBinding::DimensionBinding(std::allocator_arg_t, Allocator a, const DimensionBinding& other)
    : DimensionBinding(std::allocator_arg,
                       a,
                       other.owner_layer,
                       other.field,
                       other.output_path,
                       other.expression ? &*other.expression : nullptr,
                       other.result_type) {}

MeasureBinding::MeasureBinding(std::allocator_arg_t,
                               Allocator a,
                               std::size_t owner,
                               const Aggregate& aggregate,
                               std::span<const String> path,
                               const Expr* operand,
                               std::optional<std::string_view> input_field,
                               DataType type)
    : owner_layer(owner), aggregate(std::allocator_arg, a, aggregate),
      output_path(copy_path(a.resource(), path)), input_type(type) {
    if (operand) {
        this->operand.emplace(std::allocator_arg, a, *operand);
    }
    if (input_field) {
        this->input_field.emplace(*input_field, a.resource());
    }
}

MeasureBinding::MeasureBinding(std::allocator_arg_t, Allocator a, const MeasureBinding& other)
    : MeasureBinding(std::allocator_arg,
                     a,
                     other.owner_layer,
                     other.aggregate,
                     other.output_path,
                     other.operand ? &*other.operand : nullptr,
                     other.input_field ? std::optional<std::string_view>(*other.input_field)
                                       : std::nullopt,
                     other.input_type) {}

StatisticalPlan::StatisticalPlan(std::allocator_arg_t, Allocator a)
    : layers(a.resource()), dimensions(a.resource()), measures(a.resource()) {}

StatisticalPlan::StatisticalPlan(std::allocator_arg_t, Allocator a, const StatisticalPlan& other)
    : StatisticalPlan(std::allocator_arg, a) {
    for (const auto& layer : other.layers) {
        layers.emplace_back(layer);
    }
    for (const auto& dimension : other.dimensions) {
        dimensions.emplace_back(dimension);
    }
    for (const auto& measure : other.measures) {
        measures.emplace_back(measure);
    }
}

StatisticalPlan StatisticalPlan::clone(Memory destination) const {
    return StatisticalPlan(std::allocator_arg, Allocator(destination), *this);
}

Result<StatisticalPlan, StatisticalPlanError>
StatisticalPlan::build(Memory memory,
                       const SelectQuery& query,
                       FunctionRef<const EntityDescriptor*(std::string_view)> lookup) {
    StatisticalPlan plan(std::allocator_arg, Allocator(memory));
    if (auto error = add_layer(plan, query, {}, {}, lookup)) {
        return Result<StatisticalPlan, StatisticalPlanError>::err(memory, std::move(*error));
    }
    Vector<const Vector<String>*> paths(memory);
    auto append_path = [&](const Vector<String>& path) -> std::optional<StatisticalPlanError> {
        const auto dotted = dotted_path(memory, path);
        for (const auto* existing : paths) {
            if (path_prefix(*existing, path) || path_prefix(path, *existing) ||
                dotted_path(memory, *existing) == dotted) {
                String message("duplicate statistical result path: ", memory);
                message.append(debug_path(memory, path));
                return invalid(memory, message);
            }
        }
        paths.push_back(&path);
        return {};
    };
    for (const auto& dimension : plan.dimensions) {
        if (auto error = append_path(dimension.output_path)) {
            return Result<StatisticalPlan, StatisticalPlanError>::err(memory, std::move(*error));
        }
    }
    for (const auto& measure : plan.measures) {
        if (auto error = append_path(measure.output_path)) {
            return Result<StatisticalPlan, StatisticalPlanError>::err(memory, std::move(*error));
        }
    }
    return Result<StatisticalPlan, StatisticalPlanError>::ok(memory, std::move(plan));
}

Result<Vector<const SelectQuery*>, StatisticalPlanError>
statistical_query_graph(Memory memory, const SelectQuery& query) {
    Vector<const SelectQuery*> queries(memory);
    queries.push_back(&query);
    for (std::size_t index = 0; index < queries.size(); ++index) {
        const auto& current = *queries[index];
        for (const auto& group : current.object_group_bys) {
            if (auto error = append_query(memory, queries, group.query)) {
                return Result<Vector<const SelectQuery*>, StatisticalPlanError>::err(
                    memory, std::move(*error));
            }
        }
        if (auto error = visit_request_expressions(current, [&](const Expr& expression) {
                return expression_queries(memory, expression, queries, 0);
            })) {
            return Result<Vector<const SelectQuery*>, StatisticalPlanError>::err(memory,
                                                                                 std::move(*error));
        }
    }
    return Result<Vector<const SelectQuery*>, StatisticalPlanError>::ok(memory, std::move(queries));
}

Result<bool, StatisticalPlanError> has_nested_statistics(Memory memory, const SelectQuery& query) {
    if (query.object_group_bys.empty()) {
        bool found = false;
        auto error = visit_request_expressions(
            query, [&](const Expr& expression) -> std::optional<StatisticalPlanError> {
                auto result = contains_query(memory, expression, 0);
                if (!result) {
                    return std::move(result).error();
                }
                found |= result.value();
                return {};
            });
        if (error) {
            return Result<bool, StatisticalPlanError>::err(memory, std::move(*error));
        }
        if (!found) {
            return Result<bool, StatisticalPlanError>::ok(memory, false);
        }
    }
    auto graph = statistical_query_graph(memory, query);
    if (!graph) {
        return Result<bool, StatisticalPlanError>::err(memory, std::move(graph).error());
    }
    for (std::size_t index = 1; index < graph.value().size(); ++index) {
        const auto& child = *graph.value()[index];
        if (!child.group_by_fields.empty() || !child.aggregates.empty() ||
            child.has_aggregate_projection() || child.has_layered_statistics()) {
            return Result<bool, StatisticalPlanError>::ok(memory, true);
        }
    }
    return Result<bool, StatisticalPlanError>::ok(memory, false);
}

Result<GroupingExpressionSource, StatisticalPlanError> grouping_expression_source(
    Memory memory, const EntityDescriptor& descriptor, const Expr& expression) {
    auto source = bind_grouping(memory, descriptor, expression, 0);
    if (!source) {
        return Result<GroupingExpressionSource, StatisticalPlanError>::err(
            memory, std::move(source).error());
    }
    return Result<GroupingExpressionSource, StatisticalPlanError>::ok(
        memory,
        GroupingExpressionSource(
            std::allocator_arg, Allocator(memory), source.value().first, source.value().second));
}
}
