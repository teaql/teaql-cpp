#pragma once
#include <teaql/sql/types.hpp>

namespace teaql::detail {
Expr bind_having(Memory, const SelectQuery&, const Expr&);
Expr bind_statistical_order(Memory, const SelectQuery&, const Expr&);
bool requires_fresh_compilation(Memory, const SelectQuery&);
const Expr* grouping_projection(Memory, const SelectQuery&, std::string_view);
}
