#pragma once
#include <teaql/runtime/detail/data_service/entity_service.hpp>
#include <teaql/runtime/operation_observation.hpp>

namespace teaql::detail {
template <class Value, class E>
class DiagnosticQueryOperation {
public:
    using allocator_type = Allocator;
    using Output = Result<Value, DataServiceError<typename E::Error>>;
    using Operation = AsyncOperation<Output>;
    using Execute = Operation& (*)(const EntityDataService<E>&,
                                   const SelectQuery&,
                                   std::span<const RelationAggregate>);

    DiagnosticQueryOperation(std::allocator_arg_t,
                             Allocator a,
                             const EntityDataService<E>& service,
                             const SelectQuery& query,
                             const SelectQuery& source,
                             std::span<const RelationAggregate> aggregates,
                             Execute execute)
        : service_(std::allocator_arg, a, service), query_(std::allocator_arg, a, query),
          source_(std::allocator_arg, a, source),
          aggregates_(aggregates.begin(), aggregates.end(), a.resource()), execute_(execute) {}

    std::optional<Output> poll(WakeSignal& wake) {
        auto r = service_.memory_resource();
        if (!child_) {
            const auto& context_service = EntityDataServiceAccess::context_service(service_);
            if (!aggregates_.empty() && context_service.metadata.capture_execution_metadata()) {
                // Diagnostic aggregate children belong to this execution poll.
                for (const auto& aggregate : aggregates_) {
                    source_.child_enhancements.emplace_back(aggregate.query);
                }
            }
            auto scoped = EntityDataServiceAccess::query_scoped(service_, query_, source_);
            if (!scoped) {
                return Output::err(
                    r, DataServiceError<typename E::Error>::runtime(r, std::move(scoped).error()));
            }
            service_ = std::move(scoped).value();
            auto& work = execute_(service_, query_, aggregates_);
            child_ = &EntityDataServiceAccess::context_service(service_)
                          .metadata.context()
                          .observe_data_service_request_in_context(wake, service_.entity(), work);
        }
        forwarding_.attach(child_->wake_signal(), wake);
        if (!child_->poll()) {
            return {};
        }
        forwarding_.reset();
        return child_->take_result();
    }

    void finish_and_wait() noexcept {
        forwarding_.reset();
    }

    void cancel_and_wait() noexcept {
        forwarding_.reset();
        if (child_) {
            child_->cancel();
        }
    }

    void cancel_and_wait(WakeSignal& wake) noexcept {
        if (child_) {
            child_->cancel_in_context(wake);
        }
        forwarding_.reset();
    }

private:
    EntityDataService<E> service_;
    SelectQuery query_, source_;
    Vector<RelationAggregate> aggregates_;
    Execute execute_;
    Operation* child_ = nullptr;
    WakeSignal::Forward forwarding_;
};

template <class Value, class E>
auto& execute_scoped_purposed_query(const EntityDataService<E>& service,
                                    const PurposedSelectQuery& query,
                                    std::span<const RelationAggregate> aggregates,
                                    typename DiagnosticQueryOperation<Value, E>::Execute execute) {
    using State = DiagnosticQueryOperation<Value, E>;
    auto r = service.memory_resource();
    auto* diagnostic = EntityDataServiceAccess::diagnostic_source(query);
    auto source = clone_in(r, diagnostic ? *diagnostic : query.as_query());
    return make_operation<typename State::Output, State>(
        r, service, query.as_query(), source, aggregates, execute);
}

template <class Value, class E>
auto& execute_purposed_query(const EntityDataService<E>& service,
                             const PurposedSelectQuery& query,
                             std::span<const RelationAggregate> aggregates,
                             typename DiagnosticQueryOperation<Value, E>::Execute execute) {
    using State = DiagnosticQueryOperation<Value, E>;
    const auto& user_context = EntityDataServiceAccess::context_service(service).metadata.context();
    if (auto* source = EntityDataServiceAccess::diagnostic_source(query)) {
        return make_operation<typename State::Output, State>(
            service.memory_resource(), service, query.as_query(), *source, aggregates, execute);
    }
    auto& work = execute(service, query.as_query(), aggregates);
    return defer_query_request_observation(user_context, service.entity(), work);
}
}
