#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <array>

namespace teaql {
namespace {
constexpr std::array<std::string_view, 8> failure_categories{"internal",
                                                             "validation",
                                                             "authorization",
                                                             "conflict",
                                                             "provider",
                                                             "transport",
                                                             "timeout",
                                                             "cancelled"};

void write_operation_record(Memory memory,
                            const RuntimeLogger& logger,
                            std::string_view family,
                            std::optional<std::string_view> code,
                            bool sdk_record,
                            const std::optional<SqlExecutionCorrelation>& identity = {}) {
    auto fields = detail::model_json(memory);
    String category(family, memory);
    if (sdk_record) {
        for (auto& character : category) {
            if (character >= 'a' && character <= 'z') {
                character -= 'a' - 'A';
            }
        }
    }
    const auto level = !code ? "INFO"
                       : *code == "validation" || *code == "authorization" || *code == "conflict"
                           ? "WARN"
                           : "ERROR";
    const auto outcome = code ? "failure" : "success";
    detail::model_put(fields, "category", category);
    detail::model_put(fields, "outcome", outcome);
    if (code || sdk_record) {
        detail::model_put(fields, "error_code", code ? Json(memory, *code) : Json(memory));
    }
    if (sdk_record) {
        detail::model_put(
            fields, "trace_id", identity ? Json(memory, identity->trace_id) : Json(memory));
    }
    String event("operation.", memory);
    event += outcome;
    String message("TeaQL operation ", memory);
    message += outcome;
    logger.write(memory, level, event, message, fields);
}

class LocalLogScope final : public RuntimeTelemetryScope {
public:
    using allocator_type = Allocator;

    LocalLogScope(std::allocator_arg_t,
                  Allocator allocator,
                  FailOpenRuntimeTelemetryScope& delegate,
                  const RuntimeOperation& operation,
                  const ResourceBorrow<const RuntimeLogger>& logger,
                  const detail::RuntimeFailureClassification* classification)
        : delegate_(delegate), operation_(std::allocator_arg, allocator, operation),
          logger_(std::allocator_arg, allocator, logger), classification_(classification) {
        if (classification && classification->resource != allocator.resource()) {
            throw std::invalid_argument(
                "Runtime failure classification belongs to another Context");
        }
    }

    ~LocalLogScope() override {
        delegate_.close();
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        return delegate_.correlation(memory);
    }

    void with_context(FunctionRef<void()> callback) const override {
        delegate_.poll_with_context([&] {
            callback();
            return std::monostate{};
        });
    }

    void success(const RuntimeAttributes& attributes) override {
        if (log({})) {
            delegate_.success(attributes);
        }
    }

    void failure(std::string_view error) override {
        if (log(error)) {
            delegate_.failure(error);
        }
    }

    void failure_with_attributes(std::string_view error,
                                 const RuntimeAttributes& attributes) override {
        if (log(error)) {
            delegate_.failure_with_attributes(error, attributes);
        }
    }

private:
    FailOpenRuntimeTelemetryScope& delegate_;
    RuntimeOperation operation_;
    ResourceBorrow<const RuntimeLogger> logger_;
    const detail::RuntimeFailureClassification* classification_;
    bool ended_ = false;

    bool log(std::optional<std::string_view> error) {
        if (std::exchange(ended_, true)) {
            return false;
        }
        try {
            auto memory = operation_.memory_resource();
            std::optional<std::string_view> code;
            if (error) {
                auto index = classification_ ? classification_->category : 0;
                code = index && index < failure_categories.size() ? failure_categories[index]
                                                                  : runtime_error_category(*error);
            }
            write_operation_record(memory,
                                   logger_.get(),
                                   operation_.family,
                                   code,
                                   true,
                                   delegate_.correlation(memory));
        } catch (...) {
            // Local diagnostics cannot suppress completion of the SDK delegate.
        }
        return true;
    }
};

class LocalLogTelemetry final : public RuntimeTelemetry {
public:
    LocalLogTelemetry(Memory memory,
                      const RuntimeTelemetry& delegate,
                      const ResourceBorrow<const RuntimeLogger>& logger,
                      const detail::RuntimeFailureClassification* classification)
        : memory_(memory), delegate_(delegate), logger_(logger), classification_(classification) {}

    Memory memory_resource() const noexcept override {
        return memory_;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& operation) const override {
        auto& delegate = teaql::start_runtime_operation(memory, delegate_, operation);
        return detail::resource_arena(memory).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<LocalLogScope>, delegate, operation, logger_, classification_);
    }

private:
    Memory memory_;
    const RuntimeTelemetry& delegate_;
    const ResourceBorrow<const RuntimeLogger>& logger_;
    const detail::RuntimeFailureClassification* classification_;
};
}

std::string_view runtime_error_category(const RuntimeError& error) noexcept {
    switch (error.kind()) {
    case RuntimeError::Kind::Check:
    case RuntimeError::Kind::RequestIntent:
    case RuntimeError::Kind::DynamicField:
        return "validation";
    case RuntimeError::Kind::Policy:
        return "authorization";
    case RuntimeError::Kind::OptimisticLockConflict:
        return "conflict";
    case RuntimeError::Kind::SqlCompile:
    case RuntimeError::Kind::Transaction:
        return "provider";
    default:
        return "internal";
    }
}

ClassifiedRuntimeScope::ClassifiedRuntimeScope(std::allocator_arg_t,
                                               Allocator allocator,
                                               FailOpenRuntimeTelemetryScope& scope,
                                               detail::RuntimeFailureClassification& classification)
    : scope_(scope), classification_(classification) {
    if (scope.memory_resource() != allocator.resource() ||
        classification.resource != allocator.resource()) {
        throw std::invalid_argument("Classified operation must share its Context");
    }
}

void ClassifiedRuntimeScope::failure_with_category(std::string_view error_type,
                                                   std::string_view category) {
    auto found = std::find(failure_categories.begin(), failure_categories.end(), category);
    classification_.category = found == failure_categories.end()
                                   ? 0
                                   : static_cast<std::uint8_t>(found - failure_categories.begin());
    scope_.failure(error_type);
}

FailOpenRuntimeTelemetryScope&
UserContext::start_runtime_operation(const RuntimeOperation& operation) const {
    return start_local_runtime_operation(operation, nullptr);
}

FailOpenRuntimeTelemetryScope& UserContext::start_local_runtime_operation(
    const RuntimeOperation& operation, detail::RuntimeFailureClassification* classification) const {
    auto memory = memory_resource();
    Arena::Quiescence active;
    active.attach(detail::resource_arena(memory), nullptr, [](void*) noexcept {
        std::terminate();
    });
    (void)runtime_logger();
    LocalLogTelemetry local(memory, runtime_telemetry(), *runtime_logger_, classification);
    return teaql::start_runtime_operation(memory, local, operation);
}

ClassifiedRuntimeScope&
UserContext::start_classified_runtime_operation(const RuntimeOperation& operation) const {
    ensure_open();
    auto memory = memory_resource();
    auto& classification = make<detail::RuntimeFailureClassification>();
    auto& scope = start_local_runtime_operation(operation, &classification);
    try {
        return detail::resource_arena(memory).make<ClassifiedRuntimeScope>(scope, classification);
    } catch (...) {
        scope.close();
        throw;
    }
}

void UserContext::record_local_runtime_result(
    std::string_view family, std::optional<std::string_view> error_category) const {
    ensure_open();
    Arena::Quiescence active;
    if (!memory_.closing()) {
        active.attach(const_cast<detail::ContextArena&>(memory_), nullptr, [](void*) noexcept {
            std::terminate();
        });
    }
    try {
        write_operation_record(memory_resource(), runtime_logger(), family, error_category, false);
    } catch (...) {
        // Logging failure must preserve the completed business result.
    }
}
}
