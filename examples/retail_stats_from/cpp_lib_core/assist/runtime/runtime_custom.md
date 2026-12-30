# Runtime support: runtime_custom

Application examples; these functions are not generated SDK methods. Install capabilities only during trusted UserContext assembly. The default RequestPolicy shown here is permissive; the application must supply actual tenancy/authorization restrictions. Checker/Behavior defaults can be replaced after generated configuration and before schema initialization; reconfiguration installs generated defaults again. Use model-aware Checker/Behavior and sample guidance in the index.

```cpp
#include <retail_insight_service.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/runtime/event.hpp>
#include <teaql/runtime/logging.hpp>
#include <teaql/runtime/telemetry.hpp>
#endif
#include <array>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <span>
#include <utility>
namespace retail_insight_service::assist_runtime {
class TrustedRequestPolicy final : public ::teaql::RequestPolicy {
public:
    using allocator_type = ::teaql::Allocator;
    TrustedRequestPolicy(std::allocator_arg_t, ::teaql::Allocator) {}
};
class AppAuditSink final : public ::teaql::SafeAuditEventSink {
public:
    using allocator_type = ::teaql::Allocator;
    mutable ::teaql::Vector<::teaql::SafeAuditEvent> events;
    AppAuditSink(std::allocator_arg_t, ::teaql::Allocator allocator) : events(allocator.resource()) {}
    ::teaql::RuntimeHookResult on_safe_event(::teaql::Memory memory, const ::teaql::UserContext&,
                                            const ::teaql::SafeAuditEvent& event) const override {
        events.emplace_back(event);
        return ::teaql::RuntimeHookResult::ok(memory, {});
    }
};
inline ::teaql::Ref<AppAuditSink> configuredRuntime(
    ::teaql::UserContext& user_context, std::string_view filename) {
    ::retail_insight_service::configureRuntime(user_context, filename);
    auto& policy = user_context.make<TrustedRequestPolicy>();
    user_context.set_request_policy(user_context, policy);
    auto& telemetry = user_context.make<::teaql::NoopRuntimeTelemetry>();
    user_context.set_runtime_telemetry(user_context, telemetry);
    auto sink = user_context.make_ref<AppAuditSink>();
    user_context.set_custom_event_sink(user_context, user_context.get(sink));
    auto tenant = user_context.make_ref<::teaql::String>("system");
    user_context.insert_named_resource("trusted_tenant", tenant);
    return sink;
}
inline void readiness(::teaql::UserContext& user_context) {
    if (!user_context.get_named_resource<::teaql::String>("trusted_tenant")) {
        throw std::logic_error("missing trusted tenant");
    }
    ::retail_insight_service::require_value(user_context.ensure_schema().wait());
}
inline bool governanceKey(std::string_view key) {
    constexpr std::array<std::string_view, 6> names{
        "tenant", "provider", "requestPolicy", "auditSink", "hardLimit", "continuousPage"};
    for (auto name : names) {
        if (key.size() != name.size()) {
            continue;
        }
        bool equal = true;
        for (std::size_t index = 0; index != name.size(); ++index) {
            auto lower = [](char value) {
                return value >= 'A' && value <= 'Z' ? static_cast<char>(value + ('a' - 'A')) : value;
            };
            equal = equal && lower(key[index]) == lower(name[index]);
        }
        if (equal) {
            return true;
        }
    }
    return false;
}
inline void rejectGovernanceOverride(const ::teaql::Json& input) {
    if (const auto* object = std::get_if<::teaql::Json::Object>(&input.data)) {
        for (const auto& [key, value] : *object) {
            if (governanceKey(key)) {
                throw std::invalid_argument("forbidden governance override: " + std::string(key));
            }
            rejectGovernanceOverride(value);
        }
    } else if (const auto* array = std::get_if<::teaql::Json::Array>(&input.data)) {
        for (const auto& value : *array) {
            rejectGovernanceOverride(value);
        }
    }
}

using CheckerObservation = ::teaql::ContextFunction<void(std::string_view)>;
class ObservedChecker final : public ::teaql::Checker {
public:
    using allocator_type = ::teaql::Allocator;
    ObservedChecker(std::allocator_arg_t, ::teaql::Allocator allocator,
                    const ::teaql::CheckerBorrow& inner, const CheckerObservation& observation)
        : inner_(std::allocator_arg, allocator, inner),
          observation_(std::allocator_arg, allocator, observation) {}
    std::string_view entity() const override {
        return inner_.get().entity();
    }
    std::span<const std::string_view> managed_context_fields() const override {
        return inner_.get().managed_context_fields();
    }
    std::span<const std::string_view> custom_context_fields() const override {
        return inner_.get().custom_context_fields();
    }
    void check_and_fix(const ::teaql::UserContext& user_context, ::teaql::EntityValues& values,
                       const ::teaql::ObjectLocation& location, ::teaql::CheckResults& results) const override {
        observation_(entity());
        inner_.get().check_and_fix(user_context, values, location, results);
    }
    void check_and_fix_for_mutation(const ::teaql::UserContext& user_context,
                                   ::teaql::EntityValues& values, const ::teaql::ObjectLocation& location,
                                   ::teaql::CheckResults& results, bool changed) const override {
        observation_(entity());
        inner_.get().check_and_fix_for_mutation(user_context, values, location, results, changed);
    }
    void required(const ::teaql::EntityValues& values, std::string_view field,
                  const ::teaql::ObjectLocation& location, ::teaql::CheckResults& results) const override {
        inner_.get().required(values, field, location, results);
    }
    void min_string_length(const ::teaql::EntityValues& values, std::string_view field, std::size_t length,
                           const ::teaql::ObjectLocation& location, ::teaql::CheckResults& results) const override {
        inner_.get().min_string_length(values, field, length, location, results);
    }
    void max_string_length(const ::teaql::EntityValues& values, std::string_view field, std::size_t length,
                           const ::teaql::ObjectLocation& location, ::teaql::CheckResults& results) const override {
        inner_.get().max_string_length(values, field, length, location, results);
    }
private:
    ::teaql::CheckerBorrow inner_;
    CheckerObservation observation_;
};
inline ::teaql::Ref<::teaql::InMemoryCheckerRegistry> installGeneratedCheckerObservation(
    ::teaql::UserContext& user_context, const CheckerObservation& observation) {
    auto& generated = ::retail_insight_service::checkerRegistry(user_context);
    auto observed = user_context.make_ref<::teaql::InMemoryCheckerRegistry>();
    for (const auto* descriptor : user_context.all_entities()) {
        auto checker = generated.checker(user_context.memory_resource(), descriptor->name);
        if (checker) {
            auto& wrapper = user_context.make<ObservedChecker>(*checker, observation);
            user_context.get(observed).register_checker(user_context, wrapper);
        }
    }
    user_context.set_checker_registry(observed);
    return observed;
}
inline ::teaql::Ref<::retail_insight_service::ServiceRuntimeExecutor> installQueryMetadataObservation(
    ::teaql::UserContext& user_context,
    ::retail_insight_service::ServiceRuntimeExecutor::QueryMetadataObserver observation) {
    using Executor = ::retail_insight_service::ServiceRuntimeExecutor;
    auto original = user_context.require_resource<Executor>();
    auto& executor = ::retail_insight_service::require_value(original).get();
    auto configured = user_context.make_ref<Executor>(
        executor.with_query_metadata_observer(std::move(observation)));
    user_context.register_executor(configured);
    return configured;
}
}
```

Module installation is passive. Call ensure_schema explicitly at startup, administration or an explicit readiness verification; never from liveness, each request or telemetry installation. Use generated metadata instead of duplicating DDL/entity lists. Propagate failures.

AppAuditSink stores safe events after commit; raw immutable row audit remains independent. Rollback discards application delivery. Delivery failure after commit does not mean rollback; do not retry as if nothing committed. This in-memory example is not a durable outbox. The sink and all nested event/evidence strings belong to their explicit Context; they are checked borrows at registration and expire at close. No shared owner extends lifetime.

SQL evidence includes operation, parameterized SQL, parameter count, native LogDuration (unsigned seconds/nanoseconds), row count, affected rows and safe summary. It excludes bindings and rendered SQL. Keep full native duration range instead of narrowing to signed microseconds. Select and mutation logging switches are independent and do not disable intent validation. TEAQL_SQL_LOG/TEAQL_AUDIT_LOG accept _silent, _summary, _full and _full_with_payload; TEAQL_SQL_LOG_TABLES/TEAQL_AUDIT_LOG_ENTITIES filter diagnostics, not authorization. Payload levels do not independently authorize sensitive plaintext. Preserve masked diagnostics and use only present runtime opt-ins/sinks for controlled operator troubleshooting.

Keep current native error categories: missing data, Checker validation, optimistic conflict, provider failure and committed audit-delivery failure are not successful empty results. Request intent and audit reasons remain required when diagnostics are off. Telemetry uses the application-owned RuntimeTelemetry SPI; no exporter is installed here. Telemetry must not export bindings/rendered SQL or control audit delivery/business outcomes. Concrete OpenTelemetry/cloud adapters are outside this edge kernel scope. Context-bound reference/document security SPIs remain independent; a token is not authorization, an absent child is not deletion and decoded IDs do not authorize persistence. The Rust document POC does not establish a generated C++ document adapter or a remote utility endpoint.

Current Checker observation wraps every present generated model Checker instead of replacing
the registry with one model's Checker. Call configureRuntime first so installed metadata is
available. This example constructs the generated default registry; when using custom CheckerLogic,
wrap that configured registry rather than rebuilding defaults. The decorator forwards the same
Context, values, location, results, effective-change flag and managed/custom field declarations.
It never inserts findings, clears another invocation's results or retains mutation state.
Observation is synchronous; application callbacks must preserve the business outcome and their
captured resources must outlive the registration. A single UserContext is thread-confined;
do not share it between threads to imitate Rust concurrency machinery.

installQueryMetadataObservation uses the generated ServiceRuntimeExecutor type already registered
in UserContext. It configures a copied executor and registers it for subsequent operations,
retaining the same SQLite provider. Existing configured values are unchanged. No service or
observer argument is added to generated query/save methods. Reconfiguring the runtime installs
defaults again and replaces these registrations.

The metadata observer is a trusted in-memory diagnostic SPI, disabled by default. Metadata can
contain raw bindings: do not print, persist or expose it as an operator log. SQL/audit diagnostics
keep their own masking. Observation does not force query/debug capture. Successful non-diagnostic
list queries retain minimal metadata; non-diagnostic errors and streams do not gain callbacks.
Captured provider paths retain their qualified success/error/stream/cancellation behavior.
A metadata-observer exception is isolated by the runtime and does not replace the business result.
Callbacks and any retained metadata need explicit Context ownership and destination copies;
ordinary wrappers do not extend lifetime beyond close.

[Model, sample and extension index](../../ASSIST.md)
