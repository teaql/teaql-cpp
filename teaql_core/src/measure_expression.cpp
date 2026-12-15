#include <teaql/core/detail/measure_expression.hpp>
#include <teaql/core/detail/text.hpp>
#include <cmath>
#include <limits>

namespace teaql::detail {
namespace {
template <class T>
Result<T, StatisticalPlanError> invalid(Memory memory, std::string_view text) {
    return Result<T, StatisticalPlanError>::err(
        memory, StatisticalPlanError(std::allocator_arg, Allocator(memory), text));
}

struct ScalarInput {
    DataType type;
    std::optional<std::string_view> field;
};

Result<ScalarInput, StatisticalPlanError> scalar(Memory memory,
                                                 const EntityDescriptor& descriptor,
                                                 const Expr& expression,
                                                 std::size_t depth) {
    if (depth > 64) {
        return invalid<ScalarInput>(memory, "statistical measure expression exceeds 64 levels");
    }
    if (expression.kind == Expr::Kind::Column) {
        if (const auto* property = descriptor.property_by_name(expression.name)) {
            return Result<ScalarInput, StatisticalPlanError>::ok(
                memory, {property->data_type, expression.name});
        }
        return invalid<ScalarInput>(memory, "unknown logical statistical operand field");
    }
    if (expression.kind == Expr::Kind::Function && expression.args.size() == 1) {
        const auto function = expression.function_kind;
        if (function == ExprFunction::Identity || function == ExprFunction::Soundex) {
            auto input = scalar(memory, descriptor, expression.args.front(), depth + 1);
            if (!input || function == ExprFunction::Identity) {
                return input;
            }
            if (input.value().type != DataType::Text && input.value().type != DataType::LargeText) {
                return invalid<ScalarInput>(memory, "SOUNDEX measure operand requires text");
            }
            input.value().type = DataType::Text;
            return input;
        }
    }
    if (expression.kind == Expr::Kind::Value) {
        auto type = std::visit(
            [](const auto& value) -> std::optional<DataType> {
                using T = std::remove_cvref_t<decltype(value)>;
                if constexpr (std::same_as<T, std::monostate> || std::same_as<T, std::int64_t>) {
                    return DataType::I64;
                }
                if constexpr (std::same_as<T, TypedNull>) {
                    return value.type;
                }
                if constexpr (std::same_as<T, std::uint64_t>) {
                    return value <= std::uint64_t(std::numeric_limits<std::int64_t>::max())
                               ? std::optional<DataType>(DataType::U64)
                               : std::nullopt;
                }
                if constexpr (std::same_as<T, double>) {
                    return std::isfinite(value) ? std::optional<DataType>(DataType::F64)
                                                : std::nullopt;
                }
                if constexpr (std::same_as<T, Decimal>) {
                    return DataType::Decimal;
                }
                if constexpr (std::same_as<T, String>) {
                    return DataType::Text;
                }
                if constexpr (std::same_as<T, bool>) {
                    return DataType::Bool;
                }
                if constexpr (std::same_as<T, Date>) {
                    return DataType::Date;
                }
                if constexpr (std::same_as<T, Timestamp>) {
                    return DataType::Timestamp;
                }
                if constexpr (std::same_as<T, Json>) {
                    return DataType::Json;
                }
                return std::nullopt;
            },
            expression.literal.data);
        if (!type) {
            return invalid<ScalarInput>(
                memory,
                "statistical measure requires a finite scalar parameter within the provider domain");
        }
        return Result<ScalarInput, StatisticalPlanError>::ok(memory, {*type, std::nullopt});
    }
    return invalid<ScalarInput>(
        memory,
        "statistical measure requires a scalar operand, not a nested aggregate or subquery");
}

std::optional<AggregateFunction> aggregate_function(ExprFunction function) {
    switch (function) {
    case ExprFunction::Count:
        return AggregateFunction::Count;
    case ExprFunction::CountDistinct:
        return AggregateFunction::CountDistinct;
    case ExprFunction::Sum:
        return AggregateFunction::Sum;
    case ExprFunction::Avg:
        return AggregateFunction::Avg;
    case ExprFunction::Min:
        return AggregateFunction::Min;
    case ExprFunction::Max:
        return AggregateFunction::Max;
    case ExprFunction::Stddev:
        return AggregateFunction::Stddev;
    case ExprFunction::StddevPop:
        return AggregateFunction::StddevPop;
    case ExprFunction::VarSamp:
        return AggregateFunction::VarSamp;
    case ExprFunction::VarPop:
        return AggregateFunction::VarPop;
    case ExprFunction::BitAnd:
        return AggregateFunction::BitAnd;
    case ExprFunction::BitOr:
        return AggregateFunction::BitOr;
    case ExprFunction::BitXor:
        return AggregateFunction::BitXor;
    case ExprFunction::Identity:
    case ExprFunction::Soundex:
    case ExprFunction::Gbk:
        return std::nullopt;
    }
    return std::nullopt;
}
}

Result<std::optional<MeasureBinding>, StatisticalPlanError>
bind_statistical_measure(Memory memory,
                         const EntityDescriptor& descriptor,
                         std::size_t owner,
                         std::span<const String> path,
                         std::string_view alias,
                         const Expr& root) {
    using Response = Result<std::optional<MeasureBinding>, StatisticalPlanError>;
    const Expr* expression = &root;
    std::size_t depth = 0;
    while (expression->kind == Expr::Kind::Function &&
           expression->function_kind == ExprFunction::Identity) {
        if (depth >= 64 || expression->args.size() != 1) {
            return invalid<std::optional<MeasureBinding>>(
                memory, "aggregate projection has malformed or oversized Identity wrappers");
        }
        expression = &expression->args.front();
        ++depth;
    }
    if (expression->kind != Expr::Kind::Function) {
        return Response::ok(memory, std::nullopt);
    }
    auto function = aggregate_function(expression->function_kind);
    if (!function) {
        return Response::ok(memory, std::nullopt);
    }
    auto trimmed = alias;
    trim(trimmed);
    if (trimmed.empty()) {
        return invalid<std::optional<MeasureBinding>>(
            memory, "statistical measure alias must not be empty");
    }
    if (*function == AggregateFunction::Count && expression->args.empty()) {
        auto aggregate = Aggregate::count(memory, alias);
        return Response::ok(memory,
                            std::optional<MeasureBinding>(std::in_place,
                                                          std::allocator_arg,
                                                          Allocator(memory),
                                                          owner,
                                                          aggregate,
                                                          path,
                                                          nullptr,
                                                          std::nullopt,
                                                          DataType::I64));
    }
    if (expression->args.size() != 1) {
        return invalid<std::optional<MeasureBinding>>(
            memory, "aggregate projection expects exactly one scalar operand");
    }
    const auto& operand = expression->args.front();
    auto input = scalar(memory, descriptor, operand, depth + 1);
    if (!input) {
        return Response::err(memory, std::move(input).error());
    }
    const auto type = input.value().type;
    switch (*function) {
    case AggregateFunction::Sum:
    case AggregateFunction::Avg:
    case AggregateFunction::Stddev:
    case AggregateFunction::StddevPop:
    case AggregateFunction::VarSamp:
    case AggregateFunction::VarPop:
        if (type != DataType::I64 && type != DataType::U64 && type != DataType::F64 &&
            type != DataType::Decimal) {
            return invalid<std::optional<MeasureBinding>>(
                memory, "numeric aggregate requires a numeric scalar operand");
        }
        break;
    case AggregateFunction::BitAnd:
    case AggregateFunction::BitOr:
    case AggregateFunction::BitXor:
        if (type != DataType::I64 && type != DataType::U64) {
            return invalid<std::optional<MeasureBinding>>(
                memory, "bitwise aggregate requires an integer field or scalar operand");
        }
        break;
    case AggregateFunction::Min:
    case AggregateFunction::Max:
        if (type == DataType::Bool || type == DataType::Json) {
            return invalid<std::optional<MeasureBinding>>(
                memory, "ordered aggregate requires an ordered scalar operand");
        }
        break;
    default:
        break;
    }
    Aggregate aggregate(
        std::allocator_arg, Allocator(memory), *function, input.value().field.value_or("*"), alias);
    return Response::ok(memory,
                        std::optional<MeasureBinding>(std::in_place,
                                                      std::allocator_arg,
                                                      Allocator(memory),
                                                      owner,
                                                      aggregate,
                                                      path,
                                                      &operand,
                                                      input.value().field,
                                                      type));
}
}
