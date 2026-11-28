#pragma once
#include <teaql/core/json.hpp>
#include <teaql/core/request_tree.hpp>
#include <teaql/async/operation.hpp>
#include <teaql/memory/object_borrow.hpp>
#include <map>
#include <span>

namespace teaql {
class UserContext;
class DebugWriter;

enum class HttpMethod { Get, Post, Put, Delete };
enum class HttpIntentKind { Purpose, Audit };
enum class HttpRetryMode { None, ConfirmedIdempotent };
enum class HttpFailure {
    InvalidInput,
    ProfileNotConfigured,
    Timeout,
    Cancelled,
    RateLimited,
    CircuitOpen,
    ResponseTooLarge,
    MalformedResponse,
    AmbiguousOutcome,
    UpstreamFailure
};
std::string_view as_str(HttpFailure);
using HttpHeaders = std::pmr::map<String, String, std::less<>>;

namespace detail {
class HttpCancellationState;
class HttpCancellationWait;
class HttpCancellableOperation;
}

// Shared cancellation identity within an explicit Context. Copies borrow the
// same registered state; they never extend the owning Context lifetime.
class HttpCancellation {
public:
    using allocator_type = Allocator;

    class NativeSignal {
    public:
        // Like WakeSignal::notify, native signalling is valid only while its
        // owner remains alive. Join native users before closing that Context.
        void cancel() const noexcept;
        bool is_cancelled() const noexcept;

    private:
        friend class HttpCancellation;

        explicit NativeSignal(detail::HttpCancellationState& state) : state_(&state) {}

        detail::HttpCancellationState* state_;
    };

    HttpCancellation(std::allocator_arg_t, Allocator);
    HttpCancellation(std::allocator_arg_t, Allocator, const HttpCancellation&);
    HttpCancellation(std::allocator_arg_t, Allocator, HttpCancellation&&);
    HttpCancellation(const HttpCancellation&) = default;
    HttpCancellation(HttpCancellation&&) noexcept = default;
    HttpCancellation& operator=(const HttpCancellation&);
    HttpCancellation& operator=(HttpCancellation&&);

    void cancel() const;
    bool is_cancelled() const;
    NativeSignal native_signal() const;
    AsyncOperation<std::monostate>& cancelled(Memory destination) const;
    Memory memory_resource() const;

private:
    friend class detail::HttpCancellationWait;
    friend class detail::HttpCancellableOperation;
    ArenaBorrow<detail::HttpCancellationState> state_;
};

class HttpCall {
public:
    using allocator_type = Allocator;
    static Result<HttpCall, HttpFailure> create(Memory,
                                                std::string_view profile,
                                                HttpMethod,
                                                std::string_view relative_path,
                                                const HttpHeaders&,
                                                std::span<const std::uint8_t> body,
                                                std::optional<std::string_view> content_type,
                                                std::string_view comment,
                                                HttpIntentKind,
                                                std::string_view intent,
                                                HttpRetryMode);
    static Result<HttpCall, HttpFailure> get(Memory,
                                             std::string_view profile,
                                             std::string_view path,
                                             std::string_view comment,
                                             std::string_view purpose);
    static Result<HttpCall, HttpFailure> post_text(Memory,
                                                   std::string_view profile,
                                                   std::string_view path,
                                                   std::string_view body,
                                                   std::string_view comment,
                                                   std::string_view purpose);

    HttpCall(std::allocator_arg_t, Allocator, const HttpCall&);
    HttpCall(std::allocator_arg_t, Allocator, HttpCall&&);
    HttpCall(const HttpCall&) = delete;
    HttpCall(HttpCall&&) noexcept = default;
    HttpCall& operator=(HttpCall&&);

    HttpCall with_retry_mode(HttpRetryMode) const;
    Result<HttpCall, HttpFailure> with_parent_trace_chain(std::span<const TraceNode>) const;
    Result<HttpCall, HttpFailure> with_parent_request_scope(const QueryRequestScope&) const;
    TraceChain business_trace_chain() const;
    String business_trace_projection() const;
    Result<std::monostate, HttpFailure> validate() const;

    std::string_view profile() const noexcept {
        return profile_;
    }

    HttpMethod method() const noexcept {
        return method_;
    }

    std::string_view relative_path() const noexcept {
        return relative_path_;
    }

    const HttpHeaders& headers() const noexcept {
        return headers_;
    }

    std::span<const std::uint8_t> body() const noexcept {
        return body_;
    }

    std::optional<std::string_view> content_type() const noexcept {
        return content_type_ ? std::optional<std::string_view>(*content_type_) : std::nullopt;
    }

    std::string_view comment() const noexcept {
        return comment_;
    }

    HttpIntentKind intent_kind() const noexcept {
        return intent_kind_;
    }

    std::string_view intent() const noexcept {
        return intent_;
    }

    HttpRetryMode retry_mode() const noexcept {
        return retry_mode_;
    }

    Memory memory_resource() const noexcept {
        return profile_.get_allocator().resource();
    }

    bool operator==(const HttpCall&) const = default;

private:
    HttpCall(Memory,
             std::string_view,
             HttpMethod,
             std::string_view,
             const HttpHeaders&,
             std::span<const std::uint8_t>,
             std::optional<std::string_view>,
             std::string_view,
             HttpIntentKind,
             std::string_view,
             HttpRetryMode);
    String profile_;
    HttpMethod method_;
    String relative_path_;
    HttpHeaders headers_;
    Vector<std::uint8_t> body_;
    std::optional<String> content_type_;
    String comment_;
    HttpIntentKind intent_kind_;
    String intent_;
    HttpRetryMode retry_mode_;
    TraceChain parent_trace_chain_;
};

class HttpResponse {
public:
    using allocator_type = Allocator;
    static Result<HttpResponse, HttpFailure>
    create(Memory, std::uint16_t status, std::span<const std::uint8_t> body, std::uint8_t attempts);
    HttpResponse(std::allocator_arg_t, Allocator, const HttpResponse&);
    HttpResponse(std::allocator_arg_t, Allocator, HttpResponse&&);
    HttpResponse(const HttpResponse&) = delete;
    HttpResponse(HttpResponse&&) noexcept = default;
    HttpResponse& operator=(HttpResponse&&);

    std::uint16_t status() const noexcept {
        return status_;
    }

    std::span<const std::uint8_t> body() const noexcept {
        return body_;
    }

    std::uint8_t attempts() const noexcept {
        return attempts_;
    }

    Result<String, HttpFailure> text(Memory destination) const;
    Result<Json, HttpFailure> json_value(Memory destination) const;

    Memory memory_resource() const noexcept {
        return body_.get_allocator().resource();
    }

    bool operator==(const HttpResponse&) const = default;

private:
    HttpResponse(Memory, std::uint16_t, std::span<const std::uint8_t>, std::uint8_t);
    std::uint16_t status_;
    Vector<std::uint8_t> body_;
    std::uint8_t attempts_;
};

using HttpRequestOperation = AsyncOperation<Result<HttpResponse, HttpFailure>>;

// Applications own profiles, destinations, pools, limits and retry policy.
// Implementations return an operation in user_context.memory_resource() and
// quiesce native work before releasing its referenced host memory.
class HttpRequestService {
public:
    virtual ~HttpRequestService() = default;
    virtual Memory memory_resource() const noexcept = 0;
    virtual HttpRequestOperation& execute(const UserContext& user_context,
                                          const HttpCall&) const = 0;
    virtual HttpRequestOperation& execute_cancellable(const UserContext& user_context,
                                                      const HttpCall&,
                                                      const HttpCancellation&) const;
};

void write_debug(DebugWriter&, HttpMethod);
void write_debug(DebugWriter&, HttpIntentKind);
void write_debug(DebugWriter&, HttpRetryMode);
void write_debug(DebugWriter&, HttpFailure);
void write_debug(DebugWriter&, const HttpCall&);
void write_debug(DebugWriter&, const HttpResponse&);
}

namespace teaql::http {
using ::teaql::HttpCall;
using ::teaql::HttpCancellation;
using ::teaql::HttpFailure;
using ::teaql::HttpHeaders;
using ::teaql::HttpIntentKind;
using ::teaql::HttpMethod;
using ::teaql::HttpRequestOperation;
using ::teaql::HttpRequestService;
using ::teaql::HttpResponse;
using ::teaql::HttpRetryMode;
bool contains_control(std::string_view);
}
