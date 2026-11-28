#include <array>
#include <cstddef>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import teaql_core;

using namespace teaql;
static_assert(std::is_same_v<StatisticalPlan, core::aggregation_plan::StatisticalPlan>);
static_assert(std::is_same_v<DimensionBinding, aggregation_plan::DimensionBinding>);

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    std::array<std::byte, 65536> storage;
    std::pmr::monotonic_buffer_resource memory(
        storage.data(), storage.size(), std::pmr::null_memory_resource());
    EntityDescriptor descriptor(std::allocator_arg, Allocator(&memory), "Owner");
    descriptor.property("id", DataType::I64).id();
    descriptor.property("amount", DataType::Decimal, "Legacy Amount");
    SelectQuery query(std::allocator_arg, Allocator(&memory), "Owner");
    query.group_by_expr("key", Expr::identity(Expr::column(&memory, "id")));
    NamedExpr measure(std::allocator_arg,
                      Allocator(&memory),
                      "total",
                      Expr::sum_expr(Expr::column(&memory, "amount")));
    query.aggregate_expression(measure);
    auto plan = core::StatisticalPlan::build(&memory, query, [&](std::string_view) {
        return &descriptor;
    });
    if (!plan || plan.value().layers.size() != 1 || plan.value().dimensions.size() != 1 ||
        plan.value().measures.size() != 1 ||
        plan.value().measures[0].input_type != DataType::Decimal ||
        plan.value().measures[0].input_field != "amount" || !query.requires_statistical_plan()) {
        return 1;
    }
    auto source = core::aggregation_plan::grouping_expression_source(
        &memory, descriptor, *plan.value().dimensions[0].expression);
    if (!source || source.value().field != "id") {
        return 2;
    }
    auto graph = core::statistical_query_graph(&memory, query);
    auto nested = core::has_nested_statistics(&memory, query);
    if (!graph || graph.value().size() != 1 || !nested || nested.value()) {
        return 3;
    }
    return 0;
}
