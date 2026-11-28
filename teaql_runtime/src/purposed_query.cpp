#include <teaql/runtime/purposed_query.hpp>
#include <algorithm>

namespace teaql {
PurposedSelectQuery& PurposedSelectQuery::for_exact_count(std::string_view alias) {
    return for_exact_count_with_operation(
        alias, QueryOperation::framework(memory_resource(), QueryOperationKind::NamedCount));
}

PurposedSelectQuery&
PurposedSelectQuery::for_exact_count_with_operation(std::string_view alias,
                                                    const QueryOperation& operation) {
    if (!diagnostic_source_) {
        diagnostic_source_.emplace(std::allocator_arg, Allocator(memory_resource()), query_);
    }
    query_.projection.clear();
    query_.expr_projection.clear();
    query_.order_by.clear();
    query_.slice.reset();
    query_.relations.clear();
    query_.facets.clear();
    query_.relation_aggregates.clear();
    query_.aggregates.clear();
    query_.group_by_fields.clear();
    query_.object_group_bys.clear();
    query_.child_enhancements.clear();
    query_.partition_field.reset();
    query_.having_predicate.reset();
    if (const auto* scope = query_.request_scope()) {
        auto counted = scope->derive_operation(query_.entity, operation);
        query_.with_request_scope(counted);
    }
    query_.count(alias);
    return *this;
}

std::optional<std::pair<String, PurposedSelectQuery>>
PurposedSelectQuery::take_requested_list_count(const request::QueryOptions& options) {
    if (!options.page_count_operation) {
        return {};
    }
    auto resource = memory_resource();
    const auto& operation = *options.page_count_operation;
    String alias(operation.alias().value_or(request::COUNT_ALIAS), resource);
    auto is_marker = [&](const Aggregate& aggregate) {
        return aggregate.function == AggregateFunction::Count && aggregate.field == "*" &&
               aggregate.alias == alias;
    };
    if (!query_.group_by_fields.empty() || !query_.object_group_bys.empty() ||
        query_.having_predicate || query_.partition_field ||
        !std::any_of(query_.aggregates.begin(), query_.aggregates.end(), is_marker)) {
        return {};
    }
    auto count = detail::clone_in(resource, *this);
    count.with_facet_diagnostics(options);
    std::erase_if(count.query_.aggregates, is_marker);
    if (count.diagnostic_source_) {
        std::erase_if(count.diagnostic_source_->aggregates, is_marker);
    }
    count.for_exact_count_with_operation(alias, operation);
    std::erase_if(query_.aggregates, is_marker);
    return std::pair<String, PurposedSelectQuery>(std::move(alias), std::move(count));
}
}
