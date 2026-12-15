#pragma once
#include <teaql/core/request.hpp>

namespace teaql::request {
// Only the top-level conjunction is split. Nested Boolean groups and
// independent subqueries retain their original meaning and allocation owner.
inline std::optional<Expr>
criteria_alternatives_excluding_version(Memory destination, const std::optional<Expr>& filter) {
    if (!filter) {
        return {};
    }
    auto version = [](const Expr& criterion) {
        switch (criterion.kind) {
        case Expr::Kind::Binary:
        case Expr::Kind::Between:
        case Expr::Kind::IsNull:
        case Expr::Kind::IsNotNull:
            return !criterion.args.empty() && criterion.args.front().kind == Expr::Kind::Column &&
                   criterion.args.front().name == "version";
        default:
            return false;
        }
    };
    Expr alternatives(destination, Expr::Kind::Or);
    const auto compare_parameters = [&]() {
        if (filter->kind == Expr::Kind::And) {
            for (const auto& part : filter->args) {
                if (!version(part)) {
                    alternatives.args.emplace_back(part.clone(destination));
                }
            }
            return;
        }
        if (!version(*filter)) {
            alternatives.args.emplace_back(filter->clone(destination));
        }
    };
    compare_parameters();
    if (alternatives.args.empty()) {
        return {};
    }
    if (alternatives.args.size() == 1) {
        return std::move(alternatives.args.front());
    }
    return alternatives;
}
}
