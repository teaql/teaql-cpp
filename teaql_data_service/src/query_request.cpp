#include <teaql/data_service/types.hpp>

namespace teaql {
QueryRequest::QueryRequest(std::allocator_arg_t,
                           Allocator allocator,
                           const SelectQuery& body,
                           const QueryIntent& request_intent,
                           bool debug,
                           bool metadata)
    : query(std::allocator_arg, allocator, (request_intent.require_valid(), body)),
      trace_chain(body.trace_chain, allocator.resource()),
      intent(std::allocator_arg, allocator, request_intent), capture_debug_query(debug),
      capture_execution_metadata(metadata) {
    const auto* previous = query.request_scope();
    auto scope = previous && previous->intent() == intent
                     ? *previous
                     : QueryRequestScope::root(memory_resource(), query.entity, intent);
    query.with_request_scope(scope);
}

QueryRequestScope QueryRequest::request_scope() const {
    if (const auto* scope = query.request_scope()) {
        return *scope;
    }
    return QueryRequestScope::root(memory_resource(), query.entity, intent);
}

TraceChain QueryRequest::business_trace_chain() const {
    return request_scope().trace_chain();
}

QueryRequest QueryRequest::clone_with_body(const SelectQuery& body) const {
    auto replacement = body.clone(memory_resource());
    replacement.with_request_scope(request_scope());
    QueryRequest result(std::allocator_arg,
                        Allocator(memory_resource()),
                        replacement,
                        intent,
                        capture_debug_query,
                        capture_execution_metadata);
    result.trace_chain = TraceChain(trace_chain, memory_resource());
    return result;
}

Result<QueryRequest, QueryScopeOwnerMismatch>
QueryRequest::with_query(const SelectQuery& body) const {
    using Output = Result<QueryRequest, QueryScopeOwnerMismatch>;
    if (const auto* previous = body.request_scope();
        previous && previous->root_request() != request_scope().root_request()) {
        return Output::err(memory_resource(), QueryScopeOwnerMismatch{});
    }
    return Output::ok(memory_resource(), clone_with_body(body));
}

QueryRequest QueryRequest::derive_operation(const SelectQuery& body,
                                            const QueryOperation& operation) const {
    auto scope = request_scope().derive_operation(body.entity, operation);
    auto result = clone_with_body(body);
    result.query.with_request_scope(scope);
    return result;
}

Result<QueryRequest, RequestIntentError>
QueryRequest::derive(const SelectQuery& body,
                     std::string_view relation,
                     const std::optional<QueryOperation>& supplied_operation) const {
    auto resource = memory_resource();
    using Output = Result<QueryRequest, RequestIntentError>;
    auto operation = supplied_operation
                         ? detail::clone_in(resource, *supplied_operation)
                         : QueryOperation::framework(resource, QueryOperationKind::RelationSelect);
    if (!supplied_operation) {
        operation.with_relation(relation);
    }
    auto parent = request_scope().derive_operation(query.entity, operation);
    auto scope = parent.derive_child(
        body.entity,
        body.comment_text ? std::optional<std::string_view>(*body.comment_text) : std::nullopt);
    if (!scope) {
        return Output::err(resource, std::move(scope).error());
    }
    auto result = clone_with_body(body);
    result.query.with_request_scope(scope.value());
    String path(query.entity, resource);
    path += '.';
    path += relation;
    result.trace_chain.emplace_back(TraceKind::Relation, relation, path);
    return Output::ok(resource, std::move(result));
}
}
