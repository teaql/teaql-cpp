#pragma once
#include <teaql/runtime/context.hpp>
#include <charconv>
#include <source_location>

namespace teaql {
struct SampleDataLogMetadata {
    static constexpr std::string_view level = "INFO";
    std::string_view target;
    std::source_location location;
};

struct SampleDataLogRecord {
    using allocator_type = Allocator;
    static constexpr std::string_view level = SampleDataLogMetadata::level;
    String target, message;
    std::source_location location;

    SampleDataLogRecord(std::allocator_arg_t,
                        Allocator a,
                        const SampleDataLogMetadata& metadata,
                        String&& text)
        : target(metadata.target, a.resource()), message(std::move(text), a.resource()),
          location(metadata.location) {}

    SampleDataLogRecord(std::allocator_arg_t, Allocator a, const SampleDataLogRecord& other)
        : target(other.target, a.resource()), message(other.message, a.resource()),
          location(other.location) {}

    SampleDataLogRecord(std::allocator_arg_t, Allocator a, SampleDataLogRecord&& other)
        : SampleDataLogRecord(detail::move_to(a.resource(), std::move(other))) {}

    SampleDataLogRecord(const SampleDataLogRecord&) = delete;
    SampleDataLogRecord(SampleDataLogRecord&&) noexcept = default;

    SampleDataLogRecord& operator=(SampleDataLogRecord&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const noexcept {
        return message.get_allocator().resource();
    }

    SampleDataLogMetadata metadata() const noexcept {
        return {target, location};
    }
};

// Application-owned adapter for the original sample module's Info log facade.
// The message is a callback borrow; retained text needs an explicit scoped copy.
class SampleDataLogSink {
public:
    virtual ~SampleDataLogSink() = default;
    virtual Memory memory_resource() const noexcept = 0;

    virtual bool enabled(const UserContext&) const {
        return true;
    }

    virtual bool enabled(const UserContext& user_context, const SampleDataLogMetadata&) const {
        return enabled(user_context);
    }

    virtual void info(const UserContext& user_context, std::string_view message) const = 0;

    virtual void on_record(const UserContext& user_context,
                           const SampleDataLogRecord& record) const {
        info(user_context, record.message);
    }
};

namespace detail {
inline void sample_log_number(String& message, std::uint64_t value) {
    char buffer[32];
    auto converted = std::to_chars(buffer, buffer + sizeof(buffer), value);
    message.append(buffer, converted.ptr);
}

template <class Format>
void sample_info(const UserContext& user_context, Format&& format) {
    auto* sink = user_context.get_resource<SampleDataLogSink>();
    if (!sink) {
        return;
    }
    CheckerCallScope context_call(checker_call_arena(user_context));
    CheckerCallScope owner_call(resource_arena(sink->memory_resource()));
    if (!sink->enabled(user_context)) {
        return;
    }
    auto message = std::invoke(std::forward<Format>(format), user_context.memory_resource());
    sink->info(user_context, message);
}

template <class Format>
void sample_info(const UserContext& user_context,
                 const std::optional<String>& target,
                 Format&& format,
                 std::source_location location = std::source_location::current()) {
    if (!target) {
        sample_info(user_context, std::forward<Format>(format));
        return;
    }
    if (target->get_allocator().resource() != user_context.memory_resource()) {
        throw std::invalid_argument("sample log target must use its UserContext");
    }
    auto* sink = user_context.get_resource<SampleDataLogSink>();
    if (!sink) {
        return;
    }
    CheckerCallScope context_call(checker_call_arena(user_context));
    CheckerCallScope owner_call(resource_arena(sink->memory_resource()));
    SampleDataLogMetadata metadata{*target, location};
    if (!sink->enabled(user_context, metadata)) {
        return;
    }
    auto message = std::invoke(std::forward<Format>(format), user_context.memory_resource());
    auto& record = user_context.make<SampleDataLogRecord>(metadata, std::move(message));
    sink->on_record(user_context, record);
}
}
}
