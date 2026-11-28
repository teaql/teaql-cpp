#pragma once
#include <teaql/core/query.hpp>
#include <teaql/core/result.hpp>
#include <teaql/memory/function_ref.hpp>

namespace teaql {
struct StatisticalPlanError {
    using allocator_type = Allocator;
    String message;

    StatisticalPlanError(std::allocator_arg_t, Allocator a, std::string_view text)
        : message(text, a.resource()) {}

    StatisticalPlanError(std::allocator_arg_t, Allocator a, const StatisticalPlanError& other)
        : StatisticalPlanError(std::allocator_arg, a, other.message) {}

    StatisticalPlanError(std::allocator_arg_t, Allocator a, StatisticalPlanError&& other)
        : StatisticalPlanError(detail::move_to(a.resource(), std::move(other))) {}

    StatisticalPlanError(StatisticalPlanError&&) noexcept = default;

    StatisticalPlanError& operator=(StatisticalPlanError&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return message.get_allocator().resource();
    }

    String to_string(Memory destination) const {
        return String(message, destination);
    }

    bool operator==(const StatisticalPlanError&) const = default;
};

struct RollupEdge {
    using allocator_type = Allocator;
    std::size_t source_layer;
    String source_field, target_field;

    RollupEdge(std::allocator_arg_t, Allocator, std::size_t, std::string_view, std::string_view);
    RollupEdge(std::allocator_arg_t, Allocator, const RollupEdge&);

    RollupEdge(std::allocator_arg_t, Allocator a, RollupEdge&& other)
        : RollupEdge(detail::move_to(a.resource(), std::move(other))) {}

    RollupEdge(RollupEdge&&) noexcept = default;

    RollupEdge& operator=(RollupEdge&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return source_field.get_allocator().resource();
    }

    bool operator==(const RollupEdge&) const = default;
};

struct StatisticalLayer {
    using allocator_type = Allocator;
    EntityDescriptor descriptor;
    SelectQuery request;
    std::optional<RollupEdge> incoming;
    Vector<String> output_path;
    String identity_field;

    StatisticalLayer(std::allocator_arg_t,
                     Allocator,
                     const EntityDescriptor&,
                     const SelectQuery&,
                     const std::optional<RollupEdge>&,
                     std::span<const String>,
                     std::string_view);
    StatisticalLayer(std::allocator_arg_t, Allocator, const StatisticalLayer&);

    StatisticalLayer(std::allocator_arg_t, Allocator a, StatisticalLayer&& other)
        : StatisticalLayer(detail::move_to(a.resource(), std::move(other))) {}

    StatisticalLayer(StatisticalLayer&&) noexcept = default;

    StatisticalLayer& operator=(StatisticalLayer&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return identity_field.get_allocator().resource();
    }

    bool operator==(const StatisticalLayer&) const = default;
};

struct DimensionBinding {
    using allocator_type = Allocator;
    std::size_t owner_layer;
    String field;
    Vector<String> output_path;
    std::optional<Expr> expression;
    DataType result_type;

    DimensionBinding(std::allocator_arg_t,
                     Allocator,
                     std::size_t,
                     std::string_view,
                     std::span<const String>,
                     const Expr*,
                     DataType);
    DimensionBinding(std::allocator_arg_t, Allocator, const DimensionBinding&);

    DimensionBinding(std::allocator_arg_t, Allocator a, DimensionBinding&& other)
        : DimensionBinding(detail::move_to(a.resource(), std::move(other))) {}

    DimensionBinding(DimensionBinding&&) noexcept = default;

    DimensionBinding& operator=(DimensionBinding&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return field.get_allocator().resource();
    }

    bool operator==(const DimensionBinding&) const = default;
};

struct MeasureBinding {
    using allocator_type = Allocator;
    std::size_t owner_layer;
    Aggregate aggregate;
    Vector<String> output_path;
    std::optional<Expr> operand;
    std::optional<String> input_field;
    DataType input_type;

    MeasureBinding(std::allocator_arg_t,
                   Allocator,
                   std::size_t,
                   const Aggregate&,
                   std::span<const String>,
                   const Expr*,
                   std::optional<std::string_view>,
                   DataType);
    MeasureBinding(std::allocator_arg_t, Allocator, const MeasureBinding&);

    MeasureBinding(std::allocator_arg_t, Allocator a, MeasureBinding&& other)
        : MeasureBinding(detail::move_to(a.resource(), std::move(other))) {}

    MeasureBinding(MeasureBinding&&) noexcept = default;

    MeasureBinding& operator=(MeasureBinding&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return aggregate.memory_resource();
    }

    bool all_rows() const {
        return !operand && !input_field;
    }

    bool operator==(const MeasureBinding&) const = default;
};

// A logical snapshot, independent of Context services and SQL. Every nested
// allocation uses destination; cloning into another lifetime is explicit.
struct StatisticalPlan {
    using allocator_type = Allocator;
    Vector<StatisticalLayer> layers;
    Vector<DimensionBinding> dimensions;
    Vector<MeasureBinding> measures;

    StatisticalPlan(std::allocator_arg_t, Allocator);
    StatisticalPlan(std::allocator_arg_t, Allocator, const StatisticalPlan&);

    StatisticalPlan(std::allocator_arg_t, Allocator a, StatisticalPlan&& other)
        : StatisticalPlan(detail::move_to(a.resource(), std::move(other))) {}

    StatisticalPlan(StatisticalPlan&&) noexcept = default;

    StatisticalPlan& operator=(StatisticalPlan&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return layers.get_allocator().resource();
    }

    StatisticalPlan clone(Memory destination) const;

    static Result<StatisticalPlan, StatisticalPlanError>
    build(Memory destination,
          const SelectQuery&,
          FunctionRef<const EntityDescriptor*(std::string_view)> lookup);

    template <class Lookup>
        requires(!std::same_as<std::remove_cvref_t<Lookup>,
                               FunctionRef<const EntityDescriptor*(std::string_view)>>)
    static Result<StatisticalPlan, StatisticalPlanError>
    build(Memory destination, const SelectQuery& query, Lookup&& lookup) {
        return build(
            destination, query, FunctionRef<const EntityDescriptor*(std::string_view)>(lookup));
    }

    bool operator==(const StatisticalPlan&) const = default;
};

struct GroupingExpressionSource {
    using allocator_type = Allocator;
    String field;
    DataType result_type;

    GroupingExpressionSource(std::allocator_arg_t,
                             Allocator a,
                             std::string_view field,
                             DataType result_type)
        : field(field, a.resource()), result_type(result_type) {}

    GroupingExpressionSource(std::allocator_arg_t,
                             Allocator a,
                             const GroupingExpressionSource& other)
        : GroupingExpressionSource(std::allocator_arg, a, other.field, other.result_type) {}

    GroupingExpressionSource(std::allocator_arg_t, Allocator a, GroupingExpressionSource&& other)
        : GroupingExpressionSource(detail::move_to(a.resource(), std::move(other))) {}

    GroupingExpressionSource(GroupingExpressionSource&&) noexcept = default;

    GroupingExpressionSource& operator=(GroupingExpressionSource&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return field.get_allocator().resource();
    }

    bool operator==(const GroupingExpressionSource&) const = default;
};

// The vector is destination-owned; its elements borrow the original requests.
Result<Vector<const SelectQuery*>, StatisticalPlanError>
statistical_query_graph(Memory destination, const SelectQuery&);
Result<bool, StatisticalPlanError> has_nested_statistics(Memory destination, const SelectQuery&);
Result<GroupingExpressionSource, StatisticalPlanError>
grouping_expression_source(Memory destination, const EntityDescriptor&, const Expr&);
}

namespace teaql::aggregation_plan {
using ::teaql::StatisticalPlan;
using ::teaql::StatisticalLayer;
using ::teaql::RollupEdge;
using ::teaql::DimensionBinding;
using ::teaql::MeasureBinding;
using ::teaql::StatisticalPlanError;
using ::teaql::GroupingExpressionSource;
using ::teaql::statistical_query_graph;
using ::teaql::has_nested_statistics;
using ::teaql::grouping_expression_source;
}
