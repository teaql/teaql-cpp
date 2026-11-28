#include "../parity/fixture_value.hpp"
#include <teaql/core/aggregation_plan.hpp>
#include <teaql/core/query_debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/runtime/context.hpp>
#include <iostream>
#include <limits>

namespace {
std::span<const Json> items(const Json& input, std::string_view name) {
    const auto* result = optional(input, name);
    return result ? std::span<const Json>(std::get<Json::Array>(result->data))
                  : std::span<const Json>{};
}

std::string_view txt(const Json& input, std::string_view name, std::string_view fallback = {}) {
    const auto* result = optional(input, name);
    return result ? text(*result) : fallback;
}

DataType type(std::string_view name) {
    constexpr std::array types{DataType::Bool,
                               DataType::I64,
                               DataType::U64,
                               DataType::F64,
                               DataType::Decimal,
                               DataType::Text,
                               DataType::LargeText,
                               DataType::Json,
                               DataType::Date,
                               DataType::Timestamp,
                               DataType::Binary};
    constexpr std::array names{"Bool",
                               "I64",
                               "U64",
                               "F64",
                               "Decimal",
                               "Text",
                               "LargeText",
                               "Json",
                               "Date",
                               "Timestamp",
                               "Binary"};
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (name == names[index]) {
            return types[index];
        }
    }
    throw std::invalid_argument("Unknown fixture type");
}

ExprFunction function(std::string_view name) {
    constexpr std::pair<std::string_view, ExprFunction> functions[]{
        {"Count", ExprFunction::Count},
        {"CountDistinct", ExprFunction::CountDistinct},
        {"Sum", ExprFunction::Sum},
        {"Avg", ExprFunction::Avg},
        {"Min", ExprFunction::Min},
        {"Max", ExprFunction::Max},
        {"Stddev", ExprFunction::Stddev},
        {"StddevPop", ExprFunction::StddevPop},
        {"VarSamp", ExprFunction::VarSamp},
        {"VarPop", ExprFunction::VarPop},
        {"BitAnd", ExprFunction::BitAnd},
        {"BitOr", ExprFunction::BitOr},
        {"BitXor", ExprFunction::BitXor},
        {"Identity", ExprFunction::Identity},
        {"Soundex", ExprFunction::Soundex},
        {"Gbk", ExprFunction::Gbk}};
    for (auto [key, result] : functions) {
        if (key == name) {
            return result;
        }
    }
    throw std::invalid_argument("Unknown fixture function");
}

AggregateFunction aggregate_function(std::string_view name) {
    constexpr std::pair<ExprFunction, AggregateFunction> functions[]{
        {ExprFunction::Count, AggregateFunction::Count},
        {ExprFunction::CountDistinct, AggregateFunction::CountDistinct},
        {ExprFunction::Sum, AggregateFunction::Sum},
        {ExprFunction::Avg, AggregateFunction::Avg},
        {ExprFunction::Min, AggregateFunction::Min},
        {ExprFunction::Max, AggregateFunction::Max},
        {ExprFunction::Stddev, AggregateFunction::Stddev},
        {ExprFunction::StddevPop, AggregateFunction::StddevPop},
        {ExprFunction::VarSamp, AggregateFunction::VarSamp},
        {ExprFunction::VarPop, AggregateFunction::VarPop},
        {ExprFunction::BitAnd, AggregateFunction::BitAnd},
        {ExprFunction::BitOr, AggregateFunction::BitOr},
        {ExprFunction::BitXor, AggregateFunction::BitXor}};
    auto code = function(name);
    for (auto [key, result] : functions) {
        if (key == code) {
            return result;
        }
    }
    throw std::invalid_argument("Not an aggregate fixture function");
}

const EntityDescriptor* lookup(const Vector<EntityDescriptor>& descriptors, std::string_view name) {
    for (const auto& descriptor : descriptors) {
        if (descriptor.name == name) {
            return &descriptor;
        }
    }
    return nullptr;
}

Value literal(Memory memory, const Json& input) {
    const auto kind = txt(input, "kind", "null");
    if (kind == "typed_null") {
        return Value(memory, TypedNull{type(txt(input, "type", "Text"))});
    }
    if (kind == "binary") {
        return Value(memory, Vector<std::uint8_t>({1, 2}, memory));
    }
    if (kind == "list") {
        Value::List list(memory);
        list.emplace_back(1);
        return Value(memory, std::move(list));
    }
    if (kind == "f64") {
        auto data = txt(input, "value");
        if (data == "NaN") {
            return Value(memory, std::numeric_limits<double>::quiet_NaN());
        }
        if (data == "inf") {
            return Value(memory, std::numeric_limits<double>::infinity());
        }
        if (data == "-inf") {
            return Value(memory, -std::numeric_limits<double>::infinity());
        }
    }
    return value(memory, input);
}

SelectQuery request(Memory, const Json&, const Vector<EntityDescriptor>&);

Expr expression(Memory memory, const Json& input, const Vector<EntityDescriptor>& descriptors) {
    auto kind = txt(input, "kind", "column");
    Expr result(memory, Expr::Kind::Column);
    if (kind == "column") {
        result = Expr::column(memory, txt(input, "name", "value"));
    } else if (kind == "value") {
        result = Expr::value(memory, literal(memory, field(input, "literal")));
    } else if (kind == "subquery") {
        auto child = request(memory, field(input, "query"), descriptors);
        const auto* descriptor = lookup(descriptors, child.entity);
        if (!descriptor) {
            throw std::invalid_argument("Missing subquery fixture descriptor");
        }
        result = Expr::in_subquery(memory, "id", *descriptor, child, txt(input, "field", "id"));
    } else {
        if (kind == "function") {
            result.kind = Expr::Kind::Function;
            result.function_kind = function(txt(input, "name", "Identity"));
        } else if (kind == "and") {
            result.kind = Expr::Kind::And;
        } else if (kind == "or") {
            result.kind = Expr::Kind::Or;
        } else if (kind == "not") {
            result.kind = Expr::Kind::Not;
        } else {
            throw std::invalid_argument("Unknown fixture expression");
        }
        for (const auto& arg : items(input, "args")) {
            result.args.emplace_back(expression(memory, arg, descriptors));
        }
    }
    if (const auto* count = optional(input, "identity_wrap")) {
        for (unsigned index = 0; index < detail::model_integer<unsigned>(*count, "Identity count");
             ++index) {
            result = Expr::identity(result);
        }
    }
    return result;
}

SelectQuery request(Memory memory, const Json& input, const Vector<EntityDescriptor>& descriptors) {
    SelectQuery result(std::allocator_arg, Allocator(memory), txt(input, "entity", "Scalar"));
    for (const auto& name : items(input, "group")) {
        result.group_by(text(name));
    }
    for (const auto& name : items(input, "project")) {
        result.project(text(name));
    }
    auto expressions = [&](std::string_view name, auto&& append) {
        for (const auto& item : items(input, name)) {
            const auto& pair = std::get<Json::Array>(item.data);
            auto expr = expression(memory, pair.at(1), descriptors);
            append(text(pair.at(0)), expr);
        }
    };
    expressions("group_expr", [&](auto alias, const Expr& expr) {
        result.group_by_expr(alias, expr);
    });
    expressions("expr", [&](auto alias, const Expr& expr) {
        result.project_expr(alias, expr);
    });
    expressions("aggregate_expr", [&](auto alias, const Expr& expr) {
        result.aggregate_expression(NamedExpr(std::allocator_arg, Allocator(memory), alias, expr));
    });
    for (const auto& item : items(input, "aggregates")) {
        const auto& parts = std::get<Json::Array>(item.data);
        result.aggregate(Aggregate(std::allocator_arg,
                                   Allocator(memory),
                                   aggregate_function(text(parts.at(0))),
                                   text(parts.at(1)),
                                   text(parts.at(2))));
    }
    for (const auto& item : items(input, "parents")) {
        const auto& parts = std::get<Json::Array>(item.data);
        result.object_group_by(
            text(parts.at(0)), text(parts.at(1)), request(memory, parts.at(2), descriptors));
    }
    if (const auto* expr = optional(input, "filter")) {
        result.filter(expression(memory, *expr, descriptors));
    }
    if (const auto* expr = optional(input, "having")) {
        result.having(expression(memory, *expr, descriptors));
    }
    if (const auto* expr = optional(input, "order")) {
        result.order_expr_asc(expression(memory, *expr, descriptors));
    }
    if (const auto* data = optional(input, "comment")) {
        result.comment(text(*data));
    }
    if (const auto* data = optional(input, "purpose")) {
        result.purpose(text(*data));
    }
    if (const auto* data = optional(input, "limit")) {
        result.limit(detail::model_integer<std::uint64_t>(*data, "limit"));
    }
    if (const auto* data = optional(input, "offset")) {
        result.offset(detail::model_integer<std::uint64_t>(*data, "offset"));
    }
    return result;
}

Json array(Memory memory) {
    return Json(memory, Json::Array(memory));
}

void append(Json& list, Json value) {
    std::get<Json::Array>(list.data).emplace_back(std::move(value));
}

Json strings(Memory memory, std::span<const String> names) {
    auto result = array(memory);
    for (const auto& name : names) {
        append(result, Json(memory, name));
    }
    return result;
}

Json encode(Memory memory, const StatisticalPlan& plan) {
    auto result = detail::model_json(memory);
    auto layers = array(memory), dimensions = array(memory), measures = array(memory);
    for (const auto& layer : plan.layers) {
        const auto& descriptor = layer.descriptor.read();
        auto item = detail::model_json(memory);
        detail::model_put(item, "entity", descriptor.name);
        detail::model_put(item, "path", strings(memory, layer.output_path));
        detail::model_put(item, "identity", layer.identity_field);
        Json edge(memory);
        if (layer.incoming) {
            edge = array(memory);
            append(edge, Json(memory, layer.incoming->source_layer));
            append(edge, Json(memory, layer.incoming->source_field));
            append(edge, Json(memory, layer.incoming->target_field));
        }
        detail::model_put(item, "incoming", std::move(edge));
        auto fields = array(memory);
        for (const auto& property : descriptor.properties) {
            auto data = array(memory);
            append(data, Json(memory, property.name));
            append(data, Json(memory, debug_string(memory, property.data_type)));
            append(data, Json(memory, property.column_name));
            append(fields, std::move(data));
        }
        detail::model_put(item, "fields", std::move(fields));
        detail::model_put(item,
                          "comment",
                          layer.request.comment_text ? Json(memory, *layer.request.comment_text)
                                                     : Json(memory));
        detail::model_put(item,
                          "purpose",
                          layer.request.purpose_text ? Json(memory, *layer.request.purpose_text)
                                                     : Json(memory));
        detail::model_put(item, "projection", strings(memory, layer.request.projection));
        detail::model_put(item, "groups", strings(memory, layer.request.group_by_fields));
        Json slice(memory);
        if (layer.request.slice) {
            slice = array(memory);
            append(slice,
                   layer.request.slice->limit ? Json(memory, *layer.request.slice->limit)
                                              : Json(memory));
            append(slice, Json(memory, layer.request.slice->offset));
        }
        detail::model_put(item, "slice", std::move(slice));
        append(layers, std::move(item));
    }
    for (const auto& dimension : plan.dimensions) {
        auto item = detail::model_json(memory);
        detail::model_put(item, "owner", dimension.owner_layer);
        detail::model_put(item, "field", dimension.field);
        detail::model_put(item, "path", strings(memory, dimension.output_path));
        detail::model_put(item,
                          "expression",
                          dimension.expression
                              ? Json(memory, debug_string(memory, *dimension.expression))
                              : Json(memory));
        detail::model_put(item, "type", debug_string(memory, dimension.result_type));
        append(dimensions, std::move(item));
    }
    for (const auto& measure : plan.measures) {
        auto item = detail::model_json(memory);
        detail::model_put(item, "owner", measure.owner_layer);
        detail::model_put(item, "aggregate", debug_string(memory, measure.aggregate.function));
        detail::model_put(item, "field", measure.aggregate.field);
        detail::model_put(item, "alias", measure.aggregate.alias);
        detail::model_put(item, "path", strings(memory, measure.output_path));
        detail::model_put(item,
                          "operand",
                          measure.operand ? Json(memory, debug_string(memory, *measure.operand))
                                          : Json(memory));
        detail::model_put(item,
                          "input_field",
                          measure.input_field ? Json(memory, *measure.input_field) : Json(memory));
        detail::model_put(item, "input_type", debug_string(memory, measure.input_type));
        detail::model_put(item, "all_rows", measure.all_rows());
        append(measures, std::move(item));
    }
    detail::model_put(result, "layers", std::move(layers));
    detail::model_put(result, "dimensions", std::move(dimensions));
    detail::model_put(result, "measures", std::move(measures));
    return result;
}

Json observe(Memory memory, const Json& input) {
    Vector<EntityDescriptor> descriptors(memory);
    auto& scalar = descriptors.emplace_back("Scalar");
    scalar.property("id", DataType::I64).id();
    scalar.property("value", type(txt(input, "value_type", "I64")), "Legacy Value");
    auto& school = descriptors.emplace_back("School");
    school.property("id", DataType::I64).id();
    school.property("capacity", DataType::I64, "Legacy Capacity");
    school.property("kind_id", DataType::I64, "Legacy Kind Key");
    school.relation("kind", "Kind").local("kind_id");
    auto& kind = descriptors.emplace_back("Kind");
    kind.property("id", DataType::I64).id();
    kind.property("name", DataType::Text, "Legacy Kind Label");
    kind.property("ordinal", DataType::I64);
    kind.property("platform_id", DataType::I64);
    kind.relation("platform", "Platform").local("platform_id");
    auto& platform = descriptors.emplace_back("Platform");
    platform.property("id", DataType::I64).id();
    platform.property("name", DataType::Text);
    const auto metadata = txt(input, "metadata");
    if (metadata == "many") {
        descriptors[1].relations[0].many = true;
    } else if (metadata == "foreign") {
        descriptors[1].relations[0].foreign_key = "name";
    } else if (metadata == "service") {
        descriptors[2].service("other");
    } else if (metadata == "no_id") {
        descriptors[0].properties[0].is_id = false;
    }
    auto source = request(memory, field(input, "query"), descriptors);
    auto before = source.clone(memory);
    auto result = detail::model_json(memory);
    auto graph = statistical_query_graph(memory, source);
    auto graph_json = detail::model_json(memory);
    if (graph) {
        auto entities = array(memory);
        for (const auto* query : graph.value()) {
            append(entities, Json(memory, query->entity));
        }
        detail::model_put(graph_json, "entities", std::move(entities));
    } else {
        detail::model_put(graph_json, "error", graph.error().message);
    }
    detail::model_put(result, "graph", std::move(graph_json));
    auto nested = has_nested_statistics(memory, source);
    if (nested) {
        detail::model_put(result, "nested", nested.value());
    } else {
        auto error = detail::model_json(memory);
        detail::model_put(error, "error", nested.error().message);
        detail::model_put(result, "nested", std::move(error));
    }
    auto plan = StatisticalPlan::build(memory, source, [&](auto name) {
        return lookup(descriptors, name);
    });
    if (plan) {
        detail::model_put(result, "plan", encode(memory, plan.value()));
    } else {
        auto error = detail::model_json(memory);
        detail::model_put(error, "error", plan.error().message);
        detail::model_put(result, "plan", std::move(error));
    }
    detail::model_put(result, "unchanged", source == before);
    detail::model_put(result, "aggregate_projection", source.has_aggregate_projection());
    detail::model_put(result, "layered", source.has_layered_statistics());
    detail::model_put(result, "requires_plan", source.requires_statistical_plan());
    detail::model_put(result, "expression_count", source.expr_projection.size());
    return result;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        for (std::string line; std::getline(std::cin, line);) {
            auto user_context = global.make_user_context();
            auto memory = user_context->memory_resource();
            auto input = Json::parse(memory, line);
            if (!input) {
                throw std::invalid_argument("Invalid statistical fixture JSON");
            }
            std::cout << observe(memory, *input).dump(memory) << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
