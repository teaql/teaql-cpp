#pragma once
#include <teaql/runtime/detail/query_publication.hpp>
#include <teaql/async/operation.hpp>
#include <functional>

namespace teaql::detail {
struct QueryDescription;

// The operation owns its frozen payload in User memory. Publication is an
// explicit copy back into the checked source's User or Global allocation domain.
struct QueryExecutionPublication {
    using allocator_type = Allocator;
    Ref<QueryDescription> frozen;
    Ref<QueryPublicationState> publication;
    request::QuerySelection base;
    Vector<QueryPublicationLink> links;
    bool first;

    QueryExecutionPublication(std::allocator_arg_t,
                              Allocator allocator,
                              Ref<QueryDescription> frozen,
                              Ref<QueryPublicationState> publication,
                              const request::QuerySelection& base,
                              bool first,
                              std::span<const QueryPublicationLink> links = {})
        : frozen(frozen), publication(publication), base(std::allocator_arg, allocator, base),
          links(links.begin(), links.end(), allocator.resource()), first(first) {}

    void publish(UserContext& user_context, std::string_view purpose) const {
        auto target = QueryPublicationAccess::from_reference(user_context, publication);
        QueryPublicationState staged(std::allocator_arg, Allocator(target.memory_resource()), base);
        staged.selection.query.trace_chain.emplace_back(
            TraceKind::Purpose, staged.selection.query.entity, purpose);
        if (first) {
            staged.selection.query.limit(1);
        }
        for (const auto& link : links) {
            staged.links.emplace_back(link);
        }
        QueryPublicationAccess::commit(target, std::move(staged));
    }

    Result<request::QuerySelection, RuntimeError> resolve(UserContext& user_context) const {
        auto target = QueryPublicationAccess::from_reference(user_context, publication);
        auto memory = target.memory_resource();
        request::QuerySelection captured(std::allocator_arg, Allocator(memory), base);
        if (first) {
            captured.query.limit(1);
        }
        Vector<QueryPublicationLink> captured_links(links.begin(), links.end(), memory);
        QueryPublicationResolver resolver(user_context, memory);
        return resolver.apply(std::move(captured), captured_links);
    }
};

// Only checked references and scalar configuration may be captured by a factory.
// Context payloads and captured links live in managed plans.
template <class Output, class Factory>
class PublishedQueryOperation {
public:
    using allocator_type = Allocator;

    PublishedQueryOperation(std::allocator_arg_t, Allocator allocator, Factory factory)
        : memory_(allocator.resource()), factory_(std::move(factory)) {
        static_assert(std::is_trivially_copyable_v<Factory>);
    }

    std::optional<Output> poll(WakeSignal& wake) {
        if (!work_) {
            work_ = &std::invoke(factory_);
            if (work_->memory_resource() != memory_) {
                throw std::invalid_argument("Published work must share its execution Context");
            }
        }
        forwarding_.attach(work_->wake_signal(), wake);
        if (!work_->poll()) {
            return {};
        }
        forwarding_.reset();
        return work_->take_result();
    }

    void finish_and_wait() noexcept {
        forwarding_.reset();
    }

    void cancel_and_wait() noexcept {
        forwarding_.reset();
        if (work_) {
            work_->cancel();
        }
    }

    void cancel_and_wait(WakeSignal& wake) noexcept {
        if (work_) {
            work_->cancel_in_context(wake);
        }
        forwarding_.reset();
    }

private:
    Memory memory_;
    Factory factory_;
    AsyncOperation<Output>* work_ = nullptr;
    WakeSignal::Forward forwarding_;
};

template <class Output, class Factory>
AsyncOperation<Output>& defer_published_query(Memory memory, Factory factory) {
    return make_operation<Output, PublishedQueryOperation<Output, Factory>>(memory,
                                                                            std::move(factory));
}
}
