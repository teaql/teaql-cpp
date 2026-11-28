#pragma once
#include <teaql/core/decimal.hpp>

namespace teaql::detail {
// Allocation-free form of the existing exact parser for native callbacks.
// Public callers retain Decimal::from_str_exact and its Context-owned errors.
std::optional<Decimal> parse_decimal_exact(std::string_view) noexcept;
}
