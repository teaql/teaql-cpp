#pragma once
#include <teaql/core/result.hpp>
#include <teaql/core/system_time.hpp>
#include <teaql/async/stream.hpp>
#include <teaql/memory/object_borrow.hpp>
#include <map>
#include <span>

namespace teaql {
class DebugWriter;

inline constexpr std::uint64_t MAX_PUT_SIZE = 5ULL * 1024 * 1024 * 1024;
enum class StorageErrorCode {
    InvalidInput,
    NotConfigured,
    NotFound,
    AccessDenied,
    Conflict,
    Timeout,
    Unavailable,
    Unsupported,
    TooLarge,
    Io
};

struct StorageError {
    StorageErrorCode code;
    bool operator==(const StorageError&) const = default;
};

std::string_view as_str(StorageErrorCode) noexcept;
String display_string(Memory, StorageError);
enum class WriteMode { CreateOnly, Replace };
enum class Disposition { Inline, Attachment };
using StorageBytes = Vector<std::uint8_t>;
using StorageMetadata = std::pmr::map<String, String, std::less<>>;
using StorageChunk = Result<StorageBytes, StorageError>;

class ObjectKey {
public:
    using allocator_type = Allocator;
    static Result<ObjectKey, StorageError> create(Memory, std::string_view);
    ObjectKey(std::allocator_arg_t, Allocator, const ObjectKey&);
    ObjectKey(std::allocator_arg_t, Allocator, ObjectKey&&);
    ObjectKey(const ObjectKey&) = delete;
    ObjectKey(ObjectKey&&) noexcept = default;
    ObjectKey& operator=(ObjectKey&&);

    std::string_view as_str() const noexcept {
        return value_;
    }

    Memory memory_resource() const noexcept {
        return value_.get_allocator().resource();
    }

    bool operator==(const ObjectKey&) const = default;

private:
    ObjectKey(Memory, std::string_view);
    String value_;
};

class PutOptions {
public:
    using allocator_type = Allocator;
    static Result<PutOptions, StorageError> create(Memory, std::uint64_t, WriteMode);
    PutOptions(std::allocator_arg_t, Allocator, const PutOptions&);
    PutOptions(std::allocator_arg_t, Allocator, PutOptions&&);
    PutOptions(const PutOptions&) = delete;
    PutOptions(PutOptions&&) noexcept = default;
    PutOptions& operator=(PutOptions&&);
    Result<PutOptions, StorageError> with_content_type(std::string_view) const;
    Result<PutOptions, StorageError> with_metadata(const StorageMetadata&) const;

    std::uint64_t size() const noexcept {
        return size_;
    }

    WriteMode mode() const noexcept {
        return mode_;
    }

    std::string_view content_type() const noexcept {
        return content_type_;
    }

    const StorageMetadata& metadata() const noexcept {
        return metadata_;
    }

    Memory memory_resource() const noexcept {
        return content_type_.get_allocator().resource();
    }

private:
    PutOptions(Memory, std::uint64_t, WriteMode);
    std::uint64_t size_;
    WriteMode mode_;
    String content_type_;
    StorageMetadata metadata_;
};

struct ObjectMetadata {
    using allocator_type = Allocator;
    ObjectKey key;
    std::uint64_t size;
    std::optional<String> content_type, etag;
    std::optional<SystemTime> last_modified;
    StorageMetadata custom_metadata;
    ObjectMetadata(std::allocator_arg_t, Allocator, const ObjectKey&, std::uint64_t);
    ObjectMetadata(std::allocator_arg_t, Allocator, const ObjectMetadata&);
    ObjectMetadata(std::allocator_arg_t, Allocator, ObjectMetadata&&);
    ObjectMetadata(const ObjectMetadata&) = delete;
    ObjectMetadata(ObjectMetadata&&) noexcept = default;
    ObjectMetadata& operator=(ObjectMetadata&&);

    Memory memory_resource() const noexcept {
        return key.memory_resource();
    }
};

// Exclusive consumer of a Context-owned asynchronous byte stream. Moving this
// handle transfers responsibility to close it; it never extends Context life.
// Adopting a stream transfers its sole consumer, just like unique_ptr adoption.
class ContentStream {
public:
    using allocator_type = Allocator;
    ContentStream(std::allocator_arg_t, Allocator, AsyncStream<StorageChunk>&);
    ContentStream(std::allocator_arg_t, Allocator, ContentStream&&);
    ContentStream(std::allocator_arg_t, Allocator, const ContentStream&) = delete;
    ContentStream(const ContentStream&) = delete;
    ContentStream(ContentStream&&) noexcept;
    ContentStream& operator=(ContentStream&&);
    ~ContentStream();
    AsyncStream<StorageChunk>& get() const;
    StreamPoll<StorageChunk> poll_next();
    StorageChunk take_item();
    void reset() noexcept;

    Memory memory_resource() const noexcept {
        return memory_;
    }

private:
    Memory memory_;
    AsyncStream<StorageChunk>* stream_;
    const detail::ContextState* state_;
    std::optional<ArenaBorrow<AsyncStream<StorageChunk>>> binding_;
};

struct ObjectContent {
    using allocator_type = Allocator;
    ObjectMetadata metadata;
    ContentStream stream;
    ObjectContent(std::allocator_arg_t, Allocator, ObjectMetadata, ContentStream);
    ObjectContent(std::allocator_arg_t, Allocator, ObjectContent&&);
    ObjectContent(std::allocator_arg_t, Allocator, const ObjectContent&) = delete;
    ObjectContent(const ObjectContent&) = delete;
    ObjectContent(ObjectContent&&) noexcept = default;
    ObjectContent& operator=(ObjectContent&&);

    Memory memory_resource() const noexcept {
        return metadata.memory_resource();
    }
};

class ReadUrlOptions {
public:
    using allocator_type = Allocator;
    ReadUrlOptions(std::allocator_arg_t, Allocator);
    static Result<ReadUrlOptions, StorageError> create(Memory, SystemDuration);
    ReadUrlOptions(std::allocator_arg_t, Allocator, const ReadUrlOptions&);
    ReadUrlOptions(std::allocator_arg_t, Allocator, ReadUrlOptions&&);
    ReadUrlOptions(const ReadUrlOptions&) = delete;
    ReadUrlOptions(ReadUrlOptions&&) noexcept = default;
    ReadUrlOptions& operator=(ReadUrlOptions&&);
    Result<ReadUrlOptions, StorageError>
    with_disposition(Disposition, std::optional<std::string_view> filename) const;

    SystemDuration lifetime() const noexcept {
        return lifetime_;
    }

    std::optional<std::string_view> content_disposition() const noexcept;

    Memory memory_resource() const noexcept {
        return resource_;
    }

private:
    Memory resource_;
    SystemDuration lifetime_{300, 0};
    std::optional<String> content_disposition_;
};

class ObjectReadUrl {
public:
    using allocator_type = Allocator;
    ObjectReadUrl(std::allocator_arg_t, Allocator, std::string_view, SystemTime);
    ObjectReadUrl(std::allocator_arg_t, Allocator, const ObjectReadUrl&);
    ObjectReadUrl(std::allocator_arg_t, Allocator, ObjectReadUrl&&);
    ObjectReadUrl(const ObjectReadUrl&) = delete;
    ObjectReadUrl(ObjectReadUrl&&) noexcept = default;
    ObjectReadUrl& operator=(ObjectReadUrl&&);

    std::string_view as_str() const noexcept {
        return url_;
    }

    Memory memory_resource() const noexcept {
        return url_.get_allocator().resource();
    }

    SystemTime expires_at;

private:
    String url_;
};

void write_debug(DebugWriter&, StorageErrorCode);
void write_debug(DebugWriter&, StorageError);
void write_debug(DebugWriter&, WriteMode);
void write_debug(DebugWriter&, Disposition);
void write_debug(DebugWriter&, const ObjectKey&);
void write_debug(DebugWriter&, const PutOptions&);
void write_debug(DebugWriter&, const ObjectMetadata&);
void write_debug(DebugWriter&, const ObjectReadUrl&);

namespace object_storage {
using Bytes = StorageBytes;
using ::teaql::ContentStream;
using ::teaql::Disposition;
using ::teaql::MAX_PUT_SIZE;
using ::teaql::ObjectContent;
using ::teaql::ObjectKey;
using ::teaql::ObjectMetadata;
using ::teaql::ObjectReadUrl;
using ::teaql::PutOptions;
using ::teaql::ReadUrlOptions;
using ::teaql::StorageError;
using ::teaql::StorageErrorCode;
using ::teaql::WriteMode;
}
}
