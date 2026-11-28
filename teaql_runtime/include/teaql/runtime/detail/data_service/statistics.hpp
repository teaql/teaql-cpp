#pragma once
#include <teaql/runtime/detail/data_service/entity_service.hpp>
#include <teaql/core/aggregation_plan.hpp>

namespace teaql {
template <class E>
Result<SelectQuery, RuntimeError>
EntityDataService<E>::prepare_statistical_layers(SelectQuery query) const {
    auto memory = memory_resource();
    using Output = Result<SelectQuery, RuntimeError>;
    std::size_t count = 1;
    auto prepared = prepare_statistical_children(query, count);
    if (!prepared) {
        return Output::err(memory, std::move(prepared).error());
    }
    return Output::ok(memory, std::move(query));
}

template <class E>
Result<SelectQuery, RuntimeError>
EntityDataService<E>::prepare_nested_statistical_layers(SelectQuery query) const {
    auto memory = memory_resource();
    auto nested = has_nested_statistics(memory, query);
    if (!nested) {
        return Result<SelectQuery, RuntimeError>::err(
            memory, RuntimeError::graph(memory, nested.error().message));
    }
    if (nested.value()) {
        return prepare_statistical_layers(std::move(query));
    }
    return Result<SelectQuery, RuntimeError>::ok(memory, std::move(query));
}

template <class E>
RuntimeHookResult EntityDataService<E>::prepare_statistical_children(SelectQuery& parent,
                                                                     std::size_t& count) const {
    auto memory = memory_resource();
    auto required = context().require_entity(parent.entity);
    if (!required) {
        return RuntimeHookResult::err(memory, std::move(required).error());
    }
    const auto& descriptor = required.value().get();
    const auto* prepared_scope = parent.request_scope();
    if (!prepared_scope) {
        return RuntimeHookResult::err(
            memory, RuntimeError::graph(memory, "statistics requires a prepared request scope"));
    }
    auto scope = detail::clone_in(memory, *prepared_scope);
    if (parent.predicate) {
        auto prepared =
            prepare_statistical_memberships(*parent.predicate, descriptor, scope, count, 0);
        if (!prepared) {
            return prepared;
        }
    }
    // Every membership participating in this statement needs its own admission.
    // The locked source's filter-only traversal omits these supported locations.
    if (parent.having_predicate) {
        auto prepared =
            prepare_statistical_memberships(*parent.having_predicate, descriptor, scope, count, 0);
        if (!prepared) {
            return prepared;
        }
    }
    for (auto& projection : parent.expr_projection) {
        auto prepared =
            prepare_statistical_memberships(projection.expr, descriptor, scope, count, 0);
        if (!prepared) {
            return prepared;
        }
    }
    for (auto& order : parent.order_by) {
        if (order.expr) {
            auto prepared =
                prepare_statistical_memberships(*order.expr, descriptor, scope, count, 0);
            if (!prepared) {
                return prepared;
            }
        }
    }
    for (auto& group : parent.object_group_bys) {
        if (++count > 64) {
            return RuntimeHookResult::err(
                memory, RuntimeError::graph(memory, "statistical plan exceeds 64 layers"));
        }
        const auto* relation = descriptor.relation_by_name(group.property_name);
        if (!relation) {
            return RuntimeHookResult::err(
                memory,
                RuntimeError::missing_relation(memory, descriptor.name, group.property_name));
        }
        auto target_result = context().require_entity(relation->target_entity);
        if (!target_result) {
            return RuntimeHookResult::err(memory, std::move(target_result).error());
        }
        const auto& target = target_result.value().get();
        if (relation->many || group.storage_field != relation->local_key ||
            group.query.entity != target.name) {
            return RuntimeHookResult::err(
                memory,
                RuntimeError::graph(memory, "statistics requires a matching to-one relation"));
        }
        if (descriptor.data_service != target.data_service) {
            return RuntimeHookResult::err(
                memory,
                RuntimeError::graph(memory,
                                    "statistical SQL populations must use the same data service"));
        }
        auto operation = group.operation
                             ? detail::clone_in(memory, *group.operation)
                             : QueryOperation::framework(memory, QueryOperationKind::Aggregate);
        if (!group.operation) {
            operation.with_relation(group.property_name);
        }
        auto intermediate = scope.derive_operation(target.name, operation);
        auto child_scope = intermediate.derive_child(
            target.name,
            group.query.comment_text ? std::optional<std::string_view>(*group.query.comment_text)
                                     : std::nullopt);
        if (!child_scope) {
            return RuntimeHookResult::err(
                memory, RuntimeError::request_intent(memory, child_scope.error()));
        }
        auto service = scoped_data_service(target.name);
        service.request_scope_.emplace(child_scope.value());
        auto intent = QueryIntent::create(
            memory, child_scope.value().comment(), child_scope.value().purpose());
        if (!intent) {
            return RuntimeHookResult::err(memory,
                                          RuntimeError::request_intent(memory, intent.error()));
        }
        service.with_query_intent(intent.value());
        auto query = group.query.clone(memory);
        query.clear_request_scope();
        auto prepared = service.prepare_select_query(query);
        if (!prepared) {
            return RuntimeHookResult::err(memory, std::move(prepared).error());
        }
        group.query = std::move(prepared).value();
        if (group.query.entity != target.name) {
            return RuntimeHookResult::err(
                memory,
                RuntimeError::graph(memory, "policy changed the statistics relation target"));
        }
        auto result = service.prepare_statistical_children(group.query, count);
        if (!result) {
            return result;
        }
    }
    return RuntimeHookResult::ok(memory, {});
}

template <class E>
RuntimeHookResult
EntityDataService<E>::prepare_statistical_memberships(Expr& expression,
                                                      const EntityDescriptor& owner,
                                                      const QueryRequestScope& scope,
                                                      std::size_t& count,
                                                      std::size_t depth) const {
    auto memory = memory_resource();
    if (depth > 64) {
        return RuntimeHookResult::err(
            memory,
            RuntimeError::graph(memory, "statistical membership expression exceeds 64 levels"));
    }
    if (expression.kind != Expr::Kind::SubQuery) {
        for (auto& argument : expression.args) {
            auto result = prepare_statistical_memberships(argument, owner, scope, count, depth + 1);
            if (!result) {
                return result;
            }
        }
        return RuntimeHookResult::ok(memory, {});
    }
    if (expression.args.size() != 1 || !expression.subquery_data) {
        return RuntimeHookResult::err(
            memory, RuntimeError::graph(memory, "malformed statistical subquery expression"));
    }
    auto result =
        prepare_statistical_memberships(expression.args.front(), owner, scope, count, depth + 1);
    if (!result) {
        return result;
    }
    if (++count > 64) {
        return RuntimeHookResult::err(
            memory, RuntimeError::graph(memory, "statistical plan exceeds 64 layers"));
    }
    auto& child = *expression.subquery_data;
    auto required = context().require_entity(child.query.entity);
    if (!required) {
        return RuntimeHookResult::err(memory, std::move(required).error());
    }
    const auto& target = required.value().get();
    if (child.entity.name != target.name || owner.data_service != target.data_service) {
        return RuntimeHookResult::err(
            memory,
            RuntimeError::graph(
                memory, "statistical membership requires a matching entity and data service"));
    }
    auto parent_scope = detail::clone_in(memory, scope);
    if (child.query.has_aggregate_projection() || !child.query.object_group_bys.empty() ||
        !child.query.group_by_fields.empty()) {
        parent_scope = scope.derive_operation(
            target.name, QueryOperation::framework(memory, QueryOperationKind::Aggregate));
    }
    auto child_scope = parent_scope.derive_child(
        target.name,
        child.query.comment_text ? std::optional<std::string_view>(*child.query.comment_text)
                                 : std::nullopt);
    if (!child_scope) {
        return RuntimeHookResult::err(memory,
                                      RuntimeError::request_intent(memory, child_scope.error()));
    }
    auto service = scoped_data_service(target.name);
    service.request_scope_.emplace(child_scope.value());
    auto intent =
        QueryIntent::create(memory, child_scope.value().comment(), child_scope.value().purpose());
    if (!intent) {
        return RuntimeHookResult::err(memory, RuntimeError::request_intent(memory, intent.error()));
    }
    service.with_query_intent(intent.value());
    auto query = child.query.clone(memory);
    query.clear_request_scope();
    auto prepared = service.prepare_select_query(query);
    if (!prepared) {
        return RuntimeHookResult::err(memory, std::move(prepared).error());
    }
    if (prepared.value().entity != target.name) {
        return RuntimeHookResult::err(
            memory,
            RuntimeError::graph(memory, "policy changed the statistical membership target"));
    }
    result = service.prepare_statistical_children(prepared.value(), count);
    if (!result) {
        return result;
    }
    auto replacement = detail::make_box<SubQueryExpr>(memory, target, prepared.value());
    expression.subquery_data = std::move(replacement);
    return RuntimeHookResult::ok(memory, {});
}
}
