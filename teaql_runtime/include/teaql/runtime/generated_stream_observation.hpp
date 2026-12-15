#pragma once
#include <teaql/runtime/telemetry.hpp>
#include <teaql/runtime/detail/generated_execution_context.hpp>
#include <teaql/async/stream.hpp>
#include <limits>

namespace teaql::detail {
template <class T, class E>
class GeneratedStreamObservation {
public:
    using allocator_type = Allocator;
    using Item = Result<T, E>;
    static constexpr bool prioritize_context_close = true;

    GeneratedStreamObservation(std::allocator_arg_t,
                               Allocator allocator,
                               const UserContext& user_context,
                               std::string_view entity,
                               AsyncStream<Item>& source)
        : context_(std::allocator_arg,
                   allocator,
                   user_context,
                   resource_arena(user_context.memory_resource())),
          entity_(entity, allocator.resource()), source_(&source),
          owner_(user_context.scope_identity()), factory_(user_context.sql_statement_factory()) {
        if (source.memory_resource() != allocator.resource() ||
            user_context.memory_resource() != allocator.resource()) {
            throw std::invalid_argument("Generated stream and source must share their UserContext");
        }
    }

    std::optional<std::optional<Item>> poll_next(WakeSignal& wake) {
        if (!source_) {
            return std::optional<Item>{};
        }
        wake_ = &wake;
        auto memory = context_.memory_resource();
        try {
            if (!scope_) {
                String name(entity_, memory);
                name += ".stream";
                RuntimeOperation operation(std::allocator_arg, Allocator(memory), "query", name);
                operation.attribute("teaql.entity.type", std::string_view(entity_));
                scope_ = &context_.get().start_runtime_operation(operation);
            }
            forwarding_.attach(source_->wake_signal(), wake);
            auto next = scope_->poll_with_context([&] {
                GeneratedExecutionActivation active(wake, owner_, factory_);
                return source_->poll_next();
            });
            using Kind = typename StreamPoll<Item>::Kind;
            if (next.kind == Kind::Pending) {
                return {};
            }
            if (next.kind == Kind::End) {
                finish(nullptr, wake);
                return std::optional<Item>{};
            }
            auto item = source_->take_item();
            if (!item) {
                finish("stream_query_error", wake);
            }
            return std::optional<Item>(std::move(item));
        } catch (...) {
            finish("stream_query_error", wake);
            throw;
        }
    }

    void item_delivered(const Item& item) noexcept {
        if (item && delivered_ != std::numeric_limits<std::size_t>::max()) {
            ++delivered_;
        }
    }

    void finish_and_wait() noexcept {
        if (wake_) {
            finish(nullptr, *wake_);
        }
    }

    void finish_and_wait(WakeSignal& wake) noexcept {
        finish(nullptr, wake);
    }

    void cancel_and_wait() noexcept {
        if (wake_) {
            cancel_and_wait(*wake_);
            return;
        }
        if (auto* source = std::exchange(source_, nullptr)) {
            source->cancel();
        }
    }

    void cancel_and_wait(WakeSignal& wake) noexcept {
        finish(std::uncaught_exceptions() ? "stream_query_error" : "stream_cancelled", wake);
    }

    void fail_and_wait(WakeSignal& wake) noexcept {
        finish("stream_query_error", wake);
    }

private:
    void finish(const char* error, WakeSignal& wake) noexcept {
        if (auto* source = std::exchange(source_, nullptr)) {
            try {
                const auto complete_scope = [&]() {
                    if (scope_) {
                        scope_->poll_with_context([&] {
                            const bool closing =
                                resource_arena(context_.memory_resource()).closing();
                            GeneratedExecutionActivation active(wake, owner_, factory_, closing);
                            source->cancel_in_context(wake);
                            return std::monostate{};
                        });
                        return;
                    }
                    source->cancel_in_context(wake);
                };
                complete_scope();
            } catch (...) {
                source->cancel();
            }
        }
        forwarding_.reset();
        if (auto* scope = std::exchange(scope_, nullptr)) {
            try {
                auto memory = context_.memory_resource();
                RuntimeAttributes attributes(memory);
                attributes.emplace(String("teaql.result.cardinality", memory),
                                   std::make_obj_using_allocator<RuntimeAttributeValue>(
                                       Allocator(memory), std::uint64_t(delivered_)));
                const auto report_cardinality = [&]() {
                    if (error) {
                        scope->failure_with_attributes(error, attributes);
                        return;
                    }
                    scope->success(attributes);
                };
                report_cardinality();
            } catch (...) {
                const auto report_failure = [&]() {
                    if (error) {
                        scope->failure(error);
                        return;
                    }
                    scope->success(RuntimeAttributes(scope->memory_resource()));
                };
                report_failure();
            }
            scope->close();
        }
    }

    ResourceBorrow<const UserContext> context_;
    String entity_;
    AsyncStream<Item>* source_;
    std::uint64_t owner_;
    const SqlStatementTelemetry* factory_;
    FailOpenRuntimeTelemetryScope* scope_ = nullptr;
    WakeSignal* wake_ = nullptr;
    WakeSignal::Forward forwarding_;
    std::size_t delivered_ = 0;
};
}

namespace teaql {
template <class T, class E>
AsyncStream<Result<T, E>>&
UserContext::observe_generated_stream(std::string_view entity,
                                      AsyncStream<Result<T, E>>& source) const {
    ensure_open();
    if (source.memory_resource() != memory_resource()) {
        throw std::invalid_argument("Generated stream and source must share their UserContext");
    }
    if (runtime_telemetry_is_noop()) {
        return source;
    }
    try {
        return make_stream<Result<T, E>, detail::GeneratedStreamObservation<T, E>>(
            memory_resource(), *this, entity, source);
    } catch (...) {
        source.cancel();
        throw;
    }
}
}
