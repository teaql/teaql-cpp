#include <teaql/runtime/detail/runtime_logging.hpp>
#include <teaql/core/detail/model_json.hpp>

namespace teaql {
RuntimeLogger::RuntimeLogger(std::allocator_arg_t,
                             Allocator allocator,
                             const RuntimeLoggingOptions& options)
    : RuntimeLogger(allocator.resource(),
                    detail::resolve_runtime_logging(allocator.resource(), options)) {}

RuntimeLogger::RuntimeLogger(Memory memory, detail::RuntimeLoggingConfig config)
    : memory_(memory), log_name_(std::move(config.name)), log_format_(std::move(config.format)),
      path_(std::move(config.path)), max_size_(config.max_size), max_files_(config.max_files),
      stream_(std::move(config.stream)), log_name(log_name_), log_format(log_format_), path(path_),
      max_size(max_size_), max_files(max_files_) {
    try {
        emit(memory,
             record(memory, "INFO", "runtime.start", "TeaQL runtime started", Json(memory)));
    } catch (...) {
        detail::runtime_logging_failure(memory, log_name, "log_destination_unavailable");
        throw RuntimeLoggingError{};
    }
}

Json RuntimeLogger::record(Memory memory,
                           std::string_view level,
                           std::string_view event,
                           std::string_view message,
                           const Json& safe_fields) const {
    Json result(memory, Json::Object(memory));
    if (std::holds_alternative<Json::Object>(safe_fields.data)) {
        result = Json(memory, safe_fields);
    }
    auto put = [&](std::string_view key, auto&& value) {
        std::get<Json::Object>(result.data)
            .insert_or_assign(String(key, memory),
                              Json(memory, std::forward<decltype(value)>(value)));
    };
    put("timestamp", detail::runtime_log_timestamp(memory));
    put("level", level);
    put("log_name", log_name);
    put("runtime", "cpp");
    put("event", event);
    put("message", message);
    return result;
}

bool RuntimeLogger::write(Memory memory,
                          std::string_view level,
                          std::string_view event,
                          std::string_view message,
                          const Json& safe_fields) const noexcept {
    try {
        std::shared_lock configuration(configuration_gate_, std::try_to_lock);
        if (!configuration.owns_lock()) {
            // An overlapping mutation has no valid Rust shared-borrow analogue.
            // Do not read its changing name or block a native allocation hook.
            detail::runtime_logging_failure(memory, "teaql", "log_write_failed");
            return false;
        }
        try {
            if (level != "INFO" && level != "WARN" && level != "ERROR") {
                throw RuntimeLoggingError{};
            }
            emit(memory, record(memory, level, event, message, safe_fields));
            return true;
        } catch (...) {
            detail::runtime_logging_failure(memory, log_name, "log_write_failed");
            return false;
        }
    } catch (...) {
        detail::runtime_logging_failure(memory, "teaql", "log_write_failed");
        return false;
    }
}
}
