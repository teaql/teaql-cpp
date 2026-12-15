#include <teaql/runtime/object_storage.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/context_binding.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/system_time_debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/text.hpp>
#include <chrono>
#include <iostream>
#include <locale>
#include <syncstream>

namespace teaql {
StorageEvent::StorageEvent(std::allocator_arg_t,
                           Allocator a,
                           std::string_view operation,
                           std::string_view comment,
                           std::string_view trace_id,
                           std::string_view outcome,
                           SystemDuration elapsed)
    : operation(operation, a.resource()), comment(comment, a.resource()),
      trace_id(trace_id, a.resource()), outcome(outcome, a.resource()), elapsed(elapsed) {}

StorageEvent::StorageEvent(std::allocator_arg_t, Allocator a, const StorageEvent& other)
    : StorageEvent(std::allocator_arg,
                   a,
                   other.operation,
                   other.comment,
                   other.trace_id,
                   other.outcome,
                   other.elapsed) {}

StorageEvent::StorageEvent(std::allocator_arg_t, Allocator a, StorageEvent&& other)
    : StorageEvent(detail::move_to(a.resource(), std::move(other))) {}

StorageEvent& StorageEvent::operator=(StorageEvent&& other) {
    return detail::assign_scoped(*this, std::move(other));
}

namespace detail {
namespace {
String safe_text(Memory memory, std::string_view value) {
    String result(memory);
    for (std::size_t i = 0; i < value.size(); ++i) {
        auto c = static_cast<unsigned char>(value[i]);
        if (c < 32 || c == 127) {
            result += ' ';
            continue;
        }
        if (c == 0xc2 && i + 1 < value.size() && static_cast<unsigned char>(value[i + 1]) >= 0x80 &&
            static_cast<unsigned char>(value[i + 1]) <= 0x9f) {
            result += ' ';
            ++i;
            continue;
        }
        result += value[i];
    }
    return result;
}

template <class T>
T bound_copy(Memory memory, const T& input) {
    if (!resource_arena(input.memory_resource()).can_lend_to(resource_arena(memory))) {
        throw std::invalid_argument("Object storage input requires an explicit destination copy");
    }
    return clone_in(memory, input);
}

std::string_view failure_type(StorageErrorCode code) {
    switch (code) {
    case StorageErrorCode::InvalidInput:
        return "object_storage_InvalidInput";
    case StorageErrorCode::NotConfigured:
        return "object_storage_NotConfigured";
    case StorageErrorCode::NotFound:
        return "object_storage_NotFound";
    case StorageErrorCode::AccessDenied:
        return "object_storage_AccessDenied";
    case StorageErrorCode::Conflict:
        return "object_storage_Conflict";
    case StorageErrorCode::Timeout:
        return "object_storage_Timeout";
    case StorageErrorCode::Unavailable:
        return "object_storage_Unavailable";
    case StorageErrorCode::Unsupported:
        return "object_storage_Unsupported";
    case StorageErrorCode::TooLarge:
        return "object_storage_TooLarge";
    case StorageErrorCode::Io:
        return "object_storage_Io";
    }
    std::terminate();
}

class ConsoleStorageObserver final : public ObjectStorageObserver {
public:
    using allocator_type = Allocator;

    ConsoleStorageObserver(std::allocator_arg_t, Allocator a) : memory_(a.resource()) {}

    Memory memory_resource() const noexcept override {
        return memory_;
    }

    void record(const StorageEvent& event) const override {
        // The locked source's fallback is independent of LogManager switches.
        std::basic_osyncstream<char, std::char_traits<char>, std::pmr::polymorphic_allocator<char>>
            output(std::cerr, std::pmr::polymorphic_allocator<char>(memory_));
        output.imbue(std::locale::classic());
        output << "[ObjectStorage] operation=" << event.operation << " comment=" << event.comment
               << " trace=" << event.trace_id << " outcome=" << event.outcome << " elapsed_ms=";
        const auto write_duration = [&]() {
            if (event.elapsed.seconds <= std::numeric_limits<std::uint64_t>::max() / 1000 - 1) {
                output << event.elapsed.seconds * 1000 + event.elapsed.nanos / 1000000;
                return;
            }
            // Keep Rust's u128 millisecond display without a compiler extension.
            output << event.elapsed.seconds;
            auto millis = event.elapsed.nanos / 1000000;
            output << char('0' + millis / 100) << char('0' + millis / 10 % 10)
                   << char('0' + millis % 10);
        };
        write_duration();
        output << '\n';
    }

private:
    Memory memory_;
};
}

struct ObjectStorageBinding {
    using allocator_type = Allocator;
    ContextBinding context;
    ResourceBorrow<const ObjectStorageProvider> provider;
    String comment;

    ObjectStorageBinding(std::allocator_arg_t,
                         Allocator a,
                         const UserContext& user_context,
                         const ResourceBorrow<const ObjectStorageProvider>& provider,
                         std::string_view comment)
        : context(const_cast<UserContext&>(user_context)),
          provider(std::allocator_arg, a, provider), comment(comment, a.resource()) {}

    Memory memory_resource() const {
        return context.memory_resource();
    }
};

class StorageReceipt {
public:
    using allocator_type = Allocator;

    StorageReceipt(std::allocator_arg_t,
                   Allocator a,
                   const UserContext& user_context,
                   std::string_view operation,
                   std::string_view comment)
        : memory_(a.resource()), operation_(operation), comment_(safe_text(memory_, comment)),
          trace_id_(safe_text(memory_, user_context.trace_id())), started_(Clock::now()),
          scope_(user_context.start_runtime_operation(
              RuntimeOperation(std::allocator_arg, a, "object_storage", operation))),
          observer_(observer(user_context, memory_)) {}

    ~StorageReceipt() {
        cancel();
    }

    FailOpenRuntimeTelemetryScope& scope() const noexcept {
        return scope_;
    }

    void finish(std::optional<StorageError> error = {}) noexcept {
        if (std::exchange(done_, true)) {
            return;
        }
        try {
            const auto complete_scope = [&]() {
                if (error) {
                    scope_.failure(failure_type(error->code));
                    return;
                }
                scope_.success(RuntimeAttributes(memory_));
            };
            complete_scope();
        } catch (...) {
        }
        record(error ? as_str(error->code) : "success");
    }

    void cancel() noexcept {
        if (std::exchange(done_, true)) {
            return;
        }
        try {
            scope_.failure("cancelled");
        } catch (...) {
        }
        record("cancelled");
    }

private:
    static ResourceBorrow<const ObjectStorageObserver> observer(const UserContext& user_context,
                                                                Memory memory) {
        auto existing = user_context.require_resource<ObjectStorageObserver>();
        if (existing) {
            return std::move(existing).value();
        }
        auto& arena = resource_arena(memory);
        auto& fallback = arena.make<ConsoleStorageObserver>();
        return ResourceBorrow<const ObjectStorageObserver>(
            std::allocator_arg, Allocator(memory), fallback, arena);
    }

    void record(std::string_view outcome) noexcept {
        try {
            auto duration = Clock::now() - started_;
            auto seconds = std::chrono::duration_cast<std::chrono::seconds>(duration);
            auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(duration - seconds);
            StorageEvent event(std::allocator_arg,
                               Allocator(memory_),
                               operation_,
                               comment_,
                               trace_id_,
                               outcome,
                               {static_cast<std::uint64_t>(seconds.count()),
                                static_cast<std::uint32_t>(nanos.count())});
            observer_.get().record(event);
        } catch (...) {
        }
    }

    using Clock = std::chrono::steady_clock;
    Memory memory_;
    std::string_view operation_;
    String comment_, trace_id_;
    Clock::time_point started_;
    FailOpenRuntimeTelemetryScope& scope_;
    ResourceBorrow<const ObjectStorageObserver> observer_;
    bool done_ = false;
};

class ObservedStorageStream {
public:
    using allocator_type = Allocator;
    static constexpr bool prioritize_context_close = true;

    ObservedStorageStream(std::allocator_arg_t,
                          Allocator a,
                          ContentStream stream,
                          std::uint64_t size,
                          StorageReceipt& receipt)
        : memory_(a.resource()), inner_(std::allocator_arg, a, std::move(stream)), remaining_(size),
          receipt_(receipt) {}

    std::optional<std::optional<StorageChunk>> poll_next(WakeSignal& wake) {
        if (ended_) {
            return std::optional<StorageChunk>{};
        }
        forwarding_.attach(inner_.get().wake_signal(), wake);
        // Only provider acquisition uses the receipt's scope.run. The source
        // deliberately does not activate that scope around content-stream polls.
        auto next = inner_.poll_next();
        if (next.kind == StreamPoll<StorageChunk>::Kind::Pending) {
            return {};
        }
        if (next.kind == StreamPoll<StorageChunk>::Kind::End) {
            close_inner();
            if (!remaining_) {
                receipt_.finish();
                return std::optional<StorageChunk>{};
            }
            return failure({StorageErrorCode::Io});
        }
        auto chunk = inner_.take_item();
        if (!chunk) {
            return failure(chunk.error());
        }
        if (chunk.value().size() > remaining_) {
            return failure({StorageErrorCode::Io});
        }
        remaining_ -= chunk.value().size();
        return std::optional<StorageChunk>(std::move(chunk));
    }

    void finish_and_wait() noexcept {
        close_inner();
    }

    void cancel_and_wait() noexcept {
        close_inner();
        receipt_.cancel();
    }

private:
    std::optional<std::optional<StorageChunk>> failure(StorageError error) {
        close_inner();
        receipt_.finish(error);
        return std::optional<StorageChunk>(StorageChunk::err(memory_, error));
    }

    void close_inner() noexcept {
        ended_ = true;
        inner_.reset();
        forwarding_.reset();
    }

    Memory memory_;
    ContentStream inner_;
    std::uint64_t remaining_;
    StorageReceipt& receipt_;
    WakeSignal::Forward forwarding_;
    bool ended_ = false;
};

template <class T>
class StorageOperation {
public:
    using allocator_type = Allocator;
    using Output = Result<T, StorageError>;

    StorageOperation(std::allocator_arg_t,
                     Allocator a,
                     const ObjectStorageBinding& binding,
                     const ObjectKey& key,
                     const PutOptions* put = nullptr,
                     const ReadUrlOptions* read = nullptr,
                     ContentStream* content = nullptr)
        : memory_(a.resource()),
          context_(std::allocator_arg, a, binding.context.get(), resource_arena(memory_)),
          provider_(std::allocator_arg, a, binding.provider), comment_(binding.comment, memory_),
          key_(bound_copy(memory_, key)), invocation_(context_.get(), comment_) {
        if (put) {
            put_.emplace(bound_copy(memory_, *put));
        }
        if (read) {
            read_.emplace(bound_copy(memory_, *read));
        }
        if (content) {
            content_.emplace(std::allocator_arg, a, std::move(*content));
        }
    }

    std::optional<Output> poll(WakeSignal& wake) {
        if (!receipt_) {
            receipt_ = &resource_arena(memory_).make<StorageReceipt>(
                context_.get(), operation(), comment_);
        }
        if (!child_) {
            child_ = &create_child();
            if (child_->memory_resource() != memory_) {
                throw std::invalid_argument(
                    "Object storage provider operation belongs to another Context");
            }
        }
        forwarding_.attach(child_->wake_signal(), wake);
        auto result = receipt_->scope().poll_with_context([&]() -> std::optional<Output> {
            if (!child_->poll()) {
                return {};
            }
            return child_->take_result();
        });
        if (!result) {
            return {};
        }
        child_ = nullptr;
        forwarding_.reset();
        content_.reset();
        if constexpr (std::same_as<T, ObjectContent>) {
            if (*result) {
                auto content = std::move(*result).value();
                auto& stream = make_stream<StorageChunk, ObservedStorageStream>(
                    memory_, std::move(content.stream), content.metadata.size, *receipt_);
                ContentStream observed(std::allocator_arg, Allocator(memory_), stream);
                ObjectContent output(std::allocator_arg,
                                     Allocator(memory_),
                                     std::move(content.metadata),
                                     std::move(observed));
                // The stream now owns completion/cancellation of this receipt.
                receipt_ = nullptr;
                return Output::ok(memory_, std::move(output));
            }
        }
        const auto close_receipt = [&]() {
            if (*result) {
                receipt_->finish();
                return;
            }
            receipt_->finish(result->error());
        };
        close_receipt();
        receipt_ = nullptr;
        return result;
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait(WakeSignal& wake) noexcept {
        if (child_) {
            child_->cancel_in_context(wake);
            child_ = nullptr;
        }
        stop();
    }

private:
    std::string_view operation() const {
        if constexpr (std::same_as<T, ObjectMetadata>) {
            return "put";
        }
        if constexpr (std::same_as<T, ObjectContent>) {
            return "get";
        }
        if constexpr (std::same_as<T, std::optional<ObjectMetadata>>) {
            return "head";
        }
        if constexpr (std::same_as<T, std::monostate>) {
            return "delete";
        }
        return "read_url";
    }

    teaql::StorageOperation<T>& create_child() {
        if constexpr (std::same_as<T, ObjectMetadata>) {
            return provider_.get().put(invocation_, key_, std::move(*content_), *put_);
        }
        if constexpr (std::same_as<T, ObjectContent>) {
            return provider_.get().get(invocation_, key_);
        }
        if constexpr (std::same_as<T, std::optional<ObjectMetadata>>) {
            return provider_.get().head(invocation_, key_);
        }
        if constexpr (std::same_as<T, std::monostate>) {
            return provider_.get().delete_object(invocation_, key_);
        }
        if constexpr (!((std::same_as<T, ObjectMetadata>) || (std::same_as<T, ObjectContent>) ||
                        (std::same_as<T, std::optional<ObjectMetadata>>) ||
                        (std::same_as<T, std::monostate>))) {
            return provider_.get().get_read_url(invocation_, key_, *read_);
        }
    }

    void stop() noexcept {
        if (child_) {
            child_->cancel();
            child_ = nullptr;
        }
        content_.reset();
        forwarding_.reset();
        if (receipt_) {
            receipt_->cancel();
            receipt_ = nullptr;
        }
    }

    Memory memory_;
    ResourceBorrow<const UserContext> context_;
    ResourceBorrow<const ObjectStorageProvider> provider_;
    String comment_;
    ObjectKey key_;
    StorageInvocation invocation_;
    std::optional<PutOptions> put_;
    std::optional<ReadUrlOptions> read_;
    std::optional<ContentStream> content_;
    StorageReceipt* receipt_ = nullptr;
    teaql::StorageOperation<T>* child_ = nullptr;
    WakeSignal::Forward forwarding_;
};

struct StorageByteSource {
    using allocator_type = Allocator;
    StorageBytes bytes;
    bool ended = false;

    StorageByteSource(std::allocator_arg_t, Allocator a, std::span<const std::uint8_t> input)
        : bytes(input.begin(), input.end(), a.resource()) {}

    std::optional<std::optional<StorageChunk>> poll_next(WakeSignal&) {
        if (std::exchange(ended, true)) {
            return std::optional<StorageChunk>{};
        }
        auto memory = bytes.get_allocator().resource();
        return std::optional<StorageChunk>(StorageChunk::ok(memory, std::move(bytes)));
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

class StorageGetBytesOperation {
public:
    using allocator_type = Allocator;
    using Output = Result<StorageBytes, StorageError>;

    StorageGetBytesOperation(std::allocator_arg_t,
                             Allocator a,
                             const ObjectStorage& storage,
                             const ObjectKey& key,
                             std::size_t maximum)
        : memory_(a.resource()), storage_(std::allocator_arg, a, storage),
          key_(bound_copy(memory_, key)), maximum_(maximum), bytes_(memory_) {}

    std::optional<Output> poll(WakeSignal& wake) {
        if (!content_) {
            if (!child_) {
                child_ = &storage_.get(key_);
            }
            forwarding_.attach(child_->wake_signal(), wake);
            if (!child_->poll()) {
                return {};
            }
            auto result = child_->take_result();
            child_ = nullptr;
            forwarding_.reset();
            if (!result) {
                return Output::err(memory_, result.error());
            }
            content_.emplace(std::move(result).value());
            if (content_->metadata.size > static_cast<std::uint64_t>(maximum_)) {
                stop();
                return Output::err(memory_, {StorageErrorCode::TooLarge});
            }
        }
        forwarding_.attach(content_->stream.get().wake_signal(), wake);
        for (;;) {
            auto next = content_->stream.poll_next();
            if (next.kind == StreamPoll<StorageChunk>::Kind::Pending) {
                return {};
            }
            if (next.kind == StreamPoll<StorageChunk>::Kind::End) {
                stop();
                return Output::ok(memory_, std::move(bytes_));
            }
            auto chunk = content_->stream.take_item();
            if (!chunk) {
                auto error = chunk.error();
                stop();
                return Output::err(memory_, error);
            }
            if (chunk.value().size() > maximum_ - bytes_.size()) {
                stop();
                return Output::err(memory_, {StorageErrorCode::TooLarge});
            }
            bytes_.insert(bytes_.end(), chunk.value().begin(), chunk.value().end());
        }
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }

private:
    void stop() noexcept {
        if (child_) {
            child_->cancel();
            child_ = nullptr;
        }
        if (content_) {
            content_->stream.reset();
        }
        forwarding_.reset();
        content_.reset();
    }

    Memory memory_;
    ObjectStorage storage_;
    ObjectKey key_;
    std::size_t maximum_;
    StorageBytes bytes_;
    teaql::StorageOperation<ObjectContent>* child_ = nullptr;
    std::optional<ObjectContent> content_;
    WakeSignal::Forward forwarding_;
};

struct StorageExistsOperation {
    using allocator_type = Allocator;
    Memory memory;
    ObjectStorage storage;
    ObjectKey key;
    teaql::StorageOperation<std::optional<ObjectMetadata>>* child = nullptr;
    WakeSignal::Forward forwarding;

    StorageExistsOperation(std::allocator_arg_t,
                           Allocator a,
                           const ObjectStorage& source,
                           const ObjectKey& key)
        : memory(a.resource()), storage(std::allocator_arg, a, source),
          key(bound_copy(memory, key)) {}

    std::optional<Result<bool, StorageError>> poll(WakeSignal& wake) {
        if (!child) {
            child = &storage.head(key);
        }
        forwarding.attach(child->wake_signal(), wake);
        if (!child->poll()) {
            return {};
        }
        auto result = child->take_result();
        child = nullptr;
        forwarding.reset();
        return result ? Result<bool, StorageError>::ok(memory, result.value().has_value())
                      : Result<bool, StorageError>::err(memory, result.error());
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }

    void stop() noexcept {
        if (child) {
            child->cancel();
            child = nullptr;
        }
        forwarding.reset();
    }
};
}

ObjectStorage::ObjectStorage(Memory memory, detail::ObjectStorageBinding& binding)
    : binding_(std::allocator_arg, Allocator(memory), binding) {}

ObjectStorage::ObjectStorage(std::allocator_arg_t, Allocator a, const ObjectStorage& other)
    : binding_(std::allocator_arg, a, other.binding_) {
    if (a.resource() != other.memory_resource()) {
        throw std::invalid_argument(
            "Object storage facades remain bound to their initiating UserContext");
    }
}

ObjectStorage::ObjectStorage(std::allocator_arg_t, Allocator a, ObjectStorage&& other)
    : ObjectStorage(std::allocator_arg, a, std::as_const(other)) {}

Memory ObjectStorage::memory_resource() const {
    return binding_.memory_resource();
}

StorageOperation<ObjectMetadata>&
ObjectStorage::put(const ObjectKey& key, ContentStream content, const PutOptions& options) const {
    auto memory = memory_resource();
    return make_operation<Result<ObjectMetadata, StorageError>,
                          detail::StorageOperation<ObjectMetadata>>(
        memory, binding_.get(), key, &options, nullptr, &content);
}

StorageOperation<ObjectMetadata>& ObjectStorage::put_bytes(const ObjectKey& key,
                                                           std::span<const std::uint8_t> bytes,
                                                           const PutOptions& options) const {
    auto memory = memory_resource();
    auto& stream = make_stream<StorageChunk, detail::StorageByteSource>(memory, bytes);
    ContentStream content(std::allocator_arg, Allocator(memory), stream);
    return put(key, std::move(content), options);
}

StorageOperation<ObjectContent>& ObjectStorage::get(const ObjectKey& key) const {
    return make_operation<Result<ObjectContent, StorageError>,
                          detail::StorageOperation<ObjectContent>>(
        memory_resource(), binding_.get(), key);
}

StorageOperation<StorageBytes>& ObjectStorage::get_bytes(const ObjectKey& key,
                                                         std::size_t maximum_bytes) const {
    return make_operation<Result<StorageBytes, StorageError>, detail::StorageGetBytesOperation>(
        memory_resource(), *this, key, maximum_bytes);
}

StorageOperation<std::optional<ObjectMetadata>>& ObjectStorage::head(const ObjectKey& key) const {
    return make_operation<Result<std::optional<ObjectMetadata>, StorageError>,
                          detail::StorageOperation<std::optional<ObjectMetadata>>>(
        memory_resource(), binding_.get(), key);
}

StorageOperation<bool>& ObjectStorage::exists(const ObjectKey& key) const {
    return make_operation<Result<bool, StorageError>, detail::StorageExistsOperation>(
        memory_resource(), *this, key);
}

StorageOperation<std::monostate>& ObjectStorage::delete_object(const ObjectKey& key) const {
    return make_operation<Result<std::monostate, StorageError>,
                          detail::StorageOperation<std::monostate>>(
        memory_resource(), binding_.get(), key);
}

StorageOperation<ObjectReadUrl>& ObjectStorage::get_read_url(const ObjectKey& key,
                                                             const ReadUrlOptions& options) const {
    return make_operation<Result<ObjectReadUrl, StorageError>,
                          detail::StorageOperation<ObjectReadUrl>>(
        memory_resource(), binding_.get(), key, nullptr, &options);
}

Result<ObjectStorage, StorageError> UserContext::object_storage(std::string_view comment) const {
    auto memory = memory_resource();
    auto text = comment;
    detail::trim(text);
    if (text.empty() || !detail::identity_utf8(comment)) {
        return Result<ObjectStorage, StorageError>::err(memory, {StorageErrorCode::InvalidInput});
    }
    auto provider = require_resource<ObjectStorageProvider>();
    if (!provider) {
        return Result<ObjectStorage, StorageError>::err(memory, {StorageErrorCode::NotConfigured});
    }
    auto& binding = detail::resource_arena(memory).make<detail::ObjectStorageBinding>(
        *this, provider.value(), comment);
    return Result<ObjectStorage, StorageError>::ok(memory, ObjectStorage(memory, binding));
}

void write_debug(DebugWriter& writer, const StorageEvent& event) {
    writer.structure("StorageEvent", [&](auto& fields) {
        fields.field("operation", [&](auto& out) {
            write_debug(out, event.operation);
        });
        fields.field("comment", [&](auto& out) {
            write_debug(out, event.comment);
        });
        fields.field("trace_id", [&](auto& out) {
            write_debug(out, event.trace_id);
        });
        fields.field("outcome", [&](auto& out) {
            write_debug(out, event.outcome);
        });
        fields.field("elapsed", [&](auto& out) {
            write_debug(out, event.elapsed);
        });
    });
}
}
