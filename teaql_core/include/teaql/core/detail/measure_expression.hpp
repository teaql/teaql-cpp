#pragma once
#include <teaql/core/aggregation_plan.hpp>

namespace teaql::detail {
Result<std::optional<MeasureBinding>, StatisticalPlanError>
bind_statistical_measure(Memory,
                         const EntityDescriptor&,
                         std::size_t,
                         std::span<const String>,
                         std::string_view,
                         const Expr&);
}
