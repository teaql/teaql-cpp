#pragma once
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/data_service/statement_telemetry.hpp>
#include <teaql/runtime/detail/generated_execution_context.hpp>

namespace teaql::detail {
inline std::string_view request_error_category(const RuntimeError& error) noexcept {
    return runtime_error_category(error);
}

template <class E>
std::string_view request_error_category(const DataServiceError<E>& error) noexcept {
    using Kind = typename DataServiceError<E>::Kind;
    switch (error.kind()) {
    case Kind::Runtime:
        return runtime_error_category(error.runtime_error());
    case Kind::Entity:
        return "validation";
    case Kind::Executor:
        return "provider";
    }
    return "internal";
}

struct RequestEntityName {
    using allocator_type = Allocator;
    String entity;

    RequestEntityName(std::allocator_arg_t, Allocator allocator, std::string_view value)
        : entity(value, allocator.resource()) {}

    RequestEntityName(std::allocator_arg_t, Allocator allocator, const RequestEntityName& other)
        : entity(other.entity, allocator.resource()) {}

    String operator()() const {
        return String(entity, entity.get_allocator());
    }
};

template <Entity T>
struct MutationRequestEntityName {
    Memory resource;

    String operator()() const {
        auto descriptor = T::entity_descriptor(resource);
        return String(descriptor.name, resource);
    }
};

template <class T, class E>
class RuntimeRequestObservation {
public:
    using allocator_type = Allocator;
    using Output = Result<T, E>;

    RuntimeRequestObservation(std::allocator_arg_t,
                              Allocator allocator,
                              const UserContext& user_context,
                              bool mutation,
                              std::optional<bool> instrumented,
                              const ContextFunction<String()>& entity_name,
                              AsyncOperation<Output>& work,
                              std::optional<bool> suppressed = false)
        : context_(std::allocator_arg,
                   allocator,
                   user_context,
                   resource_arena(user_context.memory_resource())),
          entity_name_(std::allocator_arg, allocator, entity_name), work_(&work),
          mutation_(mutation), instrumented_(instrumented), suppressed_(suppressed) {
        if (user_context.memory_resource() != allocator.resource() ||
            work.memory_resource() != allocator.resource()) {
            throw std::invalid_argument("Observed request and work must share their UserContext");
        }
    }

    std::optional<Output> poll(WakeSignal& wake) {
        const auto& user_context = context_.get();
        auto memory = context_.memory_resource();
        try {
            if (!suppressed_) {
                suppressed_ = !mutation_ && generated_execution_owned(user_context, wake);
            }
            if (*suppressed_) {
                forwarding_.attach(work_->wake_signal(), wake);
                if (auto* result = work_->poll()) {
                    return copy_or_take_completed(*work_, *result);
                }
                return {};
            }
            if (!instrumented_) {
                instrumented_ = !user_context.runtime_telemetry_is_noop();
            }
            if (*instrumented_ && !scope_) {
                auto entity = entity_name_();
                String name(entity, memory);
                name += mutation_ ? ".saveGraph" : ".request";
                RuntimeOperation operation(
                    std::allocator_arg, Allocator(memory), mutation_ ? "mutation" : "query", name);
                operation.attribute("teaql.entity.type", std::string_view(entity));
                scope_ = &user_context.start_classified_runtime_operation(operation);
                statement_factory_ = user_context.sql_statement_factory();
            }
            forwarding_.attach(work_->wake_signal(), wake);
            auto work = [&]() -> std::optional<Output> {
                std::optional<SqlStatementTelemetryActivation> statement_activation;
                if (statement_factory_) {
                    statement_activation.emplace(wake, *statement_factory_);
                }
                if (auto* result = work_->poll()) {
                    return copy_or_take_completed(*work_, *result);
                }
                return {};
            };
            auto result = scope_ ? scope_->scope().poll_with_context(work) : work();
            if (result) {
                completed_ = true;
                std::optional<std::string_view> category;
                if (!*result) {
                    category = request_error_category(result->error());
                }
                if (scope_) {
                    if (category) {
                        scope_->failure_with_category(
                            mutation_ ? "mutation_request_error" : "query_error", *category);
                        return result;
                    }
                    scope_->scope().success(RuntimeAttributes(memory));
                    return result;
                }
                user_context.record_local_runtime_result(mutation_ ? "MUTATION" : "QUERY",
                                                         category);
            }
            return result;
        } catch (...) {
            failed_ = true;
            throw;
        }
    }

    void finish_and_wait() noexcept {
        forwarding_.reset();
        work_ = nullptr;
        if (scope_) {
            scope_->scope().close();
        }
    }

    void cancel_and_wait() noexcept {
        forwarding_.reset();
        if (work_) {
            work_->cancel();
            work_ = nullptr;
        }
        if (scope_) {
            if (mutation_ && !completed_) {
                scope_->scope().failure(failed_ ? "mutation_request_error"
                                                : "mutation_request_cancelled");
            }
            scope_->scope().close();
        }
    }

    void cancel_and_wait(WakeSignal& wake) noexcept {
        if (work_) {
            work_->cancel_in_context(wake);
            work_ = nullptr;
        }
        forwarding_.reset();
        if (scope_) {
            if (mutation_ && !completed_) {
                scope_->scope().failure(failed_ ? "mutation_request_error"
                                                : "mutation_request_cancelled");
            }
            scope_->scope().close();
        }
    }

private:
    ResourceBorrow<const UserContext> context_;
    ContextFunction<String()> entity_name_;
    AsyncOperation<Output>* work_;
    WakeSignal::Forward forwarding_;
    ClassifiedRuntimeScope* scope_ = nullptr;
    const SqlStatementTelemetry* statement_factory_ = nullptr;
    bool mutation_, completed_ = false, failed_ = false;
    std::optional<bool> instrumented_;
    std::optional<bool> suppressed_;
};

template <class T, class E, class Name>
AsyncOperation<Result<T, E>>&
defer_runtime_request_observation(const UserContext& user_context,
                                  bool mutation,
                                  Name&& name,
                                  AsyncOperation<Result<T, E>>& work) {
    auto memory = user_context.memory_resource();
    ContextFunction<String()> factory(
        std::allocator_arg, Allocator(memory), std::forward<Name>(name));
    return make_operation<Result<T, E>, RuntimeRequestObservation<T, E>>(
        memory, user_context, mutation, std::nullopt, factory, work, std::nullopt);
}

template <class T, class E>
auto& defer_query_request_observation(const UserContext& user_context,
                                      std::string_view entity,
                                      AsyncOperation<Result<T, DataServiceError<E>>>& work) {
    auto name = std::make_obj_using_allocator<RequestEntityName>(
        Allocator(user_context.memory_resource()), entity);
    return defer_runtime_request_observation(user_context, false, name, work);
}
}

namespace teaql {
template <class T, class E>
AsyncOperation<Result<T, DataServiceError<E>>>&
UserContext::observe_data_service_request_in_context(
    WakeSignal& wake,
    std::string_view entity,
    AsyncOperation<Result<T, DataServiceError<E>>>& work) const {
    if (detail::generated_execution_owned(*this, wake)) {
        if (work.memory_resource() != memory_resource()) {
            throw std::invalid_argument("Observed request and work must share their UserContext");
        }
        return work;
    }
    return observe_data_service_request(entity, work);
}

template <class T, class Name>
AsyncOperation<Result<T, RuntimeError>>&
UserContext::observe_runtime_mutation_request(Name&& name,
                                              AsyncOperation<Result<T, RuntimeError>>& work) const {
    const bool instrumented = !runtime_telemetry_is_noop();
    auto memory = memory_resource();
    ContextFunction<String()> factory(
        std::allocator_arg, Allocator(memory), std::forward<Name>(name));
    return make_operation<Result<T, RuntimeError>,
                          detail::RuntimeRequestObservation<T, RuntimeError>>(
        memory, *this, true, instrumented, factory, work);
}

template <class T, class E>
AsyncOperation<Result<T, DataServiceError<E>>>& UserContext::observe_data_service_request(
    std::string_view entity, AsyncOperation<Result<T, DataServiceError<E>>>& work) const {
    const bool instrumented = !runtime_telemetry_is_noop();
    auto memory = memory_resource();
    auto name = std::make_obj_using_allocator<detail::RequestEntityName>(Allocator(memory), entity);
    ContextFunction<String()> factory(std::allocator_arg, Allocator(memory), name);
    using Error = DataServiceError<E>;
    return make_operation<Result<T, Error>, detail::RuntimeRequestObservation<T, Error>>(
        memory, *this, false, instrumented, factory, work);
}
}
