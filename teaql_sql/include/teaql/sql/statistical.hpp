#pragma once
#include <teaql/core/aggregation_plan.hpp>
#include <teaql/sql/dialect.hpp>

namespace teaql {
// Compilation never executes a population or authorizes it. Context/data-service
// preparation remains a separate runtime responsibility.
CompiledQuery
compile_statistical_plan(Memory destination, const SqlDialect&, const StatisticalPlan&);
Result<Vector<CompactRow>, String>
decode_statistical_rows(Memory destination, const StatisticalPlan&, Vector<CompactRow>);
}

namespace teaql::sql::statistical {
using ::teaql::compile_statistical_plan;
using ::teaql::decode_statistical_rows;
}
