#pragma once
#include <teaql/sql/statistical.hpp>

namespace teaql::detail {
CompiledQuery compile_statistical_plan_with_metadata(Memory,
                                                     const SqlDialect&,
                                                     const StatisticalPlan&,
                                                     const CompilationMetadata&);
String
compile_statistical_plan_sql(Memory, const SqlDialect&, const StatisticalPlan&, SqlBindings&);
EntityDescriptor statistical_result_descriptor(Memory, const StatisticalPlan&);
Expr aggregate_expression(Memory, const Aggregate&);
}
