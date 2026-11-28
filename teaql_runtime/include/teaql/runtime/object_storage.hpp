#pragma once
#include <teaql/core/object_storage.hpp>
#include <teaql/runtime/resources.hpp>

namespace teaql {
class UserContext;

namespace detail {
struct ObjectStorageBinding;
class StorageReceipt;
template <class T>
class StorageOperation;
class StorageGetBytesOperation;
}

class StorageInvocation {
public:
    const UserContext& context() const noexcept {
        return context_;
    }

    std::string_view comment() const noexcept {
        return comment_;
    }

private:
    template <class T>
    friend class detail::StorageOperation;

    StorageInvocation(const UserContext& context, std::string_view comment)
        : context_(context), comment_(comment) {}

    const UserContext& context_;
    std::string_view comment_;
};

template <class T>
using StorageOperation = AsyncOperation<Result<T, StorageError>>;

class ObjectStorageProvider {
public:
    virtual ~ObjectStorageProvider() = default;
    virtual Memory memory_resource() const noexcept = 0;
    virtual StorageOperation<ObjectMetadata>&
    put(const StorageInvocation&, const ObjectKey&, ContentStream, const PutOptions&) const = 0;
    virtual StorageOperation<ObjectContent>& get(const StorageInvocation&,
                                                 const ObjectKey&) const = 0;
    virtual StorageOperation<std::optional<ObjectMetadata>>& head(const StorageInvocation&,
                                                                  const ObjectKey&) const = 0;
    // The Rust method is `delete`, which is a C++ keyword.
    virtual StorageOperation<std::monostate>& delete_object(const StorageInvocation&,
                                                            const ObjectKey&) const = 0;
    virtual StorageOperation<ObjectReadUrl>&
    get_read_url(const StorageInvocation&, const ObjectKey&, const ReadUrlOptions&) const = 0;
};

// Call-duration diagnostic borrow. Retaining observers copy into their explicit
// owner. Keys, URLs, bodies, provider responses and metadata never enter events.
struct StorageEvent {
    using allocator_type = Allocator;
    String operation, comment, trace_id, outcome;
    SystemDuration elapsed;
    StorageEvent(std::allocator_arg_t,
                 Allocator,
                 std::string_view operation,
                 std::string_view comment,
                 std::string_view trace_id,
                 std::string_view outcome,
                 SystemDuration);
    StorageEvent(std::allocator_arg_t, Allocator, const StorageEvent&);
    StorageEvent(std::allocator_arg_t, Allocator, StorageEvent&&);
    StorageEvent(const StorageEvent&) = delete;
    StorageEvent(StorageEvent&&) noexcept = default;
    StorageEvent& operator=(StorageEvent&&);

    Memory memory_resource() const noexcept {
        return comment.get_allocator().resource();
    }
};

class ObjectStorageObserver {
public:
    virtual ~ObjectStorageObserver() = default;
    virtual Memory memory_resource() const noexcept = 0;
    virtual void record(const StorageEvent&) const = 0;
};

// A checked Context borrow. Request methods snapshot their dynamic input into
// that Context and return lazy operations; no facade extends its lifetime.
class ObjectStorage {
public:
    using allocator_type = Allocator;
    ObjectStorage(std::allocator_arg_t, Allocator, const ObjectStorage&);
    ObjectStorage(std::allocator_arg_t, Allocator, ObjectStorage&&);
    ObjectStorage(const ObjectStorage&) = default;
    ObjectStorage(ObjectStorage&&) noexcept = default;
    ObjectStorage& operator=(const ObjectStorage&) = delete;
    ObjectStorage& operator=(ObjectStorage&&) = delete;
    StorageOperation<ObjectMetadata>& put(const ObjectKey&, ContentStream, const PutOptions&) const;
    StorageOperation<ObjectMetadata>&
    put_bytes(const ObjectKey&, std::span<const std::uint8_t>, const PutOptions&) const;
    StorageOperation<ObjectContent>& get(const ObjectKey&) const;
    StorageOperation<StorageBytes>& get_bytes(const ObjectKey&, std::size_t maximum_bytes) const;
    StorageOperation<std::optional<ObjectMetadata>>& head(const ObjectKey&) const;
    StorageOperation<bool>& exists(const ObjectKey&) const;
    StorageOperation<std::monostate>& delete_object(const ObjectKey&) const;
    StorageOperation<ObjectReadUrl>& get_read_url(const ObjectKey&, const ReadUrlOptions&) const;
    Memory memory_resource() const;

private:
    friend class UserContext;
    friend class detail::StorageGetBytesOperation;
    ObjectStorage(Memory, detail::ObjectStorageBinding&);
    ArenaBorrow<detail::ObjectStorageBinding> binding_;
};

void write_debug(DebugWriter&, const StorageEvent&);
}
