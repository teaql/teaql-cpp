#include <teaql/runtime/context.hpp>
#include <teaql/runtime/http.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/text.hpp>
#include <mutex>

namespace teaql {
namespace {
bool ascii_alpha(unsigned char value) {
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z');
}

bool ascii_alphanumeric(unsigned char value) {
    return ascii_alpha(value) || (value >= '0' && value <= '9');
}

bool nonblank(std::string_view value) {
    if (!detail::identity_utf8(value)) {
        return false;
    }
    detail::trim(value);
    return !value.empty();
}

bool equal_ascii_case(std::string_view first, std::string_view second) {
    if (first.size() != second.size()) {
        return false;
    }
    for (std::size_t i = 0; i < first.size(); ++i) {
        auto lower = [](unsigned char value) {
            return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
        };
        if (lower(first[i]) != lower(second[i])) {
            return false;
        }
    }
    return true;
}

bool safe_header(std::string_view name, std::string_view value) {
    if (name.empty() || !detail::identity_utf8(value) || http::contains_control(value)) {
        return false;
    }
    for (unsigned char byte : name) {
        if (!ascii_alphanumeric(byte) &&
            std::string_view("!#$%&'*+-.^_`|~").find(byte) == std::string_view::npos) {
            return false;
        }
    }
    for (auto forbidden : {"host", "connection", "content-length", "transfer-encoding"}) {
        if (equal_ascii_case(name, forbidden)) {
            return false;
        }
    }
    return true;
}

bool valid_parent(std::span<const TraceNode> parent) {
    if (parent.size() > 63) {
        return false;
    }
    for (std::size_t index = 0; index < parent.size(); ++index) {
        const auto& node = parent[index];
        const bool kind =
            index == 0 ? node.kind == TraceKind::Purpose || node.kind == TraceKind::AuditReason
                       : node.kind == TraceKind::Comment;
        if (!kind || node.entity_id || !nonblank(node.comment) ||
            !detail::identity_utf8(node.entity_type)) {
            return false;
        }
    }
    return true;
}

String safe_comment(Memory memory, std::string_view text) {
    String result(memory);
    for (std::size_t offset = 0; offset < text.size(); ++offset) {
        auto byte = static_cast<unsigned char>(text[offset]);
        if (byte < 0x20 || byte == 0x7f) {
            result += ' ';
            continue;
        }
        if (byte == 0xc2 && offset + 1 < text.size() &&
            static_cast<unsigned char>(text[offset + 1]) >= 0x80 &&
            static_cast<unsigned char>(text[offset + 1]) <= 0x9f) {
            result += ' ';
            ++offset;
            continue;
        }
        result += text[offset];
    }
    return result;
}

std::string_view bytes_view(std::span<const std::uint8_t> bytes) {
    return bytes.empty()
               ? std::string_view{}
               : std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

HttpCall bind_call(Memory destination, const HttpCall& call) {
    auto& origin = detail::resource_arena(call.memory_resource());
    if (!origin.can_lend_to(detail::resource_arena(destination))) {
        throw std::invalid_argument("HTTP call requires an explicit destination copy");
    }
    return detail::clone_in(destination, call);
}

ResourceBorrow<const HttpRequestService> bind_service(Memory destination,
                                                      const HttpRequestService& service) {
    auto registered = detail::ContextResources::entry(detail::resource_arena(destination),
                                                      service.memory_resource(),
                                                      const_cast<HttpRequestService&>(service));
    if (!registered.slot) {
        throw std::invalid_argument("HTTP service must be a registered Context resource");
    }
    return ResourceBorrow<const HttpRequestService>(
        std::allocator_arg, Allocator(destination), service, *registered.owner, registered.slot);
}
}

namespace http {
bool contains_control(std::string_view text) {
    if (!detail::identity_utf8(text)) {
        return true;
    }
    for (std::size_t offset = 0; offset < text.size(); ++offset) {
        auto byte = static_cast<unsigned char>(text[offset]);
        if (byte < 0x20 || byte == 0x7f ||
            (byte == 0xc2 && offset + 1 < text.size() &&
             static_cast<unsigned char>(text[offset + 1]) >= 0x80 &&
             static_cast<unsigned char>(text[offset + 1]) <= 0x9f)) {
            return true;
        }
    }
    return false;
}
}

std::string_view as_str(HttpFailure failure) {
    switch (failure) {
    case HttpFailure::InvalidInput:
        return "HTTP invalid input";
    case HttpFailure::ProfileNotConfigured:
        return "HTTP profile not configured";
    case HttpFailure::Timeout:
        return "HTTP timeout";
    case HttpFailure::Cancelled:
        return "HTTP cancelled";
    case HttpFailure::RateLimited:
        return "HTTP rate limited";
    case HttpFailure::CircuitOpen:
        return "HTTP circuit open";
    case HttpFailure::ResponseTooLarge:
        return "HTTP response too large";
    case HttpFailure::MalformedResponse:
        return "HTTP malformed response";
    case HttpFailure::AmbiguousOutcome:
        return "HTTP ambiguous outcome";
    case HttpFailure::UpstreamFailure:
        return "HTTP upstream failure";
    }
    throw std::invalid_argument("Unknown HTTP failure code");
}

HttpCall::HttpCall(Memory memory,
                   std::string_view profile,
                   HttpMethod method,
                   std::string_view path,
                   const HttpHeaders& headers,
                   std::span<const std::uint8_t> body,
                   std::optional<std::string_view> content_type,
                   std::string_view comment,
                   HttpIntentKind intent_kind,
                   std::string_view intent,
                   HttpRetryMode retry)
    : profile_(profile, memory), method_(method), relative_path_(path, memory),
      headers_(headers, memory), body_(body.begin(), body.end(), memory),
      content_type_(content_type ? std::optional<String>(String(*content_type, memory))
                                 : std::nullopt),
      comment_(comment, memory), intent_kind_(intent_kind), intent_(intent, memory),
      retry_mode_(retry), parent_trace_chain_(memory) {}

HttpCall::HttpCall(std::allocator_arg_t, Allocator allocator, const HttpCall& source)
    : HttpCall(allocator.resource(),
               source.profile_,
               source.method_,
               source.relative_path_,
               source.headers_,
               source.body_,
               source.content_type(),
               source.comment_,
               source.intent_kind_,
               source.intent_,
               source.retry_mode_) {
    parent_trace_chain_ = TraceChain(source.parent_trace_chain_, allocator.resource());
}

HttpCall::HttpCall(std::allocator_arg_t, Allocator allocator, HttpCall&& source)
    : HttpCall(detail::move_to(allocator.resource(), std::move(source))) {}

HttpCall& HttpCall::operator=(HttpCall&& source) {
    return detail::assign_scoped(*this, std::move(source));
}

Result<HttpCall, HttpFailure> HttpCall::create(Memory memory,
                                               std::string_view profile,
                                               HttpMethod method,
                                               std::string_view path,
                                               const HttpHeaders& headers,
                                               std::span<const std::uint8_t> body,
                                               std::optional<std::string_view> content_type,
                                               std::string_view comment,
                                               HttpIntentKind intent_kind,
                                               std::string_view intent,
                                               HttpRetryMode retry) {
    HttpCall call(memory,
                  profile,
                  method,
                  path,
                  headers,
                  body,
                  content_type,
                  comment,
                  intent_kind,
                  intent,
                  retry);
    auto valid = call.validate();
    if (!valid) {
        return Result<HttpCall, HttpFailure>::err(memory, valid.error());
    }
    return Result<HttpCall, HttpFailure>::ok(memory, std::move(call));
}

Result<HttpCall, HttpFailure> HttpCall::get(Memory memory,
                                            std::string_view profile,
                                            std::string_view path,
                                            std::string_view comment,
                                            std::string_view purpose) {
    return create(memory,
                  profile,
                  HttpMethod::Get,
                  path,
                  HttpHeaders(memory),
                  {},
                  std::nullopt,
                  comment,
                  HttpIntentKind::Purpose,
                  purpose,
                  HttpRetryMode::None);
}

Result<HttpCall, HttpFailure> HttpCall::post_text(Memory memory,
                                                  std::string_view profile,
                                                  std::string_view path,
                                                  std::string_view body,
                                                  std::string_view comment,
                                                  std::string_view purpose) {
    if (!detail::identity_utf8(body)) {
        return Result<HttpCall, HttpFailure>::err(memory, HttpFailure::InvalidInput);
    }
    return create(memory,
                  profile,
                  HttpMethod::Post,
                  path,
                  HttpHeaders(memory),
                  {reinterpret_cast<const std::uint8_t*>(body.data()), body.size()},
                  "text/plain; charset=utf-8",
                  comment,
                  HttpIntentKind::Purpose,
                  purpose,
                  HttpRetryMode::None);
}

Result<std::monostate, HttpFailure> HttpCall::validate() const {
    auto memory = memory_resource();
    const bool method = method_ == HttpMethod::Get || method_ == HttpMethod::Post ||
                        method_ == HttpMethod::Put || method_ == HttpMethod::Delete;
    if (profile_.empty() || profile_.size() > 64 || !ascii_alpha(profile_.front()) || !method ||
        (intent_kind_ != HttpIntentKind::Purpose && intent_kind_ != HttpIntentKind::Audit) ||
        (retry_mode_ != HttpRetryMode::None && retry_mode_ != HttpRetryMode::ConfirmedIdempotent) ||
        !nonblank(relative_path_) || !nonblank(comment_) || !nonblank(intent_) ||
        ((method_ == HttpMethod::Get || method_ == HttpMethod::Delete) && !body_.empty()) ||
        (content_type_ && http::contains_control(*content_type_))) {
        return Result<std::monostate, HttpFailure>::err(memory, HttpFailure::InvalidInput);
    }
    for (unsigned char byte : profile_) {
        if (!ascii_alphanumeric(byte) && byte != '_' && byte != '-') {
            return Result<std::monostate, HttpFailure>::err(memory, HttpFailure::InvalidInput);
        }
    }
    for (const auto& [name, value] : headers_) {
        if (!safe_header(name, value)) {
            return Result<std::monostate, HttpFailure>::err(memory, HttpFailure::InvalidInput);
        }
    }
    return Result<std::monostate, HttpFailure>::ok(memory, {});
}

HttpCall HttpCall::with_retry_mode(HttpRetryMode retry) const {
    if (retry != HttpRetryMode::None && retry != HttpRetryMode::ConfirmedIdempotent) {
        throw std::invalid_argument("Unknown HTTP retry mode");
    }
    auto copy = detail::clone_in(memory_resource(), *this);
    copy.retry_mode_ = retry;
    return copy;
}

Result<HttpCall, HttpFailure>
HttpCall::with_parent_trace_chain(std::span<const TraceNode> parent) const {
    auto memory = memory_resource();
    if (!valid_parent(parent)) {
        return Result<HttpCall, HttpFailure>::err(memory, HttpFailure::InvalidInput);
    }
    auto copy = detail::clone_in(memory, *this);
    copy.parent_trace_chain_ = TraceChain(parent.begin(), parent.end(), memory);
    return Result<HttpCall, HttpFailure>::ok(memory, std::move(copy));
}

Result<HttpCall, HttpFailure>
HttpCall::with_parent_request_scope(const QueryRequestScope& scope) const {
    return with_parent_trace_chain(scope.trace_chain());
}

TraceChain HttpCall::business_trace_chain() const {
    auto memory = memory_resource();
    TraceChain chain(parent_trace_chain_, memory);
    if (chain.empty()) {
        chain.emplace_back(intent_kind_ == HttpIntentKind::Purpose ? TraceKind::Purpose
                                                                   : TraceKind::AuditReason,
                           profile_,
                           intent_);
    }
    chain.emplace_back(TraceKind::Comment, profile_, comment_);
    return chain;
}

String HttpCall::business_trace_projection() const {
    auto memory = memory_resource();
    Json::Array nodes(memory);
    for (const auto& node : business_trace_chain()) {
        auto value = detail::model_json(memory);
        detail::model_put(value,
                          "kind",
                          node.kind == TraceKind::Purpose       ? "PURPOSE"
                          : node.kind == TraceKind::AuditReason ? "AUDIT_REASON"
                                                                : "COMMENT");
        detail::model_put(value, "comment", safe_comment(memory, node.comment));
        nodes.emplace_back(std::move(value));
    }
    return Json(memory, nodes).dump(memory);
}

HttpResponse::HttpResponse(Memory memory,
                           std::uint16_t status,
                           std::span<const std::uint8_t> body,
                           std::uint8_t attempts)
    : status_(status), body_(body.begin(), body.end(), memory), attempts_(attempts) {}

HttpResponse::HttpResponse(std::allocator_arg_t, Allocator allocator, const HttpResponse& source)
    : HttpResponse(allocator.resource(), source.status_, source.body_, source.attempts_) {}

HttpResponse::HttpResponse(std::allocator_arg_t, Allocator allocator, HttpResponse&& source)
    : HttpResponse(detail::move_to(allocator.resource(), std::move(source))) {}

HttpResponse& HttpResponse::operator=(HttpResponse&& source) {
    return detail::assign_scoped(*this, std::move(source));
}

Result<HttpResponse, HttpFailure> HttpResponse::create(Memory memory,
                                                       std::uint16_t status,
                                                       std::span<const std::uint8_t> body,
                                                       std::uint8_t attempts) {
    if (status < 100 || status > 599 || attempts == 0) {
        return Result<HttpResponse, HttpFailure>::err(memory, HttpFailure::InvalidInput);
    }
    return Result<HttpResponse, HttpFailure>::ok(memory,
                                                 HttpResponse(memory, status, body, attempts));
}

Result<String, HttpFailure> HttpResponse::text(Memory destination) const {
    auto text = bytes_view(body_);
    if (!detail::identity_utf8(text)) {
        return Result<String, HttpFailure>::err(destination, HttpFailure::MalformedResponse);
    }
    return Result<String, HttpFailure>::ok(destination, String(text, destination));
}

Result<Json, HttpFailure> HttpResponse::json_value(Memory destination) const {
    auto text = bytes_view(body_);
    if (detail::identity_utf8(text)) {
        if (auto parsed = Json::parse(destination, text)) {
            return Result<Json, HttpFailure>::ok(destination, std::move(*parsed));
        }
    }
    return Result<Json, HttpFailure>::err(destination, HttpFailure::MalformedResponse);
}

namespace detail {
class HttpCancellationState;

struct HttpCancellationSubscription {
    HttpCancellationState* state = nullptr;
    HttpCancellationSubscription* previous = nullptr;
    HttpCancellationSubscription* next = nullptr;
    WakeSignal* wake = nullptr;
    void reset() noexcept;

    ~HttpCancellationSubscription() {
        reset();
    }

    HttpCancellationSubscription() = default;
    HttpCancellationSubscription(const HttpCancellationSubscription&) = delete;
    HttpCancellationSubscription& operator=(const HttpCancellationSubscription&) = delete;
};

class HttpCancellationState {
public:
    explicit HttpCancellationState(Memory memory) : memory_(memory) {}

    ~HttpCancellationState() {
        std::lock_guard lock(mutex_);
        if (first_) {
            std::terminate();
        }
    }

    Memory memory_resource() const noexcept {
        return memory_;
    }

    void cancel() noexcept {
        std::lock_guard lock(mutex_);
        if (!std::exchange(cancelled_, true)) {
            for (auto* entry = first_; entry; entry = entry->next) {
                entry->wake->notify();
            }
        }
    }

    bool is_cancelled() const noexcept {
        std::lock_guard lock(mutex_);
        return cancelled_;
    }

    bool subscribe(HttpCancellationSubscription& entry, WakeSignal& wake) {
        std::lock_guard lock(mutex_);
        if (cancelled_) {
            return true;
        }
        if (entry.state) {
            if (entry.state != this || entry.wake != &wake) {
                throw std::logic_error("HTTP cancellation waiter already has a different owner");
            }
            return false;
        }
        entry.state = this;
        entry.wake = &wake;
        entry.next = first_;
        if (first_) {
            first_->previous = &entry;
        }
        first_ = &entry;
        return false;
    }

    void unsubscribe(HttpCancellationSubscription& entry) noexcept {
        std::lock_guard lock(mutex_);
        const auto unlink_previous = [&]() {
            if (entry.previous) {
                entry.previous->next = entry.next;
                return;
            }
            first_ = entry.next;
        };
        unlink_previous();
        if (entry.next) {
            entry.next->previous = entry.previous;
        }
        entry.state = nullptr;
        entry.previous = nullptr;
        entry.next = nullptr;
        entry.wake = nullptr;
    }

private:
    Memory memory_;
    mutable std::mutex mutex_;
    bool cancelled_ = false;
    HttpCancellationSubscription* first_ = nullptr;
};

void HttpCancellationSubscription::reset() noexcept {
    if (state) {
        state->unsubscribe(*this);
    }
}

class HttpCancellationWait {
public:
    using allocator_type = Allocator;

    HttpCancellationWait(std::allocator_arg_t, Allocator allocator, const HttpCancellation& token)
        : token_(std::allocator_arg, allocator, token),
          state_(const_cast<HttpCancellationState&>(token_.state_.get())) {}

    std::optional<std::monostate> poll(WakeSignal& wake) {
        if (state_.subscribe(subscription_, wake)) {
            return std::monostate{};
        }
        return {};
    }

    void finish_and_wait() noexcept {
        subscription_.reset();
    }

    void cancel_and_wait() noexcept {
        subscription_.reset();
    }

private:
    HttpCancellation token_;
    HttpCancellationState& state_;
    HttpCancellationSubscription subscription_;
};

class HttpCancellableOperation {
public:
    using allocator_type = Allocator;
    using Output = Result<HttpResponse, HttpFailure>;

    HttpCancellableOperation(std::allocator_arg_t,
                             Allocator allocator,
                             const HttpRequestService& service,
                             const UserContext& user_context,
                             const HttpCall& call,
                             const HttpCancellation& token)
        : memory_(allocator.resource()), service_(bind_service(memory_, service)),
          user_context_(user_context), call_(bind_call(memory_, call)),
          token_(std::allocator_arg, allocator, token),
          cancellation_(const_cast<HttpCancellationState&>(token_.state_.get())) {}

    std::optional<Output> poll(WakeSignal& wake) {
        if (cancellation_.subscribe(subscription_, wake)) {
            stop();
            return Output::err(memory_, HttpFailure::Cancelled);
        }
        if (!child_) {
            child_ = &service_.get().execute(user_context_, call_);
            if (child_->memory_resource() != memory_) {
                throw std::invalid_argument("HTTP operation belongs to a different Context");
            }
        }
        forwarding_.attach(child_->wake_signal(), wake);
        if (!child_->poll()) {
            return {};
        }
        forwarding_.reset();
        return std::exchange(child_, nullptr)->take_result();
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }

private:
    void stop() noexcept {
        subscription_.reset();
        if (child_) {
            child_->cancel();
            child_ = nullptr;
        }
        forwarding_.reset();
    }

    Memory memory_;
    ResourceBorrow<const HttpRequestService> service_;
    const UserContext& user_context_;
    HttpCall call_;
    HttpCancellation token_;
    HttpCancellationState& cancellation_;
    HttpCancellationSubscription subscription_;
    HttpRequestOperation* child_ = nullptr;
    WakeSignal::Forward forwarding_;
};
}

HttpCancellation::HttpCancellation(std::allocator_arg_t, Allocator allocator)
    : state_(std::allocator_arg,
             allocator,
             detail::resource_arena(allocator.resource())
                 .make_resource<detail::HttpCancellationState>(allocator.resource())) {}

HttpCancellation::HttpCancellation(std::allocator_arg_t,
                                   Allocator allocator,
                                   const HttpCancellation& source)
    : state_(std::allocator_arg, allocator, source.state_) {}

HttpCancellation::HttpCancellation(std::allocator_arg_t,
                                   Allocator allocator,
                                   HttpCancellation&& source)
    : HttpCancellation(std::allocator_arg, allocator, std::as_const(source)) {}

HttpCancellation& HttpCancellation::operator=(const HttpCancellation& source) {
    auto rebound = ArenaBorrow<detail::HttpCancellationState>(
        std::allocator_arg, Allocator(memory_resource()), source.state_);
    state_ = std::move(rebound);
    return *this;
}

HttpCancellation& HttpCancellation::operator=(HttpCancellation&& source) {
    return *this = std::as_const(source);
}

void HttpCancellation::cancel() const {
    const_cast<detail::HttpCancellationState&>(state_.get()).cancel();
}

bool HttpCancellation::is_cancelled() const {
    return state_.get().is_cancelled();
}

HttpCancellation::NativeSignal HttpCancellation::native_signal() const {
    return NativeSignal(const_cast<detail::HttpCancellationState&>(state_.get()));
}

void HttpCancellation::NativeSignal::cancel() const noexcept {
    state_->cancel();
}

bool HttpCancellation::NativeSignal::is_cancelled() const noexcept {
    return state_->is_cancelled();
}

AsyncOperation<std::monostate>& HttpCancellation::cancelled(Memory destination) const {
    return make_operation<std::monostate, detail::HttpCancellationWait>(destination, *this);
}

Memory HttpCancellation::memory_resource() const {
    return state_.memory_resource();
}

HttpRequestOperation& HttpRequestService::execute_cancellable(const UserContext& user_context,
                                                              const HttpCall& call,
                                                              const HttpCancellation& token) const {
    return make_operation<Result<HttpResponse, HttpFailure>, detail::HttpCancellableOperation>(
        user_context.memory_resource(), *this, user_context, call, token);
}

Result<ResourceBorrow<const HttpRequestService>, HttpFailure> UserContext::http_requests() const {
    auto memory = memory_resource();
    auto service = require_resource<HttpRequestService>();
    if (!service) {
        return Result<ResourceBorrow<const HttpRequestService>, HttpFailure>::err(
            memory, HttpFailure::ProfileNotConfigured);
    }
    return Result<ResourceBorrow<const HttpRequestService>, HttpFailure>::ok(
        memory, std::move(service).value());
}

void write_debug(DebugWriter& writer, HttpMethod value) {
    switch (value) {
    case HttpMethod::Get:
        writer.raw("Get");
        return;
    case HttpMethod::Post:
        writer.raw("Post");
        return;
    case HttpMethod::Put:
        writer.raw("Put");
        return;
    case HttpMethod::Delete:
        writer.raw("Delete");
        return;
    }
    throw std::invalid_argument("Unknown HTTP method");
}

void write_debug(DebugWriter& writer, HttpIntentKind value) {
    switch (value) {
    case HttpIntentKind::Purpose:
        writer.raw("Purpose");
        return;
    case HttpIntentKind::Audit:
        writer.raw("Audit");
        return;
    }
    throw std::invalid_argument("Unknown HTTP intent kind");
}

void write_debug(DebugWriter& writer, HttpRetryMode value) {
    switch (value) {
    case HttpRetryMode::None:
        writer.raw("None");
        return;
    case HttpRetryMode::ConfirmedIdempotent:
        writer.raw("ConfirmedIdempotent");
        return;
    }
    throw std::invalid_argument("Unknown HTTP retry mode");
}

void write_debug(DebugWriter& writer, HttpFailure value) {
    switch (value) {
    case HttpFailure::InvalidInput:
        writer.raw("InvalidInput");
        return;
    case HttpFailure::ProfileNotConfigured:
        writer.raw("ProfileNotConfigured");
        return;
    case HttpFailure::Timeout:
        writer.raw("Timeout");
        return;
    case HttpFailure::Cancelled:
        writer.raw("Cancelled");
        return;
    case HttpFailure::RateLimited:
        writer.raw("RateLimited");
        return;
    case HttpFailure::CircuitOpen:
        writer.raw("CircuitOpen");
        return;
    case HttpFailure::ResponseTooLarge:
        writer.raw("ResponseTooLarge");
        return;
    case HttpFailure::MalformedResponse:
        writer.raw("MalformedResponse");
        return;
    case HttpFailure::AmbiguousOutcome:
        writer.raw("AmbiguousOutcome");
        return;
    case HttpFailure::UpstreamFailure:
        writer.raw("UpstreamFailure");
        return;
    }
    throw std::invalid_argument("Unknown HTTP failure code");
}

void write_debug(DebugWriter& writer, const HttpCall& value) {
    writer.structure("HttpCall", [&](auto& fields) {
        fields.field("profile", [&](auto& out) {
            out.text(value.profile());
        });
        fields.field("method", [&](auto& out) {
            write_debug(out, value.method());
        });
        fields.field("details", [&](auto& out) {
            out.text("masked");
        });
    });
}

void write_debug(DebugWriter& writer, const HttpResponse& value) {
    writer.structure("HttpResponse", [&](auto& fields) {
        fields.field("status", [&](auto& out) {
            out.integer(value.status());
        });
        fields.field("attempts", [&](auto& out) {
            out.integer(value.attempts());
        });
        fields.field("body", [&](auto& out) {
            out.text("masked");
        });
    });
}
}
