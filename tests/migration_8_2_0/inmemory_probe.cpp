#include "../parity/fixture_value.hpp"
#include <teaql/core/detail/debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/inmemory_engine.hpp>
#include <iostream>
#include <limits>

namespace {
Value decode(Memory destination, const Json& input) {
    auto kind = text(field(input, "kind"));
    if (kind == "binary") {
        auto decoded = Value::binary_from_base64(destination, text(field(input, "value")));
        if (!decoded) {
            throw std::invalid_argument("Invalid fixture Base64");
        }
        return std::move(*decoded);
    }
    if (kind == "f64") {
        auto number = text(field(input, "value"));
        if (number == "NaN") {
            return Value(destination, std::numeric_limits<double>::quiet_NaN());
        }
        if (number == "inf" || number == "-inf") {
            return Value(destination,
                         number.front() == '-' ? -std::numeric_limits<double>::infinity()
                                               : std::numeric_limits<double>::infinity());
        }
    }
    auto result = value(destination, input);
    if (kind == "decimal") {
        if (auto* scale = optional(input, "rescale")) {
            std::get<Decimal>(result.data)
                .rescale(detail::model_integer<unsigned>(*scale, "rescale"));
        }
    }
    return result;
}

Expr expression(Memory destination, const Json& input) {
    auto kind = text(field(input, "kind"));
    if (kind == "column") {
        return Expr::column(destination, text(field(input, "name")));
    }
    if (kind == "value") {
        return Expr::value(destination, decode(destination, field(input, "literal")));
    }
    Expr::Kind tag;
    if (kind == "binary") {
        tag = Expr::Kind::Binary;
    } else if (kind == "identity" || kind == "function") {
        tag = Expr::Kind::Function;
    } else if (kind == "and") {
        tag = Expr::Kind::And;
    } else if (kind == "or") {
        tag = Expr::Kind::Or;
    } else if (kind == "not") {
        tag = Expr::Kind::Not;
    } else if (kind == "isnull") {
        tag = Expr::Kind::IsNull;
    } else if (kind == "notnull") {
        tag = Expr::Kind::IsNotNull;
    } else if (kind == "between") {
        tag = Expr::Kind::Between;
    } else if (kind == "subquery") {
        tag = Expr::Kind::SubQuery;
    } else {
        throw std::invalid_argument("Unknown fixture expression");
    }
    Expr result(destination, tag);
    if (auto* args = optional(input, "args")) {
        for (const auto& argument : std::get<Json::Array>(args->data)) {
            result.args.emplace_back(expression(destination, argument));
        }
    }
    if (kind == "identity") {
        result.function_kind = ExprFunction::Identity;
    }
    if (kind == "binary") {
        auto op = detail::model_integer<unsigned>(field(input, "op"), "binary operator");
        if (op > unsigned(BinaryOp::NotInLarge)) {
            throw std::invalid_argument("Invalid fixture binary operator");
        }
        result.op = BinaryOp(op);
    }
    return result;
}

AggregateFunction aggregate(std::string_view name) {
    constexpr std::pair<std::string_view, AggregateFunction> functions[]{
        {"count", AggregateFunction::Count},
        {"distinct", AggregateFunction::CountDistinct},
        {"sum", AggregateFunction::Sum},
        {"avg", AggregateFunction::Avg},
        {"min", AggregateFunction::Min},
        {"max", AggregateFunction::Max},
        {"stddev", AggregateFunction::Stddev},
        {"stddev_pop", AggregateFunction::StddevPop},
        {"var_samp", AggregateFunction::VarSamp},
        {"var_pop", AggregateFunction::VarPop},
        {"bit_and", AggregateFunction::BitAnd},
        {"bit_or", AggregateFunction::BitOr},
        {"bit_xor", AggregateFunction::BitXor}};
    for (auto [label, function] : functions) {
        if (label == name) {
            return function;
        }
    }
    throw std::invalid_argument("Unknown fixture aggregate");
}

CompactRow row(Memory destination, const Json& input) {
    Record record(destination);
    for (const auto& item : std::get<Json::Array>(input.data)) {
        const auto& pair = std::get<Json::Array>(item.data);
        record.emplace(String(text(pair.at(0)), destination), decode(destination, pair.at(1)));
    }
    return CompactRow(std::allocator_arg, Allocator(destination), record);
}

Json observe(UserContext& user_context, const Json& input) {
    auto destination = user_context.memory_resource();
    auto output = detail::model_json(destination);
    if (text(field(input, "op")) == "eval") {
        auto expr = expression(destination, field(input, "expr"));
        auto data = row(destination, field(input, "row"));
        detail::model_put(output, "eval", ExprEvaluator::eval(expr, data));
        detail::model_put(
            output, "value", detail::debug_value(destination, ExprEvaluator::resolve(expr, data)));
        return output;
    }
    const auto& specification = field(input, "query");
    SelectQuery query(std::allocator_arg, Allocator(destination), "Item");
    if (auto* filter = optional(specification, "filter")) {
        query.predicate = expression(destination, *filter);
    }
    if (auto* having = optional(specification, "having")) {
        query.having_predicate = expression(destination, *having);
    }
    for (auto name : {"groups", "projection"}) {
        if (auto* fields = optional(specification, name)) {
            for (const auto& field : std::get<Json::Array>(fields->data)) {
                (name == std::string_view("groups") ? query.group_by_fields : query.projection)
                    .emplace_back(text(field));
            }
        }
    }
    if (auto* aggregates = optional(specification, "aggregates")) {
        for (const auto& item : std::get<Json::Array>(aggregates->data)) {
            const auto& parts = std::get<Json::Array>(item.data);
            query.aggregates.emplace_back(
                aggregate(text(parts.at(0))), text(parts.at(1)), text(parts.at(2)));
        }
    }
    if (auto* order = optional(specification, "order")) {
        for (const auto& item : std::get<Json::Array>(order->data)) {
            const auto& parts = std::get<Json::Array>(item.data);
            query.order_by.emplace_back(text(parts.at(0)),
                                        std::get<bool>(parts.at(1).data) ? SortDirection::Desc
                                                                         : SortDirection::Asc);
        }
    }
    if (auto* slice = optional(specification, "slice")) {
        const auto& parts = std::get<Json::Array>(slice->data);
        query.slice = Slice{{}, detail::model_integer<std::uint64_t>(parts.at(0), "offset")};
        if (!std::holds_alternative<std::monostate>(parts.at(1).data)) {
            query.slice->limit = detail::model_integer<std::uint64_t>(parts.at(1), "limit");
        }
    }
    Vector<CompactRow> input_rows(destination);
    for (const auto& item : std::get<Json::Array>(field(input, "rows").data)) {
        input_rows.emplace_back(row(destination, item));
    }
    auto response = InMemoryQueryEngine::execute(destination, query, std::move(input_rows));
    detail::model_put(output, "ok", response.is_ok());
    if (!response) {
        const auto& error = response.error();
        auto body = detail::model_json(destination);
        detail::model_put(body, "code", error.code());
        detail::model_put(body, "field", error.field);
        detail::model_put(body, "alias", error.alias);
        detail::model_put(body, "display", error.to_string(destination));
        detail::model_put(output, "error", body);
        return output;
    }
    const auto& result = response.value();
    Json::Array records(destination);
    for (const auto& item : result.rows) {
        Json::Array fields(destination);
        for (std::size_t i = 0; i != item.len(); ++i) {
            Json::Array pair(destination);
            pair.emplace_back(item.keys()[i]);
            pair.emplace_back(detail::debug_value(destination, item.values()[i]));
            fields.emplace_back(std::move(pair));
        }
        records.emplace_back(std::move(fields));
    }
    detail::model_put(output, "rows", records);
    auto metadata = detail::model_json(destination);
    detail::model_put(metadata, "backend", result.metadata.backend);
    detail::model_put(metadata, "result_count", *result.metadata.result_count);
    detail::model_put(metadata, "query", result.metadata.operation == DataServiceOperation::Query);
    detail::model_put(
        metadata, "timestamps_ordered", result.metadata.started_at <= result.metadata.ended_at);
    detail::model_put(metadata,
                      "default_auxiliary",
                      result.metadata.statements.empty() &&
                          result.metadata.sql_log == SqlLogContext(destination) &&
                          !result.metadata.debug_query && !result.metadata.affected_rows &&
                          result.metadata.trace_chain.empty() && !result.metadata.comment &&
                          !result.metadata.backend_request_id &&
                          !result.metadata.parameterized_query && result.metadata.params.empty());
    detail::model_put(output, "metadata", metadata);
    return output;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        std::string line;
        while (std::getline(std::cin, line)) {
            GlobalContext global;
            auto user_context = global.make_user_context();
            auto parsed = Json::parse(user_context->memory_resource(), line);
            if (!parsed) {
                throw std::invalid_argument("Invalid fixture JSON");
            }
            std::cout << observe(*user_context, *parsed).dump(user_context->memory_resource())
                      << '\n';
        }
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 2;
    }
}
