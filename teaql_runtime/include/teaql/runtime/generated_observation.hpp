#pragma once
#include <teaql/runtime/operation_observation.hpp>
#include <teaql/core/list.hpp>

namespace teaql::detail {
template <class T, class E>
class GeneratedListObservation {
public:
    using allocator_type = Allocator;
    using Output = Result<SmartList<T>, E>;

    GeneratedListObservation(std::allocator_arg_t,
                             Allocator allocator,
                             const UserContext& user_context,
                             std::string_view entity,
                             AsyncOperation<Output>& work,
                             std::optional<bool> instrumented,
                             bool runtime_error_boundary = false)
        : context_(std::allocator_arg,
                   allocator,
                   user_context,
                   resource_arena(user_context.memory_resource())),
          entity_(entity, allocator.resource()), work_(&work),
          owner_(user_context.scope_identity()), instrumented_(instrumented),
          runtime_error_boundary_(runtime_error_boundary) {
        if (user_context.memory_resource() != allocator.resource() ||
            work.memory_resource() != allocator.resource()) {
            throw std::invalid_argument("Generated list and work must share their UserContext");
        }
    }

    std::optional<Output> poll(WakeSignal& wake) {
        const auto& user_context = context_.get();
        auto memory = context_.memory_resource();
        if (!instrumented_) {
            instrumented_ = !user_context.runtime_telemetry_is_noop();
        }
        if (*instrumented_ && !scope_) {
            String name(entity_, memory);
            name += ".list";
            RuntimeOperation operation(std::allocator_arg, Allocator(memory), "query", name);
            operation.attribute("teaql.entity.type", std::string_view(entity_));
            scope_ = &user_context.start_runtime_operation(operation);
            factory_ = user_context.sql_statement_factory();
        }
        forwarding_.attach(work_->wake_signal(), wake);
        auto poll_work = [&]() -> std::optional<Output> {
            GeneratedExecutionActivation active(wake, owner_, factory_);
            if (auto* result = work_->poll()) {
                return copy_or_take_completed(*work_, *result);
            }
            return {};
        };
        auto result = scope_ ? scope_->poll_with_context(poll_work) : poll_work();
        if (result) {
            if (scope_) {
                if (*result) {
                    RuntimeAttributes attributes(memory);
                    attributes.emplace(
                        String("teaql.result.cardinality", memory),
                        std::make_obj_using_allocator<RuntimeAttributeValue>(
                            Allocator(memory), std::uint64_t(result->value().data.size())));
                    scope_->success(attributes);
                } else {
                    scope_->failure("query_error");
                }
            } else {
                user_context.record_local_runtime_result(
                    "QUERY",
                    *result ? std::nullopt
                            : std::optional<std::string_view>(runtime_error_category(
                                  runtime_error_boundary_ ? std::string_view("RuntimeError")
                                                          : resource_type_name<E>())));
            }
        }
        return result;
    }

    void finish_and_wait() noexcept {
        forwarding_.reset();
        work_ = nullptr;
        if (scope_) {
            scope_->close();
        }
    }

    void cancel_and_wait() noexcept {
        if (work_) {
            work_->cancel();
            work_ = nullptr;
        }
        forwarding_.reset();
        if (scope_) {
            scope_->close();
        }
    }

private:
    ResourceBorrow<const UserContext> context_;
    String entity_;
    AsyncOperation<Output>* work_;
    std::uint64_t owner_;
    std::optional<bool> instrumented_;
    bool runtime_error_boundary_;
    FailOpenRuntimeTelemetryScope* scope_ = nullptr;
    const SqlStatementTelemetry* factory_ = nullptr;
    WakeSignal::Forward forwarding_;
};

template <class T, class E>
auto& defer_generated_list_observation(const UserContext& user_context,
                                       std::string_view entity,
                                       AsyncOperation<Result<SmartList<T>, E>>& work) {
    return make_operation<Result<SmartList<T>, E>, GeneratedListObservation<T, E>>(
        user_context.memory_resource(), user_context, entity, work, std::nullopt, true);
}
}

namespace teaql {
template <class T, class E>
AsyncOperation<Result<SmartList<T>, E>>&
UserContext::observe_generated_list(std::string_view entity,
                                    AsyncOperation<Result<SmartList<T>, E>>& work) const {
    const bool instrumented = !runtime_telemetry_is_noop();
    return make_operation<Result<SmartList<T>, E>, detail::GeneratedListObservation<T, E>>(
        memory_resource(), *this, entity, work, instrumented);
}
}
