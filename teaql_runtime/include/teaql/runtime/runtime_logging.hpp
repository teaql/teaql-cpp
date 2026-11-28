#pragma once
#include <teaql/core/json.hpp>
#include <teaql/memory/clone.hpp>
#include <exception>
#include <mutex>
#include <shared_mutex>

namespace teaql {
struct SqlLogEntry;
struct SafeAuditEvent;
using RuntimeLoggingEnvironment = std::pmr::map<String, String, std::less<>>;

struct RuntimeLoggingOptions {
    using allocator_type = Allocator;
    std::optional<String> log_name, log_format, working_directory;
    Vector<String> model_names;
    std::optional<RuntimeLoggingEnvironment> environment;

    RuntimeLoggingOptions(std::allocator_arg_t, Allocator);
    RuntimeLoggingOptions(std::allocator_arg_t, Allocator, const RuntimeLoggingOptions&);
    RuntimeLoggingOptions(std::allocator_arg_t, Allocator, RuntimeLoggingOptions&&);
    RuntimeLoggingOptions(const RuntimeLoggingOptions&) = delete;
    RuntimeLoggingOptions(RuntimeLoggingOptions&&) noexcept = default;

    Memory memory_resource() const noexcept {
        return model_names.get_allocator().resource();
    }
};

struct RuntimeLoggingError final : std::exception {
    using allocator_type = Allocator;
    RuntimeLoggingError() = default;

    RuntimeLoggingError(std::allocator_arg_t, Allocator, const RuntimeLoggingError&) {}

    static constexpr std::string_view message = "Runtime logging initialization failed";

    const char* what() const noexcept override {
        return "Runtime logging initialization failed";
    }

    bool operator==(const RuntimeLoggingError&) const noexcept {
        return true;
    }
};

Result<std::uint64_t, RuntimeLoggingError> parse_log_size(Memory, std::string_view);

namespace detail {
struct RuntimeLoggingConfig;
}

// Allocate with the owning Context's make_resource(). Configuration uses that
// allocator; each write borrows explicit scratch storage and already safe fields.
class RuntimeLogger final {
private:
    Memory memory_;
    String log_name_, log_format_;
    std::optional<String> path_;
    std::uint64_t max_size_;
    std::uint32_t max_files_;
    String stream_;
    mutable std::shared_mutex configuration_gate_;
    mutable std::mutex gate_;

public:
    using allocator_type = Allocator;
    RuntimeLogger(std::allocator_arg_t, Allocator, const RuntimeLoggingOptions&);
    RuntimeLogger(const RuntimeLogger&) = delete;
    RuntimeLogger& operator=(const RuntimeLogger&) = delete;
    const String& log_name;
    const String& log_format;
    const std::optional<String>& path;
    const std::uint64_t& max_size;
    const std::uint32_t& max_files;

    // Caller-exclusive configuration changes. Strings remain in this logger's
    // domain; current field views are borrows invalidated by mutation/close.
    void set_log_name(std::string_view);
    void set_log_format(std::string_view);
    void set_path(std::optional<std::string_view>);
    void set_max_size(std::uint64_t);
    void set_max_files(std::uint32_t);

    bool write(Memory,
               std::string_view level,
               std::string_view event,
               std::string_view message,
               const Json& safe_fields) const noexcept;

    bool sql(Memory, const SqlLogEntry&) const noexcept;
    bool audit(Memory, const SafeAuditEvent&) const noexcept;

    Memory memory_resource() const noexcept {
        return memory_;
    }

private:
    RuntimeLogger(Memory, detail::RuntimeLoggingConfig);
    Json record(Memory, std::string_view, std::string_view, std::string_view, const Json&) const;
    void emit(Memory, const Json&) const;
    std::unique_lock<std::shared_mutex> configuration_access();
};
}
