#include <teaql/runtime.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../parity/fixture_value.hpp"
#include <atomic>
#include <iostream>
#include <semaphore>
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

struct Counts {
    using allocator_type = Allocator;
    String mode;
    unsigned calls = 0, polls = 0, closes = 0;
    bool context_ok = true, native_memory_valid = false;
    HttpFailure failure = HttpFailure::UpstreamFailure;
    Memory foreign_memory = nullptr;

    explicit Counts(std::allocator_arg_t, Allocator allocator)
        : mode("ready", allocator.resource()) {}
};

// The native worker is an explicit external resource. Its host bytes and wake
// borrow remain valid until cancel/finish has joined it.
struct Worker {
    Vector<std::uint8_t> bytes;
    std::binary_semaphore stop{0};
    std::thread thread;
    bool valid = false;

    Worker(Memory memory, WakeSignal& wake)
        : bytes(4096, std::uint8_t{0x5a}, memory), thread([this, &wake] {
              stop.acquire();
              valid = bytes.front() == 0x5a && bytes.back() == 0x5a;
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

struct Work {
    using allocator_type = Allocator;
    Memory memory;
    Counts& counts;
    std::optional<HttpCancellation::NativeSignal> signal;
    Worker* worker = nullptr;
    bool started = false, closed = false;

    Work(std::allocator_arg_t,
         Allocator allocator,
         Counts& counts,
         std::optional<HttpCancellation::NativeSignal> signal)
        : memory(allocator.resource()), counts(counts), signal(signal) {}

    std::optional<Result<HttpResponse, HttpFailure>> poll(WakeSignal& wake) {
        if (!std::exchange(started, true)) {
            ++counts.calls;
        }
        ++counts.polls;
        if (counts.mode == "native_pending") {
            if (!worker) {
                worker = &detail::resource_arena(memory).make_resource<Worker>(memory, wake);
            }
            return {};
        }
        if (counts.mode == "pending" || counts.mode == "pending_cancel" ||
            counts.mode == "pending_drop" || counts.mode == "shared_pending_cancel") {
            return {};
        }
        if (counts.mode == "cancel_in_provider") {
            check(bool(signal), "The full Context must expose the cancellation capability");
            signal->cancel();
        }
        if (counts.mode == "error") {
            return Result<HttpResponse, HttpFailure>::err(memory, counts.failure);
        }
        constexpr std::uint8_t body[]{'{', '"', 'o', 'k', '"', ':', 't', 'r', 'u', 'e', '}'};
        return HttpResponse::create(memory, 200, body, 1);
    }

    void stop() noexcept {
        if (!std::exchange(closed, true)) {
            if (worker) {
                worker->join();
                counts.native_memory_valid = worker->valid;
            }
            if (started) {
                ++counts.closes;
            }
            signal.reset();
        }
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }
};

struct Service : HttpRequestService {
    Memory memory;
    Counts& counts;

    Service(Memory memory, Counts& counts) : memory(memory), counts(counts) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    HttpRequestOperation& execute(const UserContext& user_context,
                                  const HttpCall& call) const override {
        auto* token = user_context.get_resource<HttpCancellation>();
        counts.context_ok &=
            token && user_context.trace_id() == "HTTP_PROBE" && call.profile() == "orders";
        return make_operation<Result<HttpResponse, HttpFailure>, Work>(
            counts.foreign_memory ? counts.foreign_memory : user_context.memory_resource(),
            counts,
            token ? std::optional<HttpCancellation::NativeSignal>(token->native_signal())
                  : std::nullopt);
    }
};

struct OverridingService final : Service {
    mutable unsigned entries = 0;

    OverridingService(Memory memory, Counts& counts) : Service(memory, counts) {}

    HttpRequestOperation& execute_cancellable(const UserContext& user_context,
                                              const HttpCall& call,
                                              const HttpCancellation& token) const override {
        ++entries;
        return HttpRequestService::execute_cancellable(user_context, call, token);
    }
};

struct Fixture {
    GlobalContext global;
    Counts& counts = global.make<Counts>();
    std::unique_ptr<UserContext> user_context;
    Service& service = global.make_resource<Service>(global.memory_resource(), counts);
    HttpCancellation* token;

    explicit Fixture(bool install = true) {
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(global.memory_resource()));
        options.environment.emplace(global.memory_resource());
        options.environment->emplace(String("TEAQL_LOG_ENDPOINT", global.memory_resource()),
                                     String("off", global.memory_resource()));
        auto& logger = global.make_resource<RuntimeLogger>(options);
        user_context = global.make_user_context(logger);
        user_context->set_trace_id("HTTP_PROBE");
        token = &user_context->make<HttpCancellation>();
        user_context->insert_resource(*user_context, *token);
        if (install) {
            user_context->set_http_request_service(global, service);
        }
    }

    HttpCall call() {
        auto value = HttpCall::get(
            user_context->memory_resource(), "orders", "orders/1", "load order", "render order");
        check(bool(value), "Fixture call must be valid");
        return std::move(value).value();
    }
};

void cancellation_contract() {
    Fixture fixture;
    auto memory = fixture.user_context->memory_resource();
    auto& first = fixture.token->cancelled(memory);
    auto& second = fixture.token->cancelled(memory);
    check(!first.poll() && !second.poll(), "Cancellation waiters start Pending");
    auto observed_first = first.wake_signal().ticket();
    auto observed_second = second.wake_signal().ticket();
    auto signal = fixture.token->native_signal();
    std::thread native([signal] {
        signal.cancel();
    });
    native.join();
    check(first.wake_signal().ticket() != observed_first &&
              second.wake_signal().ticket() != observed_second,
          "A native cancellation signal wakes every waiter");
    check(first.poll() && second.poll() && fixture.token->is_cancelled(),
          "Shared cancellation identity completes every waiter");
    auto call = fixture.call();
    auto& cancelled =
        fixture.service.execute_cancellable(*fixture.user_context, call, *fixture.token);
    const auto& result = cancelled.wait();
    check(!result && result.error() == HttpFailure::Cancelled && fixture.counts.calls == 0,
          "Pre-cancellation wins before provider work");
    auto copy = *fixture.token;
    check(copy.is_cancelled(), "Ordinary token copies share identity without ownership");

    Fixture multiple;
    multiple.counts.mode = "shared_pending_cancel";
    auto request = multiple.call();
    auto& left =
        multiple.service.execute_cancellable(*multiple.user_context, request, *multiple.token);
    auto& right =
        multiple.service.execute_cancellable(*multiple.user_context, request, *multiple.token);
    check(!left.poll() && !right.poll() && multiple.counts.calls == 2,
          "Multiple calls await one token");
    multiple.token->cancel();
    check(!left.wait() && !right.wait() && multiple.counts.closes == 2,
          "Shared cancellation closes each provider future once");

    Fixture callback;
    callback.counts.mode = "cancel_in_provider";
    auto during = callback.call();
    auto& completed =
        callback.service.execute_cancellable(*callback.user_context, during, *callback.token);
    check(bool(completed.wait()) && callback.token->is_cancelled() && callback.counts.closes == 1,
          "Provider readiness wins if cancellation first occurs inside its ready poll");
}

void lifetime_contract() {
    Fixture fixture;
    fixture.counts.mode = "native_pending";
    {
        auto request = fixture.call();
        auto& pending =
            fixture.service.execute_cancellable(*fixture.user_context, request, *fixture.token);
        check(!pending.poll(), "Native provider starts Pending");
    }
    auto escaped = *fixture.token;
    fixture.user_context.reset();
    check(fixture.counts.closes == 1 && fixture.counts.native_memory_valid &&
              fixture.global.live_user_bytes() == 0,
          "Context destruction joins native host-memory access before reclaiming blocks");
    bool expired = false;
    try {
        (void)escaped.is_cancelled();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired, "Cancellation borrows remain expired after actual UserContext deletion");

    Fixture dropped;
    dropped.counts.mode = "native_pending";
    auto call = dropped.call();
    auto& operation =
        dropped.service.execute_cancellable(*dropped.user_context, call, *dropped.token);
    check(!operation.poll(), "Drop fixture starts Pending");
    operation.cancel();
    check(dropped.counts.closes == 1 && dropped.counts.native_memory_valid &&
              !dropped.token->is_cancelled(),
          "Dropping one call joins its worker without cancelling the shared token");
}

void context_contract() {
    Fixture fixture;
    auto service = fixture.user_context->http_requests();
    check(bool(service) && &service.value().get() == &fixture.service,
          "Trusted Context lookup returns its registered service");
    auto call = fixture.call();
    auto& operation =
        service.value().get().execute_cancellable(*fixture.user_context, call, *fixture.token);
    check(bool(operation.wait()) && fixture.counts.context_ok && fixture.counts.closes == 1,
          "Provider calls receive the complete initiating Context and retain business results");
    auto reference = fixture.user_context->make_global_resource<OverridingService>(
        fixture.global.memory_resource(), fixture.counts);
    fixture.user_context->with_http_request_service(reference);
    auto replaced = fixture.user_context->http_requests();
    auto& overridden =
        replaced.value().get().execute_cancellable(*fixture.user_context, call, *fixture.token);
    check(bool(overridden.wait()) && fixture.user_context->get(reference).entries == 1 &&
              &service.value().get() == &fixture.service,
          "Context replacement preserves checked old borrows and virtual cancellation overrides");
    Fixture foreign;
    rejects(
        [&] {
            fixture.user_context->set_http_request_service(foreign.global, foreign.service);
        },
        "Foreign application services must be rejected");
    rejects(
        [&] {
            fixture.service.execute_cancellable(*fixture.user_context, call, *foreign.token);
        },
        "Foreign cancellation identities require an explicit permitted scope");
    auto& foreign_call = foreign.user_context->make<HttpCall>(foreign.call());
    rejects(
        [&] {
            fixture.service.execute_cancellable(
                *fixture.user_context, foreign_call, *fixture.token);
        },
        "Foreign User call data cannot be retained implicitly");
    fixture.counts.foreign_memory = fixture.global.memory_resource();
    auto& invalid =
        fixture.service.execute_cancellable(*fixture.user_context, call, *fixture.token);
    rejects(
        [&] {
            invalid.poll();
        },
        "A provider cannot publish an operation in another allocation domain");

    auto& global_token = fixture.global.make<HttpCancellation>();
    auto other = fixture.global.make_user_context();
    auto& waiting = global_token.cancelled(other->memory_resource());
    check(!waiting.poll(), "Global cancellation resources can lend to application Users");
    other.reset();
    global_token.cancel();
    check(global_token.is_cancelled(), "Closing a borrowing User detaches its cancellation waiter");
}

void values_contract() {
    Fixture fixture;
    HttpCall* retained = nullptr;
    std::optional<Result<String, HttpFailure>> retained_text;
    {
        auto memory = fixture.user_context->memory_resource();
        auto request = fixture.call();
        auto debug = debug_string(memory, request);
        check(debug.find("orders/1") == debug.npos && debug.find("render order") == debug.npos,
              "HTTP Debug exposes no path, business intent or body");
        auto root_intent = QueryIntent::create(memory, "load graph", "render graph");
        check(bool(root_intent), "The initiating request requires valid intent");
        auto root = QueryRequestScope::root(memory, "Order", root_intent.value());
        auto child = request.with_parent_request_scope(root);
        check(bool(child) && child.value().business_trace_chain().size() == 3 &&
                  child.value().business_trace_chain()[0].comment == "render graph",
              "HTTP business lineage snapshots its immutable initiating request");
        retained = &fixture.global.make<HttpCall>(child.value());
        constexpr std::uint8_t bytes[]{'P', 'R', 'I', 'V', 'A', 'T', 'E'};
        auto response = HttpResponse::create(memory, 200, bytes, 1);
        retained_text.emplace(response.value().text(fixture.global.memory_resource()));
    }
    fixture.user_context.reset();
    check(retained->business_trace_chain().back().comment == "load order" &&
              retained_text->value() == "PRIVATE",
          "Explicit destination copies retain independent HTTP value data");

    GlobalContext global;
    constexpr std::uint8_t invalid[]{0xff};
    auto malformed = HttpResponse::create(global.memory_resource(), 200, invalid, 1);
    check(bool(malformed) && !malformed.value().text(global.memory_resource()) &&
              !malformed.value().json_value(global.memory_resource()),
          "Opaque byte responses reject malformed UTF-8 only at text/JSON reads");
    auto bad = HttpCall::get(global.memory_resource(), "orders", "", "what", "why");
    check(!bad && bad.error() == HttpFailure::InvalidInput, "Blank HTTP paths fail explicitly");
    auto path_policy = HttpCall::get(global.memory_resource(),
                                     "orders",
                                     "https://example.invalid/",
                                     "inspect transport policy",
                                     "retain source responsibilities");
    check(bool(path_policy), "Profile transports own path policy beyond the core's nonblank check");
}

Vector<std::uint8_t> input_bytes(Memory memory, const Json& input) {
    Vector<std::uint8_t> result(memory);
    for (const auto& byte : std::get<Json::Array>(input.data)) {
        result.push_back(detail::model_integer<std::uint8_t>(byte, "byte"));
    }
    return result;
}

Json output_bytes(Memory memory, std::span<const std::uint8_t> bytes) {
    Json::Array result(memory);
    for (auto byte : bytes) {
        result.emplace_back(byte);
    }
    return Json(memory, result);
}

Json observe_call(Memory memory, const Json& input) {
    auto method =
        static_cast<HttpMethod>(detail::model_integer<unsigned>(field(input, "method"), "method"));
    auto intent = static_cast<HttpIntentKind>(
        detail::model_integer<unsigned>(field(input, "intent_kind"), "intent_kind"));
    auto retry =
        static_cast<HttpRetryMode>(detail::model_integer<unsigned>(field(input, "retry"), "retry"));
    HttpHeaders headers(std::less<>{}, memory);
    for (const auto& value : std::get<Json::Array>(field(input, "headers").data)) {
        const auto& pair = std::get<Json::Array>(value.data);
        headers.insert_or_assign(String(text(pair[0]), memory), String(text(pair[1]), memory));
    }
    auto body = input_bytes(memory, field(input, "body"));
    const auto& type = field(input, "content_type");
    auto content_type = std::holds_alternative<std::monostate>(type.data)
                            ? std::optional<std::string_view>{}
                            : std::optional<std::string_view>(text(type));
    auto factory = text(field(input, "factory"));
    auto call = [&] {
        if (factory == "get") {
            return HttpCall::get(memory,
                                 text(field(input, "profile")),
                                 text(field(input, "path")),
                                 text(field(input, "comment")),
                                 text(field(input, "intent")));
        }
        if (factory == "post_text") {
            auto body_text =
                body.empty()
                    ? std::string_view{}
                    : std::string_view(reinterpret_cast<const char*>(body.data()), body.size());
            return HttpCall::post_text(memory,
                                       text(field(input, "profile")),
                                       text(field(input, "path")),
                                       body_text,
                                       text(field(input, "comment")),
                                       text(field(input, "intent")));
        }
        return HttpCall::create(memory,
                                text(field(input, "profile")),
                                method,
                                text(field(input, "path")),
                                headers,
                                body,
                                content_type,
                                text(field(input, "comment")),
                                intent,
                                text(field(input, "intent")),
                                retry);
    }();
    if (call && factory != "new") {
        call = Result<HttpCall, HttpFailure>::ok(memory, call.value().with_retry_mode(retry));
    }
    const auto& parent = field(input, "parent");
    if (call && !std::holds_alternative<std::monostate>(parent.data)) {
        TraceChain nodes(memory);
        for (const auto& value : std::get<Json::Array>(parent.data)) {
            const auto& id = field(value, "id");
            auto& node = nodes.emplace_back(static_cast<TraceKind>(detail::model_integer<unsigned>(
                                                field(value, "kind"), "kind")),
                                            text(field(value, "name")),
                                            text(field(value, "comment")));
            if (!std::holds_alternative<std::monostate>(id.data)) {
                node.entity_id = detail::model_integer<std::uint64_t>(id, "id");
            }
        }
        call = call.value().with_parent_trace_chain(nodes);
    }
    auto result = detail::model_json(memory);
    detail::model_put(result, "ok", bool(call));
    detail::model_put(result, "error", call ? Json(memory) : Json(memory, as_str(call.error())));
    if (!call) {
        for (auto key : {"debug", "data", "trace", "projection"}) {
            detail::model_put(result, key, Json(memory));
        }
        return result;
    }
    const auto& value = call.value();
    detail::model_put(result, "debug", debug_string(memory, value));
    auto data = detail::model_json(memory);
    detail::model_put(data, "profile", value.profile());
    detail::model_put(data, "method", static_cast<unsigned>(value.method()));
    detail::model_put(data, "path", value.relative_path());
    Json::Array pairs(memory);
    for (const auto& [name, contents] : value.headers()) {
        Json::Array pair(memory);
        pair.emplace_back(name);
        pair.emplace_back(contents);
        pairs.emplace_back(pair);
    }
    detail::model_put(data, "headers", Json(memory, pairs));
    detail::model_put(data, "body", output_bytes(memory, value.body()));
    detail::model_put(data,
                      "content_type",
                      value.content_type() ? Json(memory, *value.content_type()) : Json(memory));
    detail::model_put(data, "comment", value.comment());
    detail::model_put(data, "intent_kind", static_cast<unsigned>(value.intent_kind()));
    detail::model_put(data, "intent", value.intent());
    detail::model_put(data, "retry", static_cast<unsigned>(value.retry_mode()));
    detail::model_put(result, "data", std::move(data));
    Json::Array trace(memory);
    for (const auto& node : value.business_trace_chain()) {
        auto out = detail::model_json(memory);
        detail::model_put(out, "kind", static_cast<unsigned>(node.kind));
        detail::model_put(out, "name", node.entity_type);
        detail::model_put(out, "id", node.entity_id ? Json(memory, *node.entity_id) : Json(memory));
        detail::model_put(out, "comment", node.comment);
        trace.emplace_back(std::move(out));
    }
    detail::model_put(result, "trace", Json(memory, trace));
    detail::model_put(result, "projection", value.business_trace_projection());
    return result;
}

Json observe_response(Memory memory, const Json& input) {
    auto body = input_bytes(memory, field(input, "body"));
    auto response = HttpResponse::create(
        memory,
        detail::model_integer<std::uint16_t>(field(input, "status"), "status"),
        body,
        detail::model_integer<std::uint8_t>(field(input, "attempts"), "attempts"));
    auto result = detail::model_json(memory);
    detail::model_put(result, "ok", bool(response));
    detail::model_put(
        result, "error", response ? Json(memory) : Json(memory, as_str(response.error())));
    if (!response) {
        for (auto key :
             {"debug", "status", "attempts", "body", "text_ok", "text", "json_ok", "json"}) {
            detail::model_put(result, key, Json(memory));
        }
        return result;
    }
    const auto& value = response.value();
    detail::model_put(result, "debug", debug_string(memory, value));
    detail::model_put(result, "status", value.status());
    detail::model_put(result, "attempts", value.attempts());
    detail::model_put(result, "body", output_bytes(memory, value.body()));
    auto contents = value.text(memory);
    detail::model_put(result, "text_ok", bool(contents));
    detail::model_put(result, "text", contents ? Json(memory, contents.value()) : Json(memory));
    auto json = value.json_value(memory);
    detail::model_put(result, "json_ok", bool(json));
    detail::model_put(result, "json", json ? std::move(json).value() : Json(memory));
    return result;
}

Json observe_execution(Memory memory, const Json& input) {
    auto mode = text(field(input, "mode"));
    Fixture fixture(mode != "missing");
    fixture.counts.mode = mode;
    fixture.counts.failure = static_cast<HttpFailure>(
        detail::model_integer<unsigned>(field(input, "failure"), "failure"));
    auto lookup = fixture.user_context->http_requests();
    Json::Array outcomes(memory);
    if (!lookup) {
        outcomes.emplace_back(as_str(lookup.error()));
    } else if (mode == "cancelled_waiter") {
        auto& waiter = fixture.token->cancelled(fixture.user_context->memory_resource());
        check(!waiter.poll(), "New cancellation waiter is Pending");
        outcomes.emplace_back("pending");
        fixture.token->cancel();
        check(waiter.poll(), "Cancelled waiter is ready");
        outcomes.emplace_back("ok");
    } else {
        auto request = fixture.call();
        if (mode == "pre_cancelled") {
            fixture.token->cancel();
        }
        auto& first = lookup.value().get().execute_cancellable(
            *fixture.user_context, request, *fixture.token);
        auto poll = [&](HttpRequestOperation& operation) {
            if (auto* result = operation.poll()) {
                outcomes.emplace_back(*result ? "ok" : as_str(result->error()));
            } else {
                outcomes.emplace_back("pending");
            }
        };
        if (mode == "drop_unpolled") {
            first.cancel();
            outcomes.emplace_back("dropped");
        } else {
            poll(first);
            if (mode == "shared_pending_cancel") {
                auto& second = lookup.value().get().execute_cancellable(
                    *fixture.user_context, request, *fixture.token);
                poll(second);
                fixture.token->cancel();
                poll(first);
                poll(second);
                second.cancel();
            } else if (mode == "pending_cancel") {
                fixture.token->cancel();
                poll(first);
            } else if (mode == "pending_drop") {
                outcomes.emplace_back("dropped");
            }
            first.cancel();
        }
    }
    auto result = detail::model_json(memory);
    detail::model_put(result, "lookup", bool(lookup));
    detail::model_put(result, "outcomes", Json(memory, outcomes));
    detail::model_put(result, "calls", fixture.counts.calls);
    detail::model_put(result, "polls", fixture.counts.polls);
    detail::model_put(result, "closed", fixture.counts.closes);
    detail::model_put(result, "context_ok", fixture.counts.context_ok);
    detail::model_put(result, "token_cancelled", fixture.token->is_cancelled());
    return result;
}

Json observe(Memory memory, const Json& input) {
    auto kind = text(field(input, "kind"));
    if (kind == "call") {
        return observe_call(memory, input);
    }
    if (kind == "response") {
        return observe_response(memory, input);
    }
    if (kind == "execute") {
        return observe_execution(memory, input);
    }
    check(kind == "control", "Unknown HTTP observation kind");
    auto result = detail::model_json(memory);
    detail::model_put(result, "control", http::contains_control(text(field(input, "text"))));
    return result;
}
}

int main(int argc, char** argv) {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        if (argc == 1) {
            GlobalContext global;
            std::string line;
            std::getline(std::cin, line);
            auto input = Json::parse(global.memory_resource(), line);
            check(bool(input), "A complete HTTP input is required");
            auto result = observe(global.memory_resource(), *input);
            std::cout << "TEAQL_PROBE_RESULT " << result.dump(global.memory_resource()) << '\n';
            return 0;
        }
        check(argc == 2, "An HTTP contract selector is required");
        std::string_view mode(argv[1]);
        if (mode == "cancellation") {
            cancellation_contract();
        } else if (mode == "lifetime") {
            lifetime_contract();
        } else if (mode == "context") {
            context_contract();
        } else if (mode == "values") {
            values_contract();
        } else {
            throw std::invalid_argument("Unknown HTTP contract selector");
        }
        std::cout << "HTTP capability contract passed: " << mode << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
