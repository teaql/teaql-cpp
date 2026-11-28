#include <teaql/sql/detail/having.hpp>
#include <teaql/sql/detail/statistical.hpp>

namespace teaql::detail {
namespace {
[[noreturn]] void invalid(Memory memory, std::string_view reason) {
    throw SqlCompileError(std::allocator_arg,
                          Allocator(memory),
                          SqlCompileError::Code::InvalidFunctionArguments,
                          reason);
}

const Expr& identity_operand(Memory memory, const Expr& expression) {
    const auto* current = &expression;
    for (unsigned depth = 0; depth < 64; ++depth) {
        if (current->kind != Expr::Kind::Function ||
            current->function_kind != ExprFunction::Identity) {
            return *current;
        }
        if (current->args.size() != 1) {
            invalid(memory, "IDENTITY expects exactly one argument");
        }
        current = &current->args.front();
    }
    invalid(memory, "statistical order expression exceeds depth limit");
}

bool nested_requires_fresh_compilation(Memory memory, const Expr& expression) {
    if (expression.kind == Expr::Kind::SubQuery && expression.subquery_data &&
        requires_fresh_compilation(memory, expression.subquery_data->query)) {
        return true;
    }
    if (expression.kind == Expr::Kind::Column || expression.kind == Expr::Kind::Value ||
        expression.kind == Expr::Kind::LikePattern) {
        return false;
    }
    for (const auto& argument : expression.args) {
        if (nested_requires_fresh_compilation(memory, argument)) {
            return true;
        }
    }
    return false;
}
}

const Expr* grouping_projection(Memory memory, const SelectQuery& query, std::string_view field) {
    const Expr* result = nullptr;
    for (const auto& aggregate : query.aggregates) {
        if (aggregate.alias == field) {
            String reason("ambiguous grouping result alias: ", memory);
            reason.append(field);
            invalid(memory, reason);
        }
    }
    for (const auto& projection : query.expr_projection) {
        if (projection.alias == field) {
            if (result) {
                String reason("ambiguous grouping result alias: ", memory);
                reason.append(field);
                invalid(memory, reason);
            }
            result = &projection.expr;
        }
    }
    return result;
}

Expr bind_having(Memory memory, const SelectQuery& query, const Expr& expression) {
    if (expression.kind == Expr::Kind::Column) {
        const Aggregate* aggregate = nullptr;
        const NamedExpr* projection = nullptr;
        unsigned matches = 0;
        for (const auto& item : query.aggregates) {
            if (item.alias == expression.name) {
                aggregate = &item;
                ++matches;
            }
        }
        for (const auto& item : query.expr_projection) {
            if (item.alias == expression.name) {
                projection = &item;
                ++matches;
            }
        }
        if (matches > 1) {
            String reason("ambiguous HAVING result alias: ", memory);
            reason.append(expression.name);
            invalid(memory, reason);
        }
        if (aggregate) {
            return aggregate_expression(memory, *aggregate);
        }
        if (projection) {
            return projection->expr.clone(memory);
        }
        return expression.clone(memory);
    }
    if (expression.kind == Expr::Kind::Value || expression.kind == Expr::Kind::LikePattern ||
        (expression.kind == Expr::Kind::Function &&
         expression.function_kind != ExprFunction::Identity &&
         expression.function_kind != ExprFunction::Soundex &&
         expression.function_kind != ExprFunction::Gbk)) {
        return expression.clone(memory);
    }
    auto result = expression.clone(memory);
    result.args.clear();
    for (const auto& argument : expression.args) {
        result.args.emplace_back(bind_having(memory, query, argument));
    }
    return result;
}

Expr bind_statistical_order(Memory memory, const SelectQuery& query, const Expr& expression) {
    const auto& key = identity_operand(memory, expression);
    const Expr* gbk_key = nullptr;
    if (key.kind == Expr::Kind::Function && key.function_kind == ExprFunction::Gbk) {
        if (key.args.size() != 1) {
            invalid(memory, "GBK expects exactly one argument");
        }
        gbk_key = &identity_operand(memory, key.args.front());
    }
    std::optional<Expr> selected;
    auto consider = [&](std::string_view alias, const Expr& candidate) {
        const auto& candidate_key = identity_operand(memory, candidate);
        const bool direct =
            (key.kind == Expr::Kind::Column && key.name == alias) || key == candidate_key;
        const bool modifier =
            gbk_key && ((gbk_key->kind == Expr::Kind::Column && gbk_key->name == alias) ||
                        *gbk_key == candidate_key);
        if (direct || modifier) {
            if (selected) {
                invalid(memory, "ambiguous statistical order expression");
            }
            selected.emplace(direct ? candidate.clone(memory) : Expr::gbk(candidate));
        }
    };
    for (const auto& field : query.group_by_fields) {
        bool projected = false;
        for (const auto& projection : query.expr_projection) {
            projected |= projection.alias == field;
        }
        if (!projected) {
            consider(field, Expr::column(memory, field));
        }
    }
    for (const auto& projection : query.expr_projection) {
        consider(projection.alias, projection.expr);
    }
    for (const auto& aggregate : query.aggregates) {
        consider(aggregate.alias, aggregate_expression(memory, aggregate));
    }
    if (!selected) {
        invalid(memory, "order expression is not a selected statistical result");
    }
    return std::move(*selected);
}

bool requires_fresh_compilation(Memory memory, const SelectQuery& query) {
    if (query.having_predicate &&
        bind_having(memory, query, *query.having_predicate) != *query.having_predicate) {
        return true;
    }
    if (!query.group_by_fields.empty() || !query.aggregates.empty()) {
        for (const auto& order : query.order_by) {
            auto expression =
                order.expr ? order.expr->clone(memory) : Expr::column(memory, order.field);
            if (bind_statistical_order(memory, query, expression) != expression) {
                return true;
            }
        }
    }
    if (query.predicate && nested_requires_fresh_compilation(memory, *query.predicate)) {
        return true;
    }
    if (query.having_predicate &&
        nested_requires_fresh_compilation(memory, *query.having_predicate)) {
        return true;
    }
    for (const auto& projection : query.expr_projection) {
        if (nested_requires_fresh_compilation(memory, projection.expr)) {
            return true;
        }
    }
    for (const auto& order : query.order_by) {
        if (order.expr && nested_requires_fresh_compilation(memory, *order.expr)) {
            return true;
        }
    }
    return false;
}
}
