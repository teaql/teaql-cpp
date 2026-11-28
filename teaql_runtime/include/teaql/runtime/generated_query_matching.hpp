#pragma once
#include <teaql/core/request_matching.hpp>
#include <teaql/runtime/entity_query.hpp>

namespace teaql::detail {
// Generated adapters declare the allowed model family. Runtime owns capture,
// checked Context/domain admission and mutation of the destination request.
template <class Destination, class Source>
void require_matching_scope(const Destination& destination, const Source& source) {
    destination.requireCompatible(source);
    if (destination.memory_resource() != source.memory_resource()) {
        throw std::invalid_argument("Matching requires an explicit destination copy");
    }
}

template <Entity Model,
          class Executor,
          bool Purposed,
          class Result,
          class SourceExecutor,
          class SourceResult>
void match_query_criteria(EntityQuery<Model, Executor, Purposed, Result>& destination,
                          const EntityQuery<Model, SourceExecutor, false, SourceResult>& source) {
    require_matching_scope(destination, source);
    auto query = std::move(source.selection()).into_query();
    auto alternatives = request::criteria_alternatives_excluding_version(
        destination.memory_resource(), query.predicate);
    if (alternatives) {
        destination.andFilter(*alternatives);
    }
}

template <class Destination, Entity Model, class Executor, class Result>
Expr matching_query_membership(const Destination& destination,
                               const EntityQuery<Model, Executor, false, Result>& source) {
    require_matching_scope(destination, source);
    auto memory = destination.memory_resource();
    auto selection = source.selection();
    auto query = std::move(selection).into_query();
    auto descriptor = Model::entity_descriptor(memory);
    return Expr::in_subquery(memory, "id", descriptor, query, "id");
}

template <class Destination, class Source>
void match_query_ids(Destination& destination, const Source& source) {
    destination.andFilter(matching_query_membership(destination, source));
}

template <class Destination, std::ranges::input_range Sources, class Capture>
void match_query_alternatives(Destination& destination, Sources&& sources, Capture&& capture) {
    auto memory = destination.memory_resource();
    Expr alternatives(memory, Expr::Kind::Or);
    for (const auto& source : sources) {
        alternatives.args.emplace_back(std::invoke(capture, source));
    }
    if (!alternatives.args.empty()) {
        destination.andFilter(alternatives);
    }
}
}
