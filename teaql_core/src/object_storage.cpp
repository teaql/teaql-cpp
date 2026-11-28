#include <teaql/core/object_storage.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/system_time_debug.hpp>
#include <algorithm>

namespace teaql {
namespace {
bool utf8(std::string_view value) {
    for (std::size_t i = 0; i < value.size();) {
        auto lead = static_cast<unsigned char>(value[i]);
        if (lead < 0x80) {
            ++i;
            continue;
        }
        unsigned count = lead >= 0xc2 && lead <= 0xdf   ? 2
                         : lead >= 0xe0 && lead <= 0xef ? 3
                         : lead >= 0xf0 && lead <= 0xf4 ? 4
                                                        : 0;
        if (!count || count > value.size() - i) {
            return false;
        }
        for (unsigned j = 1; j < count; ++j) {
            auto next = static_cast<unsigned char>(value[i + j]);
            if ((next & 0xc0) != 0x80 ||
                (j == 1 && ((lead == 0xe0 && next < 0xa0) || (lead == 0xed && next >= 0xa0) ||
                            (lead == 0xf0 && next < 0x90) || (lead == 0xf4 && next >= 0x90)))) {
                return false;
            }
        }
        i += count;
    }
    return true;
}

bool header(std::string_view value) {
    return !value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) {
        return c >= 32 && c <= 126;
    });
}

bool controls(std::string_view text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        auto c = static_cast<unsigned char>(text[i]);
        if (c < 32 || c == 127 ||
            (c == 0xc2 && i + 1 < text.size() && static_cast<unsigned char>(text[i + 1]) >= 0x80 &&
             static_cast<unsigned char>(text[i + 1]) <= 0x9f)) {
            return true;
        }
    }
    return false;
}

constexpr StorageError invalid() {
    return {StorageErrorCode::InvalidInput};
}
}

std::string_view as_str(StorageErrorCode code) noexcept {
    switch (code) {
    case StorageErrorCode::InvalidInput:
        return "InvalidInput";
    case StorageErrorCode::NotConfigured:
        return "NotConfigured";
    case StorageErrorCode::NotFound:
        return "NotFound";
    case StorageErrorCode::AccessDenied:
        return "AccessDenied";
    case StorageErrorCode::Conflict:
        return "Conflict";
    case StorageErrorCode::Timeout:
        return "Timeout";
    case StorageErrorCode::Unavailable:
        return "Unavailable";
    case StorageErrorCode::Unsupported:
        return "Unsupported";
    case StorageErrorCode::TooLarge:
        return "TooLarge";
    case StorageErrorCode::Io:
        return "Io";
    }
    std::terminate();
}

String display_string(Memory memory, StorageError error) {
    String result("Object storage: ", memory);
    result += as_str(error.code);
    return result;
}

ObjectKey::ObjectKey(Memory memory, std::string_view value) : value_(value, memory) {}

Result<ObjectKey, StorageError> ObjectKey::create(Memory memory, std::string_view value) {
    if (value.empty() || value.size() > 1024 || !utf8(value) || controls(value)) {
        return Result<ObjectKey, StorageError>::err(memory, invalid());
    }
    return Result<ObjectKey, StorageError>::ok(memory, ObjectKey(memory, value));
}

ObjectKey::ObjectKey(std::allocator_arg_t, Allocator a, const ObjectKey& other)
    : value_(other.value_, a.resource()) {}

ObjectKey::ObjectKey(std::allocator_arg_t, Allocator a, ObjectKey&& other)
    : ObjectKey(detail::move_to(a.resource(), std::move(other))) {}

ObjectKey& ObjectKey::operator=(ObjectKey&& other) {
    return detail::assign_scoped(*this, std::move(other));
}

PutOptions::PutOptions(Memory memory, std::uint64_t size, WriteMode mode)
    : size_(size), mode_(mode), content_type_("application/octet-stream", memory),
      metadata_(memory) {}

Result<PutOptions, StorageError>
PutOptions::create(Memory memory, std::uint64_t size, WriteMode mode) {
    if (size > MAX_PUT_SIZE) {
        return Result<PutOptions, StorageError>::err(memory, {StorageErrorCode::TooLarge});
    }
    return Result<PutOptions, StorageError>::ok(memory, PutOptions(memory, size, mode));
}

PutOptions::PutOptions(std::allocator_arg_t, Allocator a, const PutOptions& other)
    : size_(other.size_), mode_(other.mode_), content_type_(other.content_type_, a.resource()),
      metadata_(other.metadata_, a.resource()) {}

PutOptions::PutOptions(std::allocator_arg_t, Allocator a, PutOptions&& other)
    : PutOptions(detail::move_to(a.resource(), std::move(other))) {}

PutOptions& PutOptions::operator=(PutOptions&& other) {
    return detail::assign_scoped(*this, std::move(other));
}

Result<PutOptions, StorageError> PutOptions::with_content_type(std::string_view value) const {
    auto memory = memory_resource();
    if (!header(value)) {
        return Result<PutOptions, StorageError>::err(memory, invalid());
    }
    auto result = detail::clone_in(memory, *this);
    result.content_type_ = value;
    return Result<PutOptions, StorageError>::ok(memory, std::move(result));
}

Result<PutOptions, StorageError> PutOptions::with_metadata(const StorageMetadata& values) const {
    auto memory = memory_resource();
    for (const auto& [key, value] : values) {
        if (key.empty() || key.front() == '-' ||
            !std::all_of(key.begin(),
                         key.end(),
                         [](unsigned char c) {
                             return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
                         }) ||
            !header(value)) {
            return Result<PutOptions, StorageError>::err(memory, invalid());
        }
    }
    auto result = detail::clone_in(memory, *this);
    result.metadata_ = values;
    return Result<PutOptions, StorageError>::ok(memory, std::move(result));
}

ObjectMetadata::ObjectMetadata(std::allocator_arg_t,
                               Allocator a,
                               const ObjectKey& key,
                               std::uint64_t size)
    : key(std::allocator_arg, a, key), size(size), custom_metadata(a.resource()) {}

ObjectMetadata::ObjectMetadata(std::allocator_arg_t, Allocator a, const ObjectMetadata& other)
    : key(std::allocator_arg, a, other.key), size(other.size),
      content_type(detail::clone_in(a.resource(), other.content_type)),
      etag(detail::clone_in(a.resource(), other.etag)), last_modified(other.last_modified),
      custom_metadata(other.custom_metadata, a.resource()) {}

ObjectMetadata::ObjectMetadata(std::allocator_arg_t, Allocator a, ObjectMetadata&& other)
    : ObjectMetadata(detail::move_to(a.resource(), std::move(other))) {}

ObjectMetadata& ObjectMetadata::operator=(ObjectMetadata&& other) {
    return detail::assign_scoped(*this, std::move(other));
}

ContentStream::ContentStream(std::allocator_arg_t, Allocator a, AsyncStream<StorageChunk>& stream)
    : memory_(a.resource()), stream_(&stream), state_(detail::async_arena(memory_).context_state()),
      binding_(std::in_place, std::allocator_arg, a, stream) {
    if (stream.memory_resource() != memory_) {
        throw std::invalid_argument("Content stream must belong to its explicit Context");
    }
}

ContentStream::ContentStream(std::allocator_arg_t, Allocator a, ContentStream&& other)
    : memory_(a.resource()), stream_(nullptr), state_(nullptr) {
    if (memory_ != other.memory_) {
        throw std::invalid_argument("Live content streams cannot be copied into another Context");
    }
    if (other.stream_) {
        (void)other.get();
    }
    stream_ = std::exchange(other.stream_, nullptr);
    state_ = other.state_;
    binding_ = std::move(other.binding_);
    other.binding_.reset();
}

ContentStream::ContentStream(ContentStream&& other) noexcept
    : memory_(other.memory_), stream_(std::exchange(other.stream_, nullptr)), state_(other.state_),
      binding_(std::move(other.binding_)) {
    other.binding_.reset();
}

ContentStream& ContentStream::operator=(ContentStream&& other) {
    if (this != &other) {
        if (memory_ != other.memory_) {
            throw std::invalid_argument("Live content streams cannot change Context");
        }
        reset();
        stream_ = std::exchange(other.stream_, nullptr);
        state_ = other.state_;
        binding_ = std::move(other.binding_);
        other.binding_.reset();
    }
    return *this;
}

ContentStream::~ContentStream() {
    reset();
}

AsyncStream<StorageChunk>& ContentStream::get() const {
    if (!stream_ || !binding_) {
        throw std::logic_error("Content stream was moved or closed");
    }
    return const_cast<AsyncStream<StorageChunk>&>(binding_->get());
}

StreamPoll<StorageChunk> ContentStream::poll_next() {
    return get().poll_next();
}

StorageChunk ContentStream::take_item() {
    return get().take_item();
}

void ContentStream::reset() noexcept {
    auto* stream = std::exchange(stream_, nullptr);
    if (stream && (!state_ || (state_->phase != detail::ContextState::Phase::Closed &&
                               state_->phase != detail::ContextState::Phase::Constructing))) {
        // Kernel cleanup during Closing is valid before registered destruction.
        // Closed User metadata is checked before touching its reclaimed arena.
        auto* arena = static_cast<Arena*>(memory_);
        arena->check_thread();
        if (!arena->closed()) {
            stream->cancel();
        }
    }
    binding_.reset();
}

ObjectContent::ObjectContent(std::allocator_arg_t,
                             Allocator a,
                             ObjectMetadata metadata,
                             ContentStream stream)
    : metadata(std::allocator_arg, a, std::move(metadata)),
      stream(std::allocator_arg, a, std::move(stream)) {}

ObjectContent::ObjectContent(std::allocator_arg_t, Allocator a, ObjectContent&& other)
    : ObjectContent(std::allocator_arg, a, std::move(other.metadata), std::move(other.stream)) {}

ObjectContent& ObjectContent::operator=(ObjectContent&& other) {
    return detail::assign_scoped(*this, std::move(other));
}

ReadUrlOptions::ReadUrlOptions(std::allocator_arg_t, Allocator a) : resource_(a.resource()) {}

Result<ReadUrlOptions, StorageError> ReadUrlOptions::create(Memory memory,
                                                            SystemDuration lifetime) {
    if (!lifetime.seconds || lifetime.seconds > 604800 || lifetime.nanos) {
        return Result<ReadUrlOptions, StorageError>::err(memory, invalid());
    }
    ReadUrlOptions result(std::allocator_arg, Allocator(memory));
    result.lifetime_ = lifetime;
    return Result<ReadUrlOptions, StorageError>::ok(memory, std::move(result));
}

ReadUrlOptions::ReadUrlOptions(std::allocator_arg_t, Allocator a, const ReadUrlOptions& other)
    : resource_(a.resource()), lifetime_(other.lifetime_),
      content_disposition_(detail::clone_in(a.resource(), other.content_disposition_)) {}

ReadUrlOptions::ReadUrlOptions(std::allocator_arg_t, Allocator a, ReadUrlOptions&& other)
    : ReadUrlOptions(detail::move_to(a.resource(), std::move(other))) {}

ReadUrlOptions& ReadUrlOptions::operator=(ReadUrlOptions&& other) {
    return detail::assign_scoped(*this, std::move(other));
}

Result<ReadUrlOptions, StorageError>
ReadUrlOptions::with_disposition(Disposition disposition,
                                 std::optional<std::string_view> filename) const {
    if (filename &&
        (!header(*filename) || filename->find_first_of("/\\\"") != std::string_view::npos)) {
        return Result<ReadUrlOptions, StorageError>::err(resource_, invalid());
    }
    auto result = detail::clone_in(resource_, *this);
    result.content_disposition_.emplace(
        disposition == Disposition::Inline ? "inline" : "attachment", resource_);
    if (filename) {
        *result.content_disposition_ += "; filename=\"";
        *result.content_disposition_ += *filename;
        *result.content_disposition_ += '"';
    }
    return Result<ReadUrlOptions, StorageError>::ok(resource_, std::move(result));
}

std::optional<std::string_view> ReadUrlOptions::content_disposition() const noexcept {
    return content_disposition_ ? std::optional<std::string_view>(*content_disposition_)
                                : std::nullopt;
}

ObjectReadUrl::ObjectReadUrl(std::allocator_arg_t,
                             Allocator a,
                             std::string_view url,
                             SystemTime expires)
    : expires_at(expires), url_(url, a.resource()) {
    if (!utf8(url)) {
        throw std::invalid_argument("Object URL must be UTF-8");
    }
}

ObjectReadUrl::ObjectReadUrl(std::allocator_arg_t, Allocator a, const ObjectReadUrl& other)
    : ObjectReadUrl(std::allocator_arg, a, other.url_, other.expires_at) {}

ObjectReadUrl::ObjectReadUrl(std::allocator_arg_t, Allocator a, ObjectReadUrl&& other)
    : ObjectReadUrl(detail::move_to(a.resource(), std::move(other))) {}

ObjectReadUrl& ObjectReadUrl::operator=(ObjectReadUrl&& other) {
    return detail::assign_scoped(*this, std::move(other));
}

void write_debug(DebugWriter& out, StorageErrorCode code) {
    out.raw(as_str(code));
}

void write_debug(DebugWriter& out, StorageError value) {
    out.tuple("StorageError", [&](auto& fields) {
        write_debug(fields, value.code);
    });
}

void write_debug(DebugWriter& out, WriteMode value) {
    out.raw(value == WriteMode::CreateOnly ? "CreateOnly" : "Replace");
}

void write_debug(DebugWriter& out, Disposition value) {
    out.raw(value == Disposition::Inline ? "Inline" : "Attachment");
}

void write_debug(DebugWriter& out, const ObjectKey&) {
    out.raw("ObjectKey[masked]");
}

void write_debug(DebugWriter& out, const PutOptions& value) {
    out.raw("PutOptions[size=");
    out.integer(value.size());
    out.raw(", mode=");
    write_debug(out, value.mode());
    out.raw(", details=masked]");
}

void write_debug(DebugWriter& out, const ObjectMetadata& value) {
    out.raw("ObjectMetadata[size=");
    out.integer(value.size);
    out.raw(", details=masked]");
}

void write_debug(DebugWriter& out, const ObjectReadUrl& value) {
    out.raw("ObjectReadUrl[url=masked, expires_at=");
    write_debug(out, value.expires_at);
    out.raw("]");
}
}
