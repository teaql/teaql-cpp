#include <teaql/sql/detail/statistical.hpp>
#include <teaql/core/query_debug.hpp>
#include <algorithm>
#include <charconv>

namespace teaql {
namespace {
String cat(Memory memory, std::initializer_list<std::string_view> parts) {
    String result(memory);
    for (auto part : parts) {
        result.append(part);
    }
    return result;
}

String indexed(Memory memory, std::string_view prefix, std::size_t index) {
    String result(prefix, memory);
    char buffer[32];
    auto end = std::to_chars(buffer, buffer + sizeof(buffer), index).ptr;
    result.append(buffer, end);
    return result;
}

String join(Memory memory, std::span<const String> parts, std::string_view separator) {
    String result(memory);
    for (const auto& part : parts) {
        if (&part != parts.data()) {
            result.append(separator);
        }
        result.append(part);
    }
    return result;
}

String path_debug(Memory memory, std::span<const String> path) {
    String result(memory);
    DebugWriter writer(result, {});
    writer.sequence(path, [](auto& out, const auto& part) {
        out.text(part);
    });
    return result;
}

[[noreturn]] void invalid(Memory memory, std::string_view reason) {
    throw SqlCompileError(std::allocator_arg,
                          Allocator(memory),
                          SqlCompileError::Code::InvalidFunctionArguments,
                          reason);
}

bool prefix(std::span<const String> path, std::span<const String> child) {
    return path.size() <= child.size() && std::equal(path.begin(), path.end(), child.begin());
}

Vector<String> path_with(Memory memory, std::span<const String> path, std::string_view alias) {
    Vector<String> result(memory);
    for (const auto& part : path) {
        result.emplace_back(part);
    }
    result.emplace_back(alias);
    return result;
}

String computed_input(Memory memory, const StatisticalPlan& plan, std::size_t index) {
    const auto& dimension = plan.dimensions.at(index);
    const auto& descriptor = plan.layers.at(dimension.owner_layer).descriptor;
    auto result = indexed(memory, "__teaql_group_expr", index);
    while (descriptor.property_by_name(result)) {
        result.push_back('_');
    }
    return result;
}

String measure_input(Memory memory, const StatisticalPlan& plan, std::size_t index) {
    const auto& measure = plan.measures.at(index);
    const auto& descriptor = plan.layers.at(measure.owner_layer).descriptor;
    auto result = indexed(memory, "__teaql_measure_expr", index);
    while (descriptor.property_by_name(result)) {
        result.push_back('_');
    }
    return result;
}

String measure_call(Memory memory,
                    const SqlDialect& dialect,
                    const EntityDescriptor& descriptor,
                    const MeasureBinding& measure,
                    std::string_view operand) {
    if (!measure.operand) {
        return dialect.aggregate_call_sql_for(memory, descriptor, measure.aggregate, operand);
    }
    EntityDescriptor input(std::allocator_arg, Allocator(memory), "__teaql_scalar_operand");
    input.property("value", measure.input_type);
    Aggregate aggregate(std::allocator_arg,
                        Allocator(memory),
                        measure.aggregate.function,
                        "value",
                        measure.aggregate.alias);
    return dialect.aggregate_call_sql_for(memory, input, aggregate, operand);
}

const Expr& identity_operand(const Expr& expression) {
    const auto* result = &expression;
    while (result->kind == Expr::Kind::Function &&
           result->function_kind == ExprFunction::Identity && result->args.size() == 1) {
        result = &result->args.front();
    }
    return *result;
}

Vector<OrderBy> result_orders(Memory memory,
                              const StatisticalPlan& plan,
                              std::size_t owner,
                              const EntityDescriptor& descriptor) {
    const auto& layer = plan.layers.at(owner);
    Vector<OrderBy> result(memory);
    for (const auto& order : layer.request.order_by) {
        auto expression =
            order.expr ? order.expr->clone(memory) : Expr::column(memory, order.field);
        const auto& key = identity_operand(expression);
        const Expr* gbk_key = nullptr;
        if (key.kind == Expr::Kind::Function && key.function_kind == ExprFunction::Gbk) {
            if (key.args.size() != 1) {
                invalid(memory, "GBK expects exactly one argument");
            }
            gbk_key = &identity_operand(key.args.front());
        }
        std::optional<String> matched;
        bool modifier = false;
        auto consider =
            [&](std::size_t binding_owner, std::span<const String> path, const Expr& selected) {
                if (!prefix(layer.output_path, path)) {
                    return;
                }
                auto relative = join(memory, path.subspan(layer.output_path.size()), ".");
                auto column = Expr::column(memory, relative);
                bool direct =
                    key == column || (binding_owner == owner && key == identity_operand(selected));
                bool modified =
                    gbk_key && (*gbk_key == column ||
                                (binding_owner == owner && *gbk_key == identity_operand(selected)));
                if (descriptor.property_by_name(relative) && (direct || modified)) {
                    if (matched) {
                        invalid(memory, "ambiguous statistical order expression");
                    }
                    matched.emplace(std::move(relative));
                    modifier = !direct && modified;
                }
            };
        for (const auto& dimension : plan.dimensions) {
            auto selected = dimension.expression ? dimension.expression->clone(memory)
                                                 : Expr::column(memory, dimension.field);
            consider(dimension.owner_layer, dimension.output_path, selected);
        }
        for (const auto& measure : plan.measures) {
            const auto& request = plan.layers.at(measure.owner_layer).request;
            const NamedExpr* selected = nullptr;
            for (const auto& projection : request.expr_projection) {
                if (projection.alias == measure.aggregate.alias && projection.is_aggregate()) {
                    selected = &projection;
                    break;
                }
            }
            auto expression = selected ? selected->expr.clone(memory)
                                       : detail::aggregate_expression(memory, measure.aggregate);
            consider(measure.owner_layer, measure.output_path, expression);
        }
        if (!matched) {
            invalid(memory, "order expression is not a selected statistical result");
        }
        OrderBy bound(std::allocator_arg, Allocator(memory), order);
        bound.expr.reset();
        if (modifier) {
            bound.expr.emplace(Expr::gbk(Expr::column(memory, *matched)));
        }
        bound.field = *matched;
        result.emplace_back(std::move(bound));
    }
    return result;
}

String match_dimensions(Memory memory,
                        const SqlDialect& dialect,
                        std::span<const String> labels,
                        std::string_view left,
                        std::string_view right) {
    if (labels.empty()) {
        return String("1 = 1", memory);
    }
    Vector<String> parts(memory);
    for (const auto& label : labels) {
        auto a = cat(memory, {dialect.quote_ident(memory, left), ".", label});
        auto b = cat(memory, {dialect.quote_ident(memory, right), ".", label});
        parts.emplace_back(
            cat(memory, {"(", a, " = ", b, " OR (", a, " IS NULL AND ", b, " IS NULL))"}));
    }
    return join(memory, parts, " AND ");
}

struct ParentCells {
    String name;
    Vector<String> labels;
};

ParentCells compile_parent_cells(Memory memory,
                                 const SqlDialect& dialect,
                                 const StatisticalPlan& plan,
                                 std::size_t owner,
                                 Vector<String>& ctes,
                                 SqlBindings& params) {
    const auto& layer = plan.layers.at(owner);
    auto quote = [&](std::string_view name) {
        return dialect.quote_ident(memory, name);
    };
    Vector<std::size_t> dimensions(memory), measures(memory);
    Vector<String> labels(memory);
    for (std::size_t index = 0; index < plan.dimensions.size(); ++index) {
        if (prefix(layer.output_path, plan.dimensions[index].output_path)) {
            dimensions.push_back(index);
            labels.emplace_back(quote(indexed(memory, "__teaql_d", index)));
        }
    }
    for (std::size_t index = 0; index < plan.measures.size(); ++index) {
        if (plan.measures[index].owner_layer == owner) {
            measures.push_back(index);
        }
    }
    const auto dimension_sql = join(memory, labels, ", ");
    String body(memory);
    const auto select_population = [&]() {
        if (measures.empty()) {
            body = dimensions.empty()
                       ? cat(memory, {"SELECT 1 AS ", quote("__teaql_unit")})
                       : cat(memory,
                             {"SELECT DISTINCT ", dimension_sql, " FROM ", quote("__teaql_base")});
            return;
        }
        const auto id = quote(indexed(memory, "__teaql_id", owner));
        const auto grain = quote(indexed(memory, "__teaql_parent_grain", owner));
        Vector<String> fields(memory);
        for (const auto& label : labels) {
            fields.emplace_back(label);
        }
        fields.emplace_back(id);
        for (const auto index : measures) {
            if (!plan.measures[index].all_rows()) {
                fields.emplace_back(quote(indexed(memory, "__teaql_v", index)));
            }
        }
        ctes.emplace_back(cat(memory,
                              {grain,
                               " AS (SELECT DISTINCT ",
                               join(memory, fields, ", "),
                               " FROM ",
                               quote("__teaql_base"),
                               " WHERE ",
                               id,
                               " IS NOT NULL)"}));
        Vector<String> calls(memory);
        for (const auto index : measures) {
            const auto& measure = plan.measures[index];
            const auto operand = measure.all_rows() ? String("*", memory)
                                                    : quote(indexed(memory, "__teaql_v", index));
            calls.emplace_back(
                cat(memory,
                    {measure_call(memory, dialect, layer.descriptor, measure, operand),
                     " AS ",
                     quote(indexed(memory, "__teaql_m", index))}));
        }
        body =
            cat(memory,
                {"SELECT ",
                 dimension_sql,
                 dimensions.empty() ? "" : ", ",
                 join(memory, calls, ", "),
                 " FROM ",
                 grain,
                 dimensions.empty() ? String(memory) : cat(memory, {" GROUP BY ", dimension_sql})});
    };
    select_population();
    const auto cells = indexed(memory, "__teaql_parent_cells", owner);
    ctes.emplace_back(cat(memory, {quote(cells), " AS (", body, ")"}));
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), cells);
    descriptor.table(cells);
    const auto complete = detail::statistical_result_descriptor(memory, plan);
    SelectQuery query(std::allocator_arg, Allocator(memory), cells);
    for (const auto index : dimensions) {
        const auto& binding = plan.dimensions[index];
        const auto label = indexed(memory, "__teaql_d", index);
        const auto logical =
            join(memory,
                 std::span<const String>(binding.output_path).subspan(layer.output_path.size()),
                 ".");
        const auto& property = complete.require_property(join(memory, binding.output_path, "."));
        descriptor.property(logical, property.data_type, label);
        query.project_expr(label, Expr::column(memory, logical));
    }
    for (const auto index : measures) {
        const auto& binding = plan.measures[index];
        const auto label = indexed(memory, "__teaql_m", index);
        const auto& property = complete.require_property(join(memory, binding.output_path, "."));
        descriptor.property(binding.aggregate.alias, property.data_type, label);
        query.project_expr(label, Expr::column(memory, binding.aggregate.alias));
    }
    if (dimensions.empty() && measures.empty()) {
        descriptor.property("__teaql_unit", DataType::I64);
        query.project("__teaql_unit");
    }
    if (layer.request.having_predicate) {
        query.filter(*layer.request.having_predicate);
    }
    query.order_by = result_orders(memory, plan, owner, descriptor);
    query.slice = layer.request.slice;
    const auto sql = dialect.compile_select_sql(memory, descriptor, query, params);
    const auto eligible = indexed(memory, "__teaql_eligible", owner);
    ctes.emplace_back(cat(memory, {quote(eligible), " AS (", sql, ")"}));
    return {String(eligible, memory), std::move(labels)};
}
}

namespace detail {
Expr aggregate_expression(Memory memory, const Aggregate& aggregate) {
    ExprFunction function;
    switch (aggregate.function) {
    case AggregateFunction::Count:
        function = ExprFunction::Count;
        break;
    case AggregateFunction::CountDistinct:
        function = ExprFunction::CountDistinct;
        break;
    case AggregateFunction::Sum:
        function = ExprFunction::Sum;
        break;
    case AggregateFunction::Avg:
        function = ExprFunction::Avg;
        break;
    case AggregateFunction::Min:
        function = ExprFunction::Min;
        break;
    case AggregateFunction::Max:
        function = ExprFunction::Max;
        break;
    case AggregateFunction::Stddev:
        function = ExprFunction::Stddev;
        break;
    case AggregateFunction::StddevPop:
        function = ExprFunction::StddevPop;
        break;
    case AggregateFunction::VarSamp:
        function = ExprFunction::VarSamp;
        break;
    case AggregateFunction::VarPop:
        function = ExprFunction::VarPop;
        break;
    case AggregateFunction::BitAnd:
        function = ExprFunction::BitAnd;
        break;
    case AggregateFunction::BitOr:
        function = ExprFunction::BitOr;
        break;
    case AggregateFunction::BitXor:
        function = ExprFunction::BitXor;
        break;
    }
    if (aggregate.function == AggregateFunction::Count && aggregate.field == "*") {
        return Expr::count_all(memory);
    }
    auto field = Expr::column(memory, aggregate.field);
    return Expr::function(memory, function, std::span<const Expr>(&field, 1));
}

EntityDescriptor statistical_result_descriptor(Memory memory, const StatisticalPlan& plan) {
    EntityDescriptor descriptor(
        std::allocator_arg, Allocator(memory), "__teaql_statistical_result");
    descriptor.table("__teaql_statistical_result");
    for (std::size_t index = 0; index < plan.dimensions.size(); ++index) {
        const auto& dimension = plan.dimensions[index];
        descriptor.property(join(memory, dimension.output_path, "."),
                            dimension.result_type,
                            indexed(memory, "__teaql_d", index));
    }
    for (std::size_t index = 0; index < plan.measures.size(); ++index) {
        const auto& measure = plan.measures[index];
        auto type = measure.aggregate.function == AggregateFunction::Count ||
                            measure.aggregate.function == AggregateFunction::CountDistinct
                        ? DataType::I64
                        : measure.input_type;
        descriptor.property(
            join(memory, measure.output_path, "."), type, indexed(memory, "__teaql_m", index));
    }
    return descriptor;
}

String compile_statistical_plan_sql(Memory memory,
                                    const SqlDialect& dialect,
                                    const StatisticalPlan& plan,
                                    SqlBindings& params) {
    if (plan.layers.empty()) {
        invalid(memory, "empty statistical plan");
    }
    if (plan.dimensions.empty() && plan.measures.empty()) {
        invalid(memory, "statistical plan has neither dimensions nor measures");
    }
    const auto& root = plan.layers.front();
    auto quote = [&](std::string_view name) {
        return dialect.quote_ident(memory, name);
    };
    Vector<String> ctes(memory);
    for (std::size_t index = 0; index < plan.layers.size(); ++index) {
        params.capture_query_scope(plan.layers[index].request);
        const auto& layer = plan.layers[index];
        const auto& request = layer.request;
        if (request.partition_field || request.raw_sql_text || !request.raw_projections.empty() ||
            !request.dynamic_properties.empty() || request.dynamic_field_selection) {
            invalid(
                memory,
                "layered statistics expression projections or entity extensions require further lowering");
        }
        for (const auto& projection : request.expr_projection) {
            const auto path = path_with(memory, layer.output_path, projection.alias);
            bool dimension_found = false;
            for (const auto& dimension : plan.dimensions) {
                if (dimension.owner_layer == index && dimension.output_path == path) {
                    auto selected = dimension.expression ? dimension.expression->clone(memory)
                                                         : Expr::column(memory, dimension.field);
                    dimension_found |= selected == projection.expr;
                }
            }
            bool measure_found = std::ranges::any_of(plan.measures, [&](const auto& measure) {
                return measure.owner_layer == index && measure.output_path == path;
            });
            if (!dimension_found && !measure_found) {
                invalid(memory, "statistical alias is not bound to a final grouping dimension");
            }
        }
        auto population = request.clone(memory);
        population.expr_projection.clear();
        population.group_by_fields.clear();
        population.aggregates.clear();
        population.object_group_bys.clear();
        population.having_predicate.reset();
        population.order_by.clear();
        population.slice.reset();
        Vector<String> fields(memory);
        fields.emplace_back(layer.identity_field);
        for (const auto& dimension : plan.dimensions) {
            if (dimension.owner_layer == index) {
                fields.emplace_back(dimension.field);
            }
        }
        for (const auto& measure : plan.measures) {
            if (measure.owner_layer == index && measure.input_field) {
                fields.emplace_back(*measure.input_field);
            }
        }
        for (const auto& child : plan.layers) {
            if (child.incoming && child.incoming->source_layer == index) {
                fields.emplace_back(child.incoming->source_field);
            }
        }
        if (layer.incoming) {
            fields.emplace_back(layer.incoming->target_field);
        }
        std::ranges::sort(fields);
        fields.erase(std::unique(fields.begin(), fields.end()), fields.end());
        population.projection = std::move(fields);
        for (std::size_t position = 0; position < plan.dimensions.size(); ++position) {
            const auto& dimension = plan.dimensions[position];
            if (dimension.owner_layer == index && dimension.expression) {
                population.project_expr(computed_input(memory, plan, position),
                                        *dimension.expression);
            }
        }
        const auto sql = dialect.compile_select_sql(memory, layer.descriptor, population, params);
        Vector<std::size_t> expressions(memory);
        for (std::size_t position = 0; position < plan.measures.size(); ++position) {
            if (plan.measures[position].owner_layer == index && plan.measures[position].operand) {
                expressions.push_back(position);
            }
        }
        const auto name = quote(indexed(memory, "__teaql_q", index));
        if (expressions.empty()) {
            ctes.emplace_back(cat(memory, {name, " AS (", sql, ")"}));
            continue;
        }
        const auto raw = indexed(memory, "__teaql_raw", index);
        ctes.emplace_back(cat(memory, {quote(raw), " AS (", sql, ")"}));
        EntityDescriptor logical(std::allocator_arg, Allocator(memory), layer.descriptor);
        logical.table(raw);
        for (auto& property : logical.properties) {
            property.column_name = property.name;
        }
        Vector<String> selected(memory);
        selected.emplace_back("*");
        for (const auto position : expressions) {
            const auto& measure = plan.measures[position];
            const auto operand = dialect.compile_statistical_operand(
                memory, logical, *measure.operand, measure.input_type, params);
            selected.emplace_back(
                cat(memory, {operand, " AS ", quote(measure_input(memory, plan, position))}));
        }
        ctes.emplace_back(
            cat(memory,
                {name, " AS (SELECT ", join(memory, selected, ", "), " FROM ", quote(raw), ")"}));
    }
    auto field = [&](std::size_t layer, std::string_view name) {
        if (layer >= plan.layers.size()) {
            invalid(memory, "invalid statistics owner index");
        }
        if (!plan.layers[layer].descriptor.property_by_name(name)) {
            throw SqlCompileError(
                std::allocator_arg, Allocator(memory), SqlCompileError::Code::UnknownField, name);
        }
        return cat(memory, {quote(indexed(memory, "l", layer)), ".", quote(name)});
    };
    auto joins = cat(memory, {quote("__teaql_q0"), " AS ", quote("l0")});
    for (std::size_t index = 1; index < plan.layers.size(); ++index) {
        const auto& incoming = plan.layers[index].incoming;
        if (!incoming) {
            invalid(memory, "non-source statistics layer requires an incoming edge");
        }
        if (incoming->source_layer >= index) {
            invalid(memory, "statistics layer edges must be acyclic");
        }
        joins.append(cat(memory,
                         {" JOIN ",
                          quote(indexed(memory, "__teaql_q", index)),
                          " AS ",
                          quote(indexed(memory, "l", index)),
                          " ON ",
                          field(incoming->source_layer, incoming->source_field),
                          " = ",
                          field(index, incoming->target_field)}));
    }
    Vector<String> dimension_names(memory), selected(memory);
    for (std::size_t index = 0; index < plan.dimensions.size(); ++index) {
        dimension_names.emplace_back(quote(indexed(memory, "__teaql_d", index)));
        const auto& dimension = plan.dimensions[index];
        const auto input = dimension.expression
                               ? cat(memory,
                                     {quote(indexed(memory, "l", dimension.owner_layer)),
                                      ".",
                                      quote(computed_input(memory, plan, index))})
                               : field(dimension.owner_layer, dimension.field);
        selected.emplace_back(cat(memory, {input, " AS ", dimension_names[index]}));
    }
    for (std::size_t index = 0; index < plan.layers.size(); ++index) {
        selected.emplace_back(cat(memory,
                                  {field(index, plan.layers[index].identity_field),
                                   " AS ",
                                   quote(indexed(memory, "__teaql_id", index))}));
    }
    for (std::size_t index = 0; index < plan.measures.size(); ++index) {
        const auto& measure = plan.measures[index];
        if (!measure.all_rows()) {
            const auto input = measure.operand
                                   ? cat(memory,
                                         {quote(indexed(memory, "l", measure.owner_layer)),
                                          ".",
                                          quote(measure_input(memory, plan, index))})
                                   : field(measure.owner_layer, *measure.input_field);
            selected.emplace_back(
                cat(memory, {input, " AS ", quote(indexed(memory, "__teaql_v", index))}));
        }
    }
    ctes.emplace_back(cat(memory,
                          {quote("__teaql_base"),
                           " AS (SELECT ",
                           join(memory, selected, ", "),
                           " FROM ",
                           joins,
                           ")"}));
    Vector<String> eligibility(memory);
    for (std::size_t owner = 1; owner < plan.layers.size(); ++owner) {
        const auto& request = plan.layers[owner].request;
        if (!request.having_predicate && request.order_by.empty() && !request.slice) {
            continue;
        }
        auto cells = compile_parent_cells(memory, dialect, plan, owner, ctes, params);
        eligibility.emplace_back(cat(memory,
                                     {"EXISTS (SELECT 1 FROM ",
                                      quote(cells.name),
                                      " AS ",
                                      quote("e"),
                                      " WHERE ",
                                      match_dimensions(memory, dialect, cells.labels, "p", "e"),
                                      ")"}));
    }
    ctes.emplace_back(
        cat(memory,
            {quote("__teaql_population"),
             " AS (SELECT * FROM ",
             quote("__teaql_base"),
             " AS ",
             quote("p"),
             eligibility.empty() ? String(memory)
                                 : cat(memory, {" WHERE ", join(memory, eligibility, " AND ")}),
             ")"}));
    const auto dimensions = join(memory, dimension_names, ", ");
    const auto dimension_prefix =
        dimensions.empty() ? String(memory) : cat(memory, {dimensions, ", "});
    const auto group_clause =
        dimensions.empty() ? String(memory) : cat(memory, {" GROUP BY ", dimensions});
    const auto cells =
        dimensions.empty()
            ? String("SELECT 1 AS __teaql_unit", memory)
            : cat(memory, {"SELECT DISTINCT ", dimensions, " FROM ", quote("__teaql_population")});
    ctes.emplace_back(cat(memory, {quote("__teaql_cells"), " AS (", cells, ")"}));
    Vector<String> result(memory);
    for (const auto& name : dimension_names) {
        result.emplace_back(cat(memory, {quote("c"), ".", name, " AS ", name}));
    }
    auto result_joins = cat(memory, {quote("__teaql_cells"), " AS ", quote("c")});
    for (std::size_t owner = 0; owner < plan.layers.size(); ++owner) {
        Vector<std::size_t> measures(memory);
        for (std::size_t index = 0; index < plan.measures.size(); ++index) {
            if (plan.measures[index].owner_layer == owner) {
                measures.push_back(index);
            }
        }
        if (measures.empty()) {
            continue;
        }
        const auto grain = quote(indexed(memory, "__teaql_grain", owner));
        const auto id = quote(indexed(memory, "__teaql_id", owner));
        Vector<String> fields(memory);
        for (const auto& name : dimension_names) {
            fields.emplace_back(name);
        }
        fields.emplace_back(id);
        for (const auto index : measures) {
            if (!plan.measures[index].all_rows()) {
                fields.emplace_back(quote(indexed(memory, "__teaql_v", index)));
            }
        }
        ctes.emplace_back(cat(memory,
                              {grain,
                               " AS (SELECT DISTINCT ",
                               join(memory, fields, ", "),
                               " FROM ",
                               quote("__teaql_population"),
                               " WHERE ",
                               id,
                               " IS NOT NULL)"}));
        Vector<String> calls(memory);
        for (const auto index : measures) {
            const auto& measure = plan.measures[index];
            auto operand = measure.all_rows() ? String("*", memory)
                                              : quote(indexed(memory, "__teaql_v", index));
            auto call =
                measure_call(memory, dialect, plan.layers[owner].descriptor, measure, operand);
            auto label = quote(indexed(memory, "__teaql_m", index));
            calls.emplace_back(cat(memory, {call, " AS ", label}));
            auto value = cat(memory, {quote(indexed(memory, "m", owner)), ".", label});
            if (measure.aggregate.function == AggregateFunction::Count ||
                measure.aggregate.function == AggregateFunction::CountDistinct) {
                value = cat(memory, {"COALESCE(", value, ", 0)"});
            }
            result.emplace_back(cat(memory, {value, " AS ", label}));
        }
        const auto aggregate = quote(indexed(memory, "__teaql_measure", owner));
        ctes.emplace_back(cat(memory,
                              {aggregate,
                               " AS (SELECT ",
                               dimension_prefix,
                               join(memory, calls, ", "),
                               " FROM ",
                               grain,
                               group_clause,
                               ")"}));
        const auto alias = indexed(memory, "m", owner);
        result_joins.append(cat(memory,
                                {" LEFT JOIN ",
                                 aggregate,
                                 " AS ",
                                 quote(alias),
                                 " ON ",
                                 match_dimensions(memory, dialect, dimension_names, "c", alias)}));
    }
    auto sql = cat(memory,
                   {"WITH ",
                    join(memory, ctes, ", "),
                    " SELECT ",
                    join(memory, result, ", "),
                    " FROM ",
                    result_joins});
    if (root.request.having_predicate || !root.request.order_by.empty() || root.request.slice) {
        const auto descriptor = statistical_result_descriptor(memory, plan);
        SelectQuery outer(std::allocator_arg, Allocator(memory), "__teaql_statistical_result");
        for (const auto& property : descriptor.properties) {
            outer.project_expr(property.column_name, Expr::column(memory, property.name));
        }
        if (root.request.having_predicate) {
            outer.filter(*root.request.having_predicate);
        }
        outer.order_by = result_orders(memory, plan, 0, descriptor);
        outer.slice = root.request.slice;
        const auto outer_sql = dialect.compile_select_sql(memory, descriptor, outer, params);
        sql = cat(memory,
                  {"WITH ",
                   join(memory, ctes, ", "),
                   " , ",
                   quote("__teaql_statistical_result"),
                   " AS (SELECT ",
                   join(memory, result, ", "),
                   " FROM ",
                   result_joins,
                   ") ",
                   outer_sql});
    }
    return sql;
}

CompiledQuery compile_statistical_plan_with_metadata(Memory memory,
                                                     const SqlDialect& dialect,
                                                     const StatisticalPlan& plan,
                                                     const CompilationMetadata& metadata) {
    SqlBindings params(memory);
    SqlCompilationMetadataScope metadata_scope(params, metadata);
    CompiledQuery result(std::allocator_arg, Allocator(memory));
    result.sql = compile_statistical_plan_sql(memory, dialect, plan, params);
    result.log_context = params.log_context(memory, dialect.kind());
    result.params = std::move(params).into_values();
    result.comment = clone_in(memory, plan.layers.front().request.comment_text);
    return result;
}
}

CompiledQuery
compile_statistical_plan(Memory memory, const SqlDialect& dialect, const StatisticalPlan& plan) {
    detail::CompilationMetadata metadata(std::allocator_arg, Allocator(memory));
    for (const auto& layer : plan.layers) {
        metadata.descriptors.emplace_back(layer.descriptor);
    }
    return detail::compile_statistical_plan_with_metadata(memory, dialect, plan, metadata);
}

namespace {
std::optional<String>
insert_result(Memory memory, Record& row, std::span<const String> path, Value value) {
    if (path.empty()) {
        return String("empty statistical result path", memory);
    }
    auto found = row.find(path.front());
    if (path.size() == 1) {
        if (found != row.end()) {
            return cat(memory, {"conflicting statistical result path: ", path_debug(memory, path)});
        }
        row.emplace(String(path.front(), memory), std::move(value));
        return {};
    }
    if (found == row.end()) {
        found = row.emplace(String(path.front(), memory), Value(memory, Record(memory))).first;
    }
    auto* object = std::get_if<Record>(&found->second.data);
    if (!object) {
        return cat(memory, {"conflicting statistical result path: ", path_debug(memory, path)});
    }
    return insert_result(memory, *object, path.subspan(1), std::move(value));
}
}

Result<Vector<CompactRow>, String>
decode_statistical_rows(Memory memory, const StatisticalPlan& plan, Vector<CompactRow> rows) {
    using Output = Result<Vector<CompactRow>, String>;
    const auto descriptor = detail::statistical_result_descriptor(memory, plan);
    Vector<CompactRow> result(memory);
    result.reserve(rows.size());
    for (const auto& row : rows) {
        Record values(memory);
        for (std::size_t index = 0; index < descriptor.properties.size(); ++index) {
            const auto& property = descriptor.properties[index];
            const auto* input = row.get(property.column_name);
            if (!input) {
                input = row.get(property.name);
            }
            if (!input) {
                return Output::err(
                    memory,
                    cat(memory, {"missing statistical result column ", property.column_name}));
            }
            Value value(memory, *input);
            if (property.data_type == DataType::Decimal && !value.is_null()) {
                if (std::holds_alternative<double>(value.data)) {
                    return Output::err(
                        memory,
                        String("exact Decimal statistical result arrived as floating point",
                               memory));
                }
                auto exact = value.try_decimal();
                if (!exact) {
                    return Output::err(memory,
                                       String("invalid exact Decimal statistical result", memory));
                }
                value = Value(memory, *exact);
            }
            const auto& path = index < plan.dimensions.size()
                                   ? plan.dimensions[index].output_path
                                   : plan.measures[index - plan.dimensions.size()].output_path;
            if (auto error = insert_result(memory, values, path, std::move(value))) {
                return Output::err(memory, std::move(*error));
            }
        }
        result.emplace_back(values);
    }
    return Output::ok(memory, std::move(result));
}
}
