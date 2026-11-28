#pragma once
#include <teaql/data_service/executor.hpp>
#include <teaql/memory/function.hpp>

namespace teaql {
namespace detail {
template <class Inner, bool Enabled>
class GeneratedExecutorMetadataState : public Inner {
public:
    using Error = typename Inner::Error;
    using allocator_type = Allocator;
    using QueryMetadataObserver = ContextFunction<void(const ExecutionMetadata&)>;
    using Inner::Inner;

    GeneratedExecutorMetadataState(std::allocator_arg_t,
                                   Allocator a,
                                   const GeneratedExecutorMetadataState& other)
        : Inner(std::allocator_arg, a, static_cast<const Inner&>(other)),
          query_metadata_observer_(other.query_metadata_observer_) {
        if (query_metadata_observer_) {
            require_callback_domain(a.resource(), *query_metadata_observer_);
        }
    }

    GeneratedExecutorMetadataState(std::allocator_arg_t,
                                   Allocator a,
                                   const GeneratedExecutorMetadataState& other,
                                   QueryMetadataObserver observer)
        requires Enabled
        : GeneratedExecutorMetadataState(std::allocator_arg, a, other) {
        require_callback_domain(a.resource(), observer);
        query_metadata_observer_.emplace(std::move(observer));
    }

protected:
    static void require_callback_domain(Memory destination, const QueryMetadataObserver& observer) {
        auto& origin = detail::context_arena(observer.memory_resource());
        if (!origin.can_lend_to(detail::context_arena(destination))) {
            throw std::invalid_argument(
                "Query metadata callback requires an explicit destination copy");
        }
    }

    static void notify(const QueryMetadataObserver& observer,
                       const ExecutionMetadata& metadata) noexcept {
        try {
            observer(metadata);
        } catch (...) {
        }
    }

    std::optional<ExecutionObserver>
    combined_observer(Memory r, std::optional<ExecutionObserver> upstream) const {
        if (!query_metadata_observer_) {
            return upstream;
        }
        require_callback_domain(r, *query_metadata_observer_);
        return ExecutionObserver(std::allocator_arg,
                                 Allocator(r),
                                 [observer = *query_metadata_observer_,
                                  upstream = std::move(upstream)](ExecutionMetadata metadata) {
                                     notify(observer, metadata);
                                     if (upstream) {
                                         (*upstream)(std::move(metadata));
                                     }
                                 });
    }

    std::optional<QueryMetadataObserver> query_metadata_observer_;
};

template <class Inner,
          bool Enabled,
          bool HasStream = std::derived_from<Inner, StreamQueryExecutor<typename Inner::Error>>>
class GeneratedExecutorStreamObservation : public GeneratedExecutorMetadataState<Inner, Enabled> {
    using Base = GeneratedExecutorMetadataState<Inner, Enabled>;

public:
    using allocator_type = Allocator;
    using Base::Base;

    GeneratedExecutorStreamObservation(std::allocator_arg_t,
                                       Allocator a,
                                       const GeneratedExecutorStreamObservation& other)
        : Base(std::allocator_arg, a, static_cast<const Base&>(other)) {}
};

template <class Inner, bool Enabled>
class GeneratedExecutorStreamObservation<Inner, Enabled, true>
    : public GeneratedExecutorMetadataState<Inner, Enabled> {
    using Base = GeneratedExecutorMetadataState<Inner, Enabled>;

public:
    using Error = typename Inner::Error;
    using allocator_type = Allocator;
    using Base::Base;

    GeneratedExecutorStreamObservation(std::allocator_arg_t,
                                       Allocator a,
                                       const GeneratedExecutorStreamObservation& other)
        : Base(std::allocator_arg, a, static_cast<const Base&>(other)) {}

    QueryStream<Error>& query_stream(Memory r, QueryRequest request, std::size_t size) override {
        auto observer = this->combined_observer(r, {});
        if (observer) {
            return Inner::query_stream_observed(r, std::move(request), size, std::move(*observer));
        }
        return Inner::query_stream(r, std::move(request), size);
    }

    QueryStream<Error>& query_stream_observed(Memory r,
                                              QueryRequest request,
                                              std::size_t size,
                                              ExecutionObserver observer) override {
        auto combined = this->combined_observer(r, std::move(observer));
        return Inner::query_stream_observed(r, std::move(request), size, std::move(*combined));
    }

    QueryStream<Error>&
    query_stream_in_context(WakeSignal& wake,
                            Memory r,
                            QueryRequest request,
                            std::size_t size,
                            std::optional<ExecutionObserver> observer = {}) override {
        return Inner::query_stream_in_context(
            wake, r, std::move(request), size, this->combined_observer(r, std::move(observer)));
    }

    Result<QueryStream<Error>*, DynamicFieldError>
    query_stream_with_dynamic_fields(Memory r,
                                     QueryRequest request,
                                     std::size_t size,
                                     DynamicFieldStreamPlan plan,
                                     std::optional<ExecutionObserver> observer) override {
        return Inner::query_stream_with_dynamic_fields(
            r,
            std::move(request),
            size,
            std::move(plan),
            this->combined_observer(r, std::move(observer)));
    }

    Result<QueryStream<Error>*, DynamicFieldError> query_stream_with_dynamic_fields_in_context(
        WakeSignal& wake,
        Memory r,
        QueryRequest request,
        std::size_t size,
        DynamicFieldStreamPlan plan,
        std::optional<ExecutionObserver> observer) override {
        return Inner::query_stream_with_dynamic_fields_in_context(
            wake,
            r,
            std::move(request),
            size,
            std::move(plan),
            this->combined_observer(r, std::move(observer)));
    }
};
}

// Historical domains keep their query/mutation defaults. Current domains add
// trusted callback observation while retaining the existing stream/Tx SPIs.
template <class Inner, bool forward_query_observation = false>
class GeneratedServiceRuntimeExecutor
    : public detail::GeneratedExecutorStreamObservation<Inner, forward_query_observation> {
    using Base = detail::GeneratedExecutorStreamObservation<Inner, forward_query_observation>;

public:
    using Error = typename Inner::Error;
    using allocator_type = Allocator;
    using QueryMetadataObserver = typename Base::QueryMetadataObserver;
    using Base::Base;

    GeneratedServiceRuntimeExecutor(std::allocator_arg_t,
                                    Allocator a,
                                    const GeneratedServiceRuntimeExecutor& other)
        : Base(std::allocator_arg, a, static_cast<const Base&>(other)) {}

    // The configured value borrows Context-owned state. Metadata is trusted
    // provider/test data; normal operator diagnostics retain safe projections.
    GeneratedServiceRuntimeExecutor
    with_query_metadata_observer(QueryMetadataObserver observer) const
        requires forward_query_observation
    {
        return GeneratedServiceRuntimeExecutor(
            std::allocator_arg, Allocator(this->memory_resource()), *this, std::move(observer));
    }

    SqlIntentRedactions query_log_intent(Memory r, const SelectQuery& query) const override {
        if constexpr (forward_query_observation) {
            return Inner::query_log_intent(r, query);
        }
        return QueryExecutor<Error>::query_log_intent(r, query);
    }

    DataServiceOperationResult<QueryResult, Error>& query(Memory r, QueryRequest request) override {
        if constexpr (forward_query_observation) {
            return query_observed(r, std::move(request), std::nullopt);
        }
        return Inner::query_observed(r, std::move(request), std::nullopt);
    }

    DataServiceOperationResult<QueryResult, Error>& query_observed(
        Memory r, QueryRequest request, std::optional<ExecutionObserver> observer) override {
        if constexpr (forward_query_observation) {
            auto combined = this->combined_observer(r, std::move(observer));
            auto& work = Inner::query_observed(r, std::move(request), std::move(combined));
            if (!this->query_metadata_observer_) {
                return work;
            }
            using State = ObservedQuery;
            return make_operation<typename State::Output, State>(
                r, work, *this->query_metadata_observer_);
        }
        return query(r, std::move(request));
    }

    DataServiceOperationResult<MutationResult, Error>& mutate(Memory r,
                                                              MutationRequest request) override {
        return Inner::mutate_observed(r, std::move(request), std::nullopt);
    }

    DataServiceOperationResult<MutationResult, Error>&
    mutate_observed(Memory r, MutationRequest request, std::optional<ExecutionObserver>) override {
        return mutate(r, std::move(request));
    }

private:
    class ObservedQuery {
    public:
        using allocator_type = Allocator;
        using Output = Result<QueryResult, Error>;

        ObservedQuery(std::allocator_arg_t,
                      Allocator a,
                      AsyncOperation<Output>& input,
                      QueryMetadataObserver observer)
            : resource_(a.resource()), input_(input), observer_(std::move(observer)) {
            if (input.memory_resource() != resource_) {
                input.cancel();
                throw std::invalid_argument(
                    "Observed query work must belong to its execution Context");
            }
        }

        std::optional<Output> poll(WakeSignal& wake) {
            forwarding_.attach(input_.wake_signal(), wake);
            if (!input_.poll()) {
                return {};
            }
            forwarding_.reset();
            auto result = input_.take_result();
            if (result) {
                Base::notify(observer_, result.value().metadata);
            }
            return result;
        }

        void finish_and_wait() noexcept {
            forwarding_.reset();
        }

        void cancel_and_wait() noexcept {
            forwarding_.reset();
            input_.cancel();
        }

    private:
        Memory resource_;
        AsyncOperation<Output>& input_;
        QueryMetadataObserver observer_;
        WakeSignal::Forward forwarding_;
    };
};
}
