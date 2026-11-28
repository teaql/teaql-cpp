#include <teaql/runtime/object_storage.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../parity/fixture_value.hpp"
#include <atomic>
#include <iostream>
#include <locale>
#include <semaphore>
#include <sstream>
#include <thread>

namespace {
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

template <class Callback>
void rejects(Callback callback, const char* message) {
    bool rejected = false;
    try {
        callback();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    check(rejected, message);
}

template <class Callback>
void rejects_closed(Callback callback, const char* message) {
    bool closed = false;
    try {
        callback();
    } catch (const ReferenceError& error) {
        closed = error.kind() == ReferenceError::Kind::Closed;
    }
    check(closed, message);
}

std::uint64_t integer(const Json& value) {
    return detail::model_integer<std::uint64_t>(value, "integer");
}

bool boolean(const Json& value) {
    return std::get<bool>(value.data);
}

Json nullable(Memory memory, std::optional<std::string_view> value) {
    return value ? Json(memory, *value) : Json(memory);
}

Json result(Memory memory,
            Json value,
            std::optional<StorageError> error = {},
            std::optional<String> debug = {}) {
    auto out = detail::model_json(memory);
    detail::model_put(out, "ok", !error);
    detail::model_put(out, "error", error ? Json(memory, as_str(error->code)) : Json(memory));
    detail::model_put(out, "debug", debug ? Json(memory, *debug) : Json(memory));
    detail::model_put(out, "value", std::move(value));
    return out;
}

Json pairs(Memory memory, const StorageMetadata& values) {
    Json::Array out(memory);
    for (const auto& [key, value] : values) {
        Json::Array pair(memory);
        pair.emplace_back(key);
        pair.emplace_back(value);
        out.emplace_back(pair);
    }
    return Json(memory, out);
}

Json bytes_json(Memory memory, std::span<const std::uint8_t> bytes) {
    Json::Array out(memory);
    for (auto byte : bytes) {
        out.emplace_back(byte);
    }
    return Json(memory, out);
}

StorageBytes bytes_value(Memory memory, const Json& input) {
    StorageBytes bytes(memory);
    for (const auto& item : detail::model_array(input, "bytes")) {
        auto value = integer(item);
        check(value <= 255, "Byte out of range");
        bytes.push_back(static_cast<std::uint8_t>(value));
    }
    return bytes;
}

Json metadata_json(Memory memory, const ObjectMetadata& value) {
    auto out = detail::model_json(memory);
    detail::model_put(out, "key", value.key.as_str());
    detail::model_put(out, "size", value.size);
    detail::model_put(
        out, "content_type", value.content_type ? Json(memory, *value.content_type) : Json(memory));
    detail::model_put(out, "etag", value.etag ? Json(memory, *value.etag) : Json(memory));
    detail::model_put(out, "custom_metadata", pairs(memory, value.custom_metadata));
    Json modified(memory);
    if (value.last_modified) {
        Json::Array time(memory);
        time.emplace_back(value.last_modified->unix_seconds());
        time.emplace_back(value.last_modified->subsec_nanos());
        modified = Json(memory, time);
    }
    detail::model_put(out, "last_modified", std::move(modified));
    return out;
}

Json observe_value(Memory memory, const Json& input) {
    auto kind = text(field(input, "kind"));
    if (kind == "key") {
        auto value = ObjectKey::create(memory, text(field(input, "value")));
        return value ? result(memory,
                              Json(memory, value.value().as_str()),
                              {},
                              debug_string(memory, value.value()))
                     : result(memory, Json(memory), value.error());
    }
    if (kind == "put") {
        auto value = PutOptions::create(memory,
                                        integer(field(input, "size")),
                                        static_cast<WriteMode>(integer(field(input, "mode"))));
        if (const auto* content_type = std::get_if<String>(&field(input, "content_type").data)) {
            if (value) {
                value = value.value().with_content_type(*content_type);
            }
        }
        if (const auto* metadata = std::get_if<Json::Array>(&field(input, "metadata").data)) {
            StorageMetadata values(memory);
            for (const auto& pair : *metadata) {
                const auto& items = std::get<Json::Array>(pair.data);
                values.emplace(String(text(items[0]), memory), String(text(items[1]), memory));
            }
            if (value) {
                value = value.value().with_metadata(values);
            }
        }
        if (!value) {
            return result(memory, Json(memory), value.error());
        }
        auto out = detail::model_json(memory);
        detail::model_put(out, "size", value.value().size());
        detail::model_put(out, "mode", static_cast<unsigned>(value.value().mode()));
        detail::model_put(out, "content_type", value.value().content_type());
        detail::model_put(out, "metadata", pairs(memory, value.value().metadata()));
        return result(memory, std::move(out), {}, debug_string(memory, value.value()));
    }
    if (kind == "read") {
        auto value = boolean(field(input, "default"))
                         ? Result<ReadUrlOptions, StorageError>::ok(
                               memory, ReadUrlOptions(std::allocator_arg, Allocator(memory)))
                         : ReadUrlOptions::create(
                               memory,
                               {integer(field(input, "seconds")),
                                static_cast<std::uint32_t>(integer(field(input, "nanos")))});
        if (std::holds_alternative<std::uint64_t>(field(input, "disposition").data) && value) {
            auto* name = std::get_if<String>(&field(input, "filename").data);
            value = value.value().with_disposition(
                static_cast<Disposition>(integer(field(input, "disposition"))),
                name ? std::optional<std::string_view>(*name) : std::nullopt);
        }
        if (!value) {
            return result(memory, Json(memory), value.error());
        }
        auto out = detail::model_json(memory);
        detail::model_put(out, "seconds", value.value().lifetime().seconds);
        detail::model_put(out, "nanos", value.value().lifetime().nanos);
        detail::model_put(
            out, "disposition", nullable(memory, value.value().content_disposition()));
        return result(memory, std::move(out));
    }
    if (kind == "url") {
        ObjectReadUrl value(std::allocator_arg,
                            Allocator(memory),
                            text(field(input, "value")),
                            SystemTime::from_unix_seconds(100, 2));
        return result(memory, Json(memory, value.as_str()), {}, debug_string(memory, value));
    }
    if (kind == "error") {
        StorageError value{static_cast<StorageErrorCode>(integer(field(input, "code")))};
        return result(
            memory, Json(memory, display_string(memory, value)), {}, debug_string(memory, value));
    }
    check(kind == "metadata", "Unknown value kind");
    auto key = ObjectKey::create(memory, "PRIVATE-KEY");
    ObjectMetadata value(std::allocator_arg, Allocator(memory), key.value(), 3);
    value.content_type.emplace("PRIVATE-TYPE", memory);
    value.etag.emplace("PRIVATE-ETAG", memory);
    value.last_modified = SystemTime::from_unix_seconds(100, 2);
    value.custom_metadata.emplace(String("private", memory), String("PRIVATE-METADATA", memory));
    return result(memory, metadata_json(memory, value), {}, debug_string(memory, value));
}

struct Counts {
    using allocator_type = Allocator;
    Memory memory;
    Json input;
    Vector<Json> events;
    Vector<String> telemetry_errors;
    unsigned calls = 0, source_polls = 0, source_closed = 0, provider_closed = 0;
    unsigned scope_starts = 0, scope_successes = 0, scope_drops = 0;
    bool context_ok = true, active = false, check_activation = false, stream_active = false;
    bool native = false, native_valid = false, throw_provider = false, throw_observer = false;
    bool throw_telemetry = false, observer_before_source_close = false;
    Memory foreign_operation = nullptr;
    unsigned exhaust_at = 0, remaining_slots = 0;

    Counts(std::allocator_arg_t, Allocator a, const Json& input)
        : memory(a.resource()), input(std::allocator_arg, a, input), events(memory),
          telemetry_errors(memory) {}
};

struct Worker {
    StorageBytes host;
    std::binary_semaphore stop{0};
    std::thread thread;
    bool valid = false;

    Worker(Memory memory, WakeSignal& wake)
        : host(4096, std::uint8_t{0xa5}, memory), thread([this, &wake] {
              stop.acquire();
              valid = host.front() == 0xa5 && host.back() == 0xa5;
              wake.notify();
          }) {}

    ~Worker() {
        join();
    }

    void join() noexcept {
        if (thread.joinable()) {
            stop.release();
            thread.join();
        }
    }
};

struct Source {
    using allocator_type = Allocator;
    Memory memory;
    Counts& counts;
    Vector<StorageChunk> chunks;
    std::size_t index = 0;
    bool pending, closed = false;
    Worker* worker = nullptr;

    Source(std::allocator_arg_t, Allocator a, Counts& counts)
        : memory(a.resource()), counts(counts), chunks(memory),
          pending(boolean(field(counts.input, "pending_stream"))) {
        for (const auto& item : std::get<Json::Array>(field(counts.input, "chunks").data)) {
            if (auto* error = optional(item, "error")) {
                chunks.emplace_back(
                    StorageChunk::err(memory, {static_cast<StorageErrorCode>(integer(*error))}));
            } else {
                chunks.emplace_back(
                    StorageChunk::ok(memory, bytes_value(memory, field(item, "bytes"))));
            }
        }
    }

    std::optional<std::optional<StorageChunk>> poll_next(WakeSignal& wake) {
        ++counts.source_polls;
        counts.stream_active |= counts.active;
        if (counts.native) {
            if (!worker) {
                worker = &detail::resource_arena(memory).make_resource<Worker>(memory, wake);
            }
            return {};
        }
        if (std::exchange(pending, false)) {
            wake.notify();
            return {};
        }
        if (index == chunks.size()) {
            return std::optional<StorageChunk>{};
        }
        auto chunk = detail::clone_in(memory, chunks[index++]);
        if (counts.exhaust_at && index == counts.exhaust_at) {
            auto& arena = detail::resource_arena(memory);
            while (arena.stats().issued_objects + counts.remaining_slots <
                   arena.limits().max_objects) {
                arena.make<unsigned>();
            }
        }
        return std::optional<StorageChunk>(std::move(chunk));
    }

    void finish_and_wait() noexcept {
        close();
    }

    void cancel_and_wait() noexcept {
        close();
    }

    void close() noexcept {
        if (std::exchange(closed, true)) {
            return;
        }
        if (worker) {
            worker->join();
            counts.native_valid |= worker->valid;
        }
        ++counts.source_closed;
    }
};

ContentStream source(Memory memory, Counts& counts) {
    return ContentStream(
        std::allocator_arg, Allocator(memory), make_stream<StorageChunk, Source>(memory, counts));
}

template <class T>
struct ProviderWork {
    using allocator_type = Allocator;
    using Output = Result<T, StorageError>;
    Memory memory;
    Counts& counts;
    const StorageInvocation& invocation;
    ObjectKey key;
    std::optional<ContentStream> content;
    std::uint64_t size;
    WakeSignal::Forward forwarding;
    bool started = false, closed = false;

    ProviderWork(std::allocator_arg_t,
                 Allocator a,
                 Counts& counts,
                 const StorageInvocation& invocation,
                 const ObjectKey& key,
                 ContentStream* input,
                 std::uint64_t size)
        : memory(a.resource()), counts(counts), invocation(invocation),
          key(std::allocator_arg, a, key), size(size) {
        if (input) {
            content.emplace(std::allocator_arg, a, std::move(*input));
        }
    }

    std::optional<Output> poll(WakeSignal& wake) {
        if (!std::exchange(started, true)) {
            ++counts.calls;
            counts.context_ok &=
                invocation.context().trace_id() == text(field(counts.input, "trace")) &&
                invocation.comment() == text(field(counts.input, "comment"));
        }
        if (counts.check_activation) {
            counts.context_ok &= counts.active;
        }
        if (counts.throw_provider) {
            throw std::runtime_error("PRIVATE-PROVIDER-FAILURE");
        }
        if (boolean(field(counts.input, "pending_provider"))) {
            return {};
        }
        if (const auto* error = std::get_if<std::uint64_t>(&field(counts.input, "error").data)) {
            return Output::err(memory, {static_cast<StorageErrorCode>(*error)});
        }
        if constexpr (std::same_as<T, ObjectMetadata>) {
            forwarding.attach(content->get().wake_signal(), wake);
            for (;;) {
                auto next = content->poll_next();
                if (next.kind == StreamPoll<StorageChunk>::Kind::Pending) {
                    return {};
                }
                if (next.kind == StreamPoll<StorageChunk>::Kind::End) {
                    break;
                }
                auto chunk = content->take_item();
                if (!chunk) {
                    return Output::err(memory, chunk.error());
                }
            }
            return Output::ok(memory,
                              ObjectMetadata(std::allocator_arg, Allocator(memory), key, size));
        } else if constexpr (std::same_as<T, ObjectContent>) {
            return Output::ok(
                memory,
                ObjectContent(std::allocator_arg,
                              Allocator(memory),
                              ObjectMetadata(std::allocator_arg, Allocator(memory), key, size),
                              source(memory, counts)));
        } else if constexpr (std::same_as<T, std::optional<ObjectMetadata>>) {
            std::optional<ObjectMetadata> value;
            if (boolean(field(counts.input, "present"))) {
                value.emplace(std::allocator_arg, Allocator(memory), key, size);
            }
            return Output::ok(memory, std::move(value));
        } else if constexpr (std::same_as<T, std::monostate>) {
            return Output::ok(memory, {});
        } else {
            return Output::ok(memory,
                              ObjectReadUrl(std::allocator_arg,
                                            Allocator(memory),
                                            "https://example.invalid/?secret=PRIVATE",
                                            SystemTime::from_unix_seconds(100, 2)));
        }
    }

    void finish_and_wait() noexcept {
        close();
    }

    void cancel_and_wait() noexcept {
        close();
    }

    void close() noexcept {
        if (std::exchange(closed, true)) {
            return;
        }
        if (content) {
            content->reset();
        }
        forwarding.reset();
        content.reset();
        counts.provider_closed += started;
    }
};

struct Provider final : ObjectStorageProvider {
    using allocator_type = Allocator;
    Memory memory;
    Counts& counts;

    Provider(std::allocator_arg_t, Allocator a, Counts& counts)
        : memory(a.resource()), counts(counts) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    template <class T>
    StorageOperation<T>& operation(const StorageInvocation& invocation,
                                   const ObjectKey& key,
                                   ContentStream* stream = nullptr,
                                   std::optional<std::uint64_t> size = {}) const {
        auto target = counts.foreign_operation ? counts.foreign_operation
                                               : invocation.context().memory_resource();
        return make_operation<Result<T, StorageError>, ProviderWork<T>>(
            target,
            counts,
            invocation,
            key,
            stream,
            size.value_or(integer(field(counts.input, "metadata_size"))));
    }

    StorageOperation<ObjectMetadata>& put(const StorageInvocation& invocation,
                                          const ObjectKey& key,
                                          ContentStream content,
                                          const PutOptions& options) const override {
        return operation<ObjectMetadata>(invocation, key, &content, options.size());
    }

    StorageOperation<ObjectContent>& get(const StorageInvocation& invocation,
                                         const ObjectKey& key) const override {
        return operation<ObjectContent>(invocation, key);
    }

    StorageOperation<std::optional<ObjectMetadata>>& head(const StorageInvocation& invocation,
                                                          const ObjectKey& key) const override {
        return operation<std::optional<ObjectMetadata>>(invocation, key);
    }

    StorageOperation<std::monostate>& delete_object(const StorageInvocation& invocation,
                                                    const ObjectKey& key) const override {
        return operation<std::monostate>(invocation, key);
    }

    StorageOperation<ObjectReadUrl>& get_read_url(const StorageInvocation& invocation,
                                                  const ObjectKey& key,
                                                  const ReadUrlOptions&) const override {
        return operation<ObjectReadUrl>(invocation, key);
    }
};

struct Observer final : ObjectStorageObserver {
    using allocator_type = Allocator;
    Memory memory;
    Counts& counts;

    Observer(std::allocator_arg_t, Allocator a, Counts& counts)
        : memory(a.resource()), counts(counts) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    void record(const StorageEvent& event) const override {
        auto out = detail::model_json(memory);
        detail::model_put(out, "operation", event.operation);
        detail::model_put(out, "comment", event.comment);
        detail::model_put(out, "trace", event.trace_id);
        detail::model_put(out, "outcome", event.outcome);
        detail::model_put(out, "source_closed", counts.source_closed);
        detail::model_put(out, "provider_closed", counts.provider_closed);
        counts.events.emplace_back(std::move(out));
        if (counts.throw_observer) {
            throw std::runtime_error("PRIVATE-OBSERVER-FAILURE");
        }
    }
};

struct Scope final : RuntimeTelemetryScope {
    Counts& counts;

    explicit Scope(Counts& counts) : counts(counts) {}

    ~Scope() override {
        ++counts.scope_drops;
    }

    void with_context(FunctionRef<void()> callback) const override {
        struct Guard {
            bool& active;
            bool previous;

            ~Guard() {
                active = previous;
            }
        } guard{counts.active, counts.active};

        counts.active = true;
        callback();
    }

    void success(const RuntimeAttributes&) override {
        ++counts.scope_successes;
        if (counts.throw_telemetry) {
            throw std::runtime_error("PRIVATE-TELEMETRY-FAILURE");
        }
    }

    void failure(std::string_view error) override {
        counts.telemetry_errors.emplace_back(error);
        if (counts.throw_telemetry) {
            throw std::runtime_error("PRIVATE-TELEMETRY-FAILURE");
        }
    }
};

struct Telemetry final : RuntimeTelemetry {
    using allocator_type = Allocator;
    Memory memory;
    Counts& counts;

    Telemetry(std::allocator_arg_t, Allocator a, Counts& counts)
        : memory(a.resource()), counts(counts) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory target,
                                             const RuntimeOperation& operation) const override {
        check(operation.family == "object_storage", "Storage telemetry family");
        ++counts.scope_starts;
        return detail::resource_arena(target).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<Scope>, counts);
    }
};

Json default_input(Memory memory) {
    return Json::
        parse(memory,
              R"({"kind":"runtime","action":"get_bytes","configured":true,"comment":"read attachment","trace":"trace-a","error":null,"metadata_size":3,"chunks":[{"bytes":[97,98,99]}],"present":false,"pending_provider":false,"pending_stream":false,"mode":"complete","maximum":10,"put_size":3})")
            .value();
}

struct Fixture {
    GlobalContext global;
    Counts& counts;
    Provider& provider;
    Observer& observer;
    std::unique_ptr<UserContext> user_context;

    explicit Fixture(const Json* input = nullptr,
                     ContextLimits limits = {},
                     bool install_observer = true)
        : global(std::pmr::new_delete_resource(), 4096, limits),
          counts(global.make<Counts>(input ? detail::clone_in(global.memory_resource(), *input)
                                           : default_input(global.memory_resource()))),
          provider(global.make<Provider>(counts)), observer(global.make<Observer>(counts)) {
        auto memory = global.memory_resource();
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
        options.environment.emplace(memory);
        options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory), String("off", memory));
        auto& logger = global.make_resource<RuntimeLogger>(options);
        user_context = global.make_user_context(logger);
        user_context->set_trace_id(text(field(counts.input, "trace")));
        if (install_observer) {
            user_context->set_object_storage_observer(global, observer);
        }
        if (boolean(field(counts.input, "configured"))) {
            user_context->set_object_storage(global, provider);
        }
    }

    ObjectKey key() {
        return std::move(ObjectKey::create(user_context->memory_resource(), "PRIVATE-KEY-CANARY"))
            .value();
    }

    ObjectStorage storage() {
        return std::move(user_context->object_storage(text(field(counts.input, "comment"))))
            .value();
    }

    void telemetry() {
        auto& telemetry = global.make<Telemetry>(counts);
        user_context->set_runtime_telemetry(global, telemetry);
        counts.check_activation = true;
    }
};

template <class T>
std::optional<Result<T, StorageError>> resolve(StorageOperation<T>& operation,
                                               std::string_view mode) {
    if (mode == "unpolled") {
        operation.cancel();
        return {};
    }
    if (mode == "provider_drop") {
        check(!operation.poll(), "Provider must begin Pending");
        operation.cancel();
        return {};
    }
    operation.wait();
    return operation.take_result();
}

template <class T, class Convert>
Json resolved(Memory memory, std::optional<Result<T, StorageError>> value, Convert convert) {
    if (!value) {
        return result(memory, Json(memory, "dropped"));
    }
    return *value ? result(memory, convert(value->value()))
                  : result(memory, Json(memory), value->error());
}

Json observe_runtime(Memory memory, const Json& input) {
    Fixture fixture(&input);
    auto& user_context = *fixture.user_context;
    auto lookup = user_context.object_storage(text(field(input, "comment")));
    Json out(memory);
    if (!lookup) {
        out = result(memory, Json(memory), lookup.error());
    } else {
        auto& storage = lookup.value();
        auto key = fixture.key();
        auto action = text(field(input, "action"));
        auto mode = text(field(input, "mode"));
        if (action == "lookup") {
            out = result(memory, Json(memory, true));
        } else if (action == "head") {
            out = resolved(memory, resolve(storage.head(key), mode), [&](const auto& value) {
                return value ? metadata_json(memory, *value) : Json(memory);
            });
        } else if (action == "exists") {
            out = resolved(memory, resolve(storage.exists(key), mode), [&](bool value) {
                return Json(memory, value);
            });
        } else if (action == "delete") {
            out = resolved(memory, resolve(storage.delete_object(key), mode), [&](auto&) {
                return Json(memory);
            });
        } else if (action == "read_url") {
            ReadUrlOptions options(std::allocator_arg, Allocator(user_context.memory_resource()));
            out = resolved(
                memory, resolve(storage.get_read_url(key, options), mode), [&](const auto& value) {
                    return Json(memory, value.as_str());
                });
        } else if (action == "put" || action == "put_bytes") {
            auto options = PutOptions::create(user_context.memory_resource(),
                                              integer(field(input, "put_size")),
                                              WriteMode::CreateOnly);
            auto& work = action == "put"
                             ? storage.put(key,
                                           source(user_context.memory_resource(), fixture.counts),
                                           options.value())
                             : storage.put_bytes(
                                   key, std::array<std::uint8_t, 3>{97, 98, 99}, options.value());
            out = resolved(memory, resolve(work, mode), [&](const auto& value) {
                return metadata_json(memory, value);
            });
        } else if (action == "get_bytes") {
            out = resolved(memory,
                           resolve(storage.get_bytes(key, integer(field(input, "maximum"))), mode),
                           [&](const auto& value) {
                               return bytes_json(memory, value);
                           });
        } else {
            check(action == "get", "Unknown runtime action");
            auto acquired = resolve(storage.get(key), mode);
            if (!acquired) {
                out = result(memory, Json(memory, "dropped"));
            } else if (!*acquired) {
                out = result(memory, Json(memory), acquired->error());
            } else {
                auto content = std::move(*acquired).value();
                if (mode == "content_drop" || mode == "partial_drop") {
                    if (mode == "partial_drop") {
                        (void)content.stream.poll_next();
                    }
                    content.stream.reset();
                    out = result(memory, Json(memory, "dropped"));
                } else {
                    StorageBytes bytes(memory);
                    std::optional<StorageError> error;
                    while (content.stream.get().wait_next()) {
                        auto chunk = content.stream.take_item();
                        if (!chunk) {
                            error = chunk.error();
                            break;
                        }
                        bytes.insert(bytes.end(), chunk.value().begin(), chunk.value().end());
                    }
                    content.stream.reset();
                    out = error ? result(memory, Json(memory), *error)
                                : result(memory, bytes_json(memory, bytes));
                }
            }
        }
    }
    auto state = detail::model_json(memory);
    detail::model_put(state, "calls", fixture.counts.calls);
    detail::model_put(state, "source_polls", fixture.counts.source_polls);
    detail::model_put(state, "source_closed", fixture.counts.source_closed);
    detail::model_put(state, "provider_closed", fixture.counts.provider_closed);
    detail::model_put(state, "context_ok", fixture.counts.context_ok);
    Json::Array events(memory);
    for (const auto& event : fixture.counts.events) {
        events.emplace_back(event);
    }
    detail::model_put(state, "events", Json(memory, events));
    detail::model_put(out, "state", std::move(state));
    return out;
}

void native_context() {
    Fixture fixture;
    auto storage = fixture.storage();
    auto key = fixture.key();
    auto& first = storage.head(key);
    check(fixture.counts.calls == 0 && fixture.counts.events.empty(),
          "Storage operations must be lazy");
    first.wait();
    check(first.take_result().is_ok() && fixture.counts.events.size() == 1, "Head delegation");
    Fixture foreign;
    Provider unmanaged(
        std::allocator_arg, Allocator(fixture.global.memory_resource()), fixture.counts);
    rejects(
        [&] {
            fixture.user_context->set_object_storage(fixture.global, unmanaged);
        },
        "Unmanaged provider rejected");
    rejects(
        [&] {
            fixture.user_context->set_object_storage(foreign.global, foreign.provider);
        },
        "Foreign provider rejected");
    rejects(
        [&] {
            (void)storage.head(foreign.key());
        },
        "Foreign key requires explicit copy");
    rejects(
        [&] {
            (void)detail::clone_in(fixture.global.memory_resource(), storage);
        },
        "User facade cannot escape into Global");
    auto copied = detail::clone_in(fixture.user_context->memory_resource(), foreign.key());
    check(storage.head(copied).wait().is_ok(), "Explicit key copy accepted");
    auto& replacement = fixture.user_context->make<Provider>(fixture.counts);
    fixture.user_context->set_object_storage(*fixture.user_context, replacement);
    check(storage.head(key).wait().is_ok(),
          "Old checked provider remains usable after replacement");
    auto global_provider = fixture.user_context->make_global_resource<Provider>(fixture.counts);
    fixture.user_context->set_object_storage(global_provider);
    check(fixture.storage().head(key).wait().is_ok(), "User global-resource proxy works");
    fixture.counts.foreign_operation = foreign.user_context->memory_resource();
    rejects(
        [&] {
            (void)storage.head(key).poll();
        },
        "Foreign operation domain rejected");
}

void native_streams() {
    Fixture empty;
    auto empty_memory = empty.counts.memory;
    auto& empty_input = std::get<Json::Object>(empty.counts.input.data);
    empty_input.find("metadata_size")->second = Json(empty_memory, 0u);
    empty_input.find("chunks")->second = Json(empty_memory, Json::Array(empty_memory));
    const auto& empty_bytes = empty.storage().get_bytes(empty.key(), 0).wait();
    check(empty_bytes.is_ok() && empty_bytes.value().empty() && empty.counts.source_closed == 1 &&
              text(field(empty.counts.events[0], "outcome")) == "success",
          "Zero-byte content succeeds at the zero-byte read bound");
    for (std::uint64_t size : {0ULL, 2ULL, 3ULL, 4ULL, 1ULL << 32}) {
        Fixture fixture;
        std::get<Json::Object>(fixture.counts.input.data).find("metadata_size")->second =
            Json(fixture.counts.memory, size);
        auto& work = fixture.storage().get_bytes(fixture.key(), 10);
        const auto& value = work.wait();
        check(bool(value) == (size == 3), "Metadata byte count is exact");
        if (size != 3) {
            check(value.error().code ==
                      (size > 10 ? StorageErrorCode::TooLarge : StorageErrorCode::Io),
                  "Bounded/count error code");
        }
        check(fixture.counts.source_closed == 1 && fixture.counts.events.size() == 1,
              "Read closes once and records once");
        check(integer(field(fixture.counts.events[0], "source_closed")) == 1,
              "Source closes before receipt");
    }
    Fixture fixture;
    auto storage = fixture.storage();
    auto key = fixture.key();
    auto& work = storage.get(key);
    work.wait();
    auto content = std::move(work.take_result()).value();
    check(fixture.counts.events.empty(), "Get acquisition retains receipt");
    check(content.stream.poll_next().kind == StreamPoll<StorageChunk>::Kind::Item, "Read item");
    check(fixture.counts.events.empty(), "Last data item alone does not finish receipt");
    content.stream.reset();
    check(text(field(fixture.counts.events[0], "outcome")) == "cancelled",
          "Partial drop is cancelled");
    check(fixture.counts.source_closed == 1, "Partial drop closes source");
}

void native_lifetime() {
    Fixture fixture;
    fixture.counts.native = true;
    std::optional<ObjectStorage> expired;
    {
        auto storage = fixture.storage();
        expired.emplace(storage);
        auto& work = storage.get_bytes(fixture.key(), 10);
        check(!work.poll(), "Native worker is pending");
    }
    fixture.user_context.reset();
    check(fixture.counts.native_valid && fixture.counts.source_closed == 1,
          "Context deletion joins native worker before host release");
    check(fixture.counts.events.size() == 1 &&
              text(field(fixture.counts.events[0], "outcome")) == "cancelled",
          "Context close cancels exactly once");
    rejects_closed(
        [&] {
            (void)expired->memory_resource();
        },
        "Facade detects actual User deletion");
    expired.reset();
    Fixture another;
    another.counts.native = true;
    {
        auto& work = another.storage().get(another.key());
        work.wait();
        auto content = std::move(work.take_result()).value();
        check(content.stream.poll_next().kind == StreamPoll<StorageChunk>::Kind::Pending,
              "Returned native stream begins Pending");
    }
    check(another.counts.native_valid && another.counts.source_closed == 1,
          "Dropping returned content joins worker");

    Fixture detached;
    detached.counts.native = true;
    std::optional<ContentStream> expired_stream;
    {
        auto& operation = detached.storage().get(detached.key());
        operation.wait();
        auto content = std::move(operation.take_result()).value();
        check(content.stream.poll_next().kind == StreamPoll<StorageChunk>::Kind::Pending,
              "Detached handle has pending native work");
        expired_stream.emplace(std::move(content.stream));
    }
    detached.user_context.reset();
    check(detached.counts.native_valid && detached.counts.source_closed == 1,
          "A handle cannot extend its Context or its native worker");
    rejects_closed(
        [&] {
            (void)expired_stream->get();
        },
        "Stream handle checks reclaimed User metadata");
    expired_stream.reset();

    Fixture copies;
    std::optional<ObjectMetadata> retained;
    {
        auto memory = copies.user_context->memory_resource();
        auto key = copies.key();
        auto& metadata = copies.user_context->make<ObjectMetadata>(key, 3);
        metadata.content_type.emplace("PRIVATE-CONTENT-TYPE", memory);
        metadata.etag.emplace("PRIVATE-ETAG-LONG-VALUE", memory);
        metadata.custom_metadata.emplace(String("private-metadata-key", memory),
                                         String("PRIVATE-METADATA-LONG-VALUE", memory));
        retained.emplace(detail::clone_in(copies.global.memory_resource(), metadata));
    }
    copies.user_context.reset();
    auto destination = copies.global.memory_resource();
    check(retained->key.as_str() == "PRIVATE-KEY-CANARY" &&
              retained->content_type->get_allocator().resource() == destination &&
              retained->etag->get_allocator().resource() == destination &&
              retained->custom_metadata.begin()->first.get_allocator().resource() == destination &&
              retained->custom_metadata.begin()->second.get_allocator().resource() == destination,
          "Explicit metadata retention propagates into every nested string and map");
}

// refs=1 leaves facet destruction in the explicit GlobalContext. The process
// locale is restored before that Context dies; no Context data is retained.
struct DiagnosticNumbers final : std::num_put<char> {
    DiagnosticNumbers() : std::num_put<char>(1) {}

    ~DiagnosticNumbers() override = default;

    iter_type do_put(iter_type out, std::ios_base&, char_type, unsigned long) const override {
        *out++ = 'N';
        return out;
    }

    iter_type do_put(iter_type out, std::ios_base&, char_type, unsigned long long) const override {
        *out++ = 'N';
        return out;
    }
};

void native_telemetry() {
    Fixture fixture;
    fixture.telemetry();
    auto& work = fixture.storage().get(fixture.key());
    check(fixture.counts.scope_starts == 0, "No telemetry before first poll");
    work.wait();
    auto content = std::move(work.take_result()).value();
    check(fixture.counts.context_ok && fixture.counts.scope_successes == 0 &&
              fixture.counts.scope_drops == 0,
          "Acquisition activation and receipt transfer");
    check(content.stream.poll_next().kind == StreamPoll<StorageChunk>::Kind::Item,
          "Read first item");
    check(!fixture.counts.stream_active && !fixture.counts.active,
          "Storage stream does not reactivate acquisition scope");
    check(content.stream.poll_next().kind == StreamPoll<StorageChunk>::Kind::End, "Read EOF");
    check(fixture.counts.scope_successes == 1 && fixture.counts.scope_drops == 1,
          "Receipt ends scope at EOF");
    fixture.counts.throw_provider = true;
    auto& failure = fixture.storage().head(fixture.key());
    bool threw = false;
    try {
        (void)failure.poll();
    } catch (const std::runtime_error&) {
        threw = true;
    }
    check(threw && fixture.counts.telemetry_errors.back() == "cancelled",
          "Provider exception unwinds as cancelled receipt");
    fixture.counts.throw_provider = false;
    fixture.counts.throw_observer = true;
    fixture.counts.throw_telemetry = true;
    check(fixture.storage().head(fixture.key()).wait().is_ok(),
          "Observer and telemetry failures remain fail-open");
    Fixture fallback(nullptr, {}, false);
    auto& numbers = fallback.global.make_resource<DiagnosticNumbers>();
    std::ostringstream output;
    auto original_locale = std::locale::global(std::locale(std::locale::classic(), &numbers));

    struct Restore {
        std::streambuf* original;
        std::locale original_locale;

        ~Restore() {
            std::cerr.rdbuf(original);
            std::locale::global(original_locale);
        }
    } restore{std::cerr.rdbuf(output.rdbuf()), std::move(original_locale)};

    check(fallback.storage().head(fallback.key()).wait().is_ok(),
          "Fallback observer keeps business result");
    auto line = output.str();
    check(
        line.starts_with(
            "[ObjectStorage] operation=head comment=read attachment trace=trace-a outcome=success elapsed_ms=") &&
            line.ends_with("\n") && line.find("PRIVATE") == std::string::npos,
        "Fallback diagnostics remain independent of disabled LogManager and hide keys");
    auto digits = std::string_view(line).substr(line.find("elapsed_ms=") +
                                                std::string_view("elapsed_ms=").size());
    digits.remove_suffix(1);
    check(!digits.empty() && std::all_of(digits.begin(),
                                         digits.end(),
                                         [](unsigned char c) {
                                             return c >= '0' && c <= '9';
                                         }),
          "Fallback milliseconds retain Rust's locale-independent decimal representation");
}

void native_publication() {
    ContextLimits limits;
    limits.user.max_objects = 128;
    for (unsigned remaining : {0u, 1u}) {
        Fixture fixture(nullptr, limits);
        fixture.telemetry();
        fixture.counts.exhaust_at = 1;
        fixture.counts.remaining_slots = remaining;
        auto& operation = fixture.storage().get(fixture.key());
        operation.wait();
        auto content = std::move(operation.take_result()).value();
        bool rejected = false;
        try {
            (void)content.stream.poll_next();
        } catch (const MemoryLimitError& error) {
            rejected = error.kind() == MemoryLimitError::Kind::Objects;
        }
        check(rejected && fixture.counts.source_closed == 1,
              "Failed inner/outer item publication closes its source");
        check(fixture.counts.events.size() == 1 &&
                  text(field(fixture.counts.events[0], "outcome")) == "cancelled" &&
                  integer(field(fixture.counts.events[0], "source_closed")) == 1,
              "Failed publication cancels rather than inventing a provider error");
        check(fixture.counts.telemetry_errors.size() == 1 &&
                  fixture.counts.telemetry_errors[0] == "cancelled",
              "Failed publication finishes storage telemetry exactly once");
    }
}

void native_values() {
    Fixture fixture;
    auto memory = fixture.user_context->memory_resource();
    auto key = fixture.key();
    auto global_key = detail::clone_in(fixture.global.memory_resource(), key);
    check(global_key.memory_resource() == fixture.global.memory_resource(),
          "Explicit key retention");
    check(ObjectKey::create(memory, " ").is_ok(), "Whitespace key is valid");
    check(ObjectKey::create(memory, std::string_view("\xff", 1)).is_err(),
          "Invalid UTF-8 key rejected");
    auto options = PutOptions::create(memory, MAX_PUT_SIZE, WriteMode::Replace);
    check(options.is_ok() &&
              PutOptions::create(memory, MAX_PUT_SIZE + 1, WriteMode::Replace).is_err(),
          "64-bit put size bound");
    check(options.value().with_content_type(" ").is_ok() &&
              options.value().with_content_type("").is_err(),
          "Storage-specific header rules");
    check(debug_string(memory, key) == "ObjectKey[masked]", "Key Debug masking");
    auto stream = source(memory, fixture.counts);
    rejects(
        [&] {
            (void)detail::move_in(fixture.global.memory_resource(), std::move(stream));
        },
        "Live streams cannot be retained into Global");
    stream.reset();
    check(fixture.counts.source_closed == 1, "Rejected retention leaves source closable");
}
}

int main(int argc, char** argv) {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        if (argc == 2) {
            auto name = std::string_view(argv[1]);
            if (name == "values") {
                native_values();
            } else if (name == "context") {
                native_context();
            } else if (name == "streams") {
                native_streams();
            } else if (name == "lifetime") {
                native_lifetime();
            } else if (name == "telemetry") {
                native_telemetry();
            } else if (name == "publication") {
                native_publication();
            } else {
                throw std::invalid_argument("Unknown native storage family");
            }
            return 0;
        }
        GlobalContext global;
        auto memory = global.memory_resource();
        std::string line;
        std::getline(std::cin, line);
        auto input = Json::parse(memory, line);
        check(input.has_value(), "Canonical protocol input is JSON");
        auto output = text(field(input.value(), "kind")) == "runtime"
                          ? observe_runtime(memory, input.value())
                          : observe_value(memory, input.value());
        std::cout << "TEAQL_PROBE_RESULT " << output.dump(memory) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Storage probe failed: " << error.what() << '\n';
        return 1;
    }
}
