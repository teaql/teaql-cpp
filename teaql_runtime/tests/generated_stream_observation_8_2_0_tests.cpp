#include <teaql/runtime/generated_stream_observation.hpp>
#include <teaql/runtime/generated_observation.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/entity_query.hpp>
#include "../../examples/generated/include/cpp_examples.hpp"
#include "../../tests/support/move_only_error_fixture.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
namespace fs = std::filesystem;

namespace {
using teaql::detail::resource_arena;

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

struct Events {
    Memory memory;
    Vector<String> starts, parents, errors;
    Vector<std::int64_t> counts;
    Vector<unsigned> sdk_ids;
    std::string_view active;
    unsigned closes = 0, polls = 0, child_closes = 0, callback_fault = 0;
    bool closing_rejected_work = false, require_source_close = true, statement_probe = false;
    sqlite3* sqlite = nullptr;

    explicit Events(Memory memory)
        : memory(memory), starts(memory), parents(memory), errors(memory), counts(memory),
          sdk_ids(memory) {}
};

struct Scope final : RuntimeTelemetryScope {
    using allocator_type = Allocator;
    Events& events;
    String name;
    unsigned initial_closes;

    Scope(std::allocator_arg_t,
          Allocator allocator,
          Events& events,
          const RuntimeOperation& operation)
        : events(events), name(operation.name, allocator.resource()),
          initial_closes(events.closes) {}

    void with_context(FunctionRef<void()> callback) const override {
        if (events.callback_fault == 1) {
            return;
        }
        if (events.callback_fault == 3) {
            throw std::runtime_error("fixture callback before execution");
        }

        struct Restore {
            std::string_view& current;
            std::string_view previous;

            ~Restore() {
                current = previous;
            }
        } restore{events.active, events.active};

        events.active = name;
        callback();
        if (events.callback_fault == 2) {
            callback();
        }
        if (events.callback_fault == 4) {
            throw std::runtime_error("fixture callback after execution");
        }
    }

    void complete(std::string_view error, const RuntimeAttributes& attributes) {
        if (name.ends_with(".stream")) {
            check(!events.require_source_close || events.closes > initial_closes,
                  "The source closes before the logical stream finishes");
            if (events.sqlite) {
                for (auto* statement = sqlite3_next_stmt(events.sqlite, nullptr); statement;
                     statement = sqlite3_next_stmt(events.sqlite, statement)) {
                    check(!sqlite3_stmt_busy(statement),
                          "SQLite statements are idle before the logical stream finishes");
                }
            }
            events.errors.emplace_back(error);
            auto found = attributes.find("teaql.result.cardinality");
            check(found != attributes.end(), "Every stream outcome carries its delivered count");
            events.counts.push_back(std::get<std::int64_t>(found->second.data));
        }
        if (events.callback_fault == 5) {
            throw std::runtime_error("fixture terminal callback");
        }
    }

    void success(const RuntimeAttributes& attributes) override {
        complete("", attributes);
    }

    void failure(std::string_view error) override {
        events.errors.emplace_back(error);
    }

    void failure_with_attributes(std::string_view error,
                                 const RuntimeAttributes& attributes) override {
        complete(error, attributes);
    }
};

struct Sdk final : RuntimeTelemetry {
    Events& events;

    unsigned id;

    explicit Sdk(Events& events, unsigned id) : events(events), id(id) {}

    Memory memory_resource() const noexcept override {
        return events.memory;
    }

    bool records_sql_diagnostics() const override {
        return true;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& operation) const override {
        events.starts.emplace_back(operation.name);
        events.sdk_ids.push_back(id);
        events.parents.emplace_back(events.active);
        return detail::async_arena(memory).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<Scope>, events, operation);
    }
};

struct Fixture {
    GlobalContext global;
    Events events{global.memory_resource()};
    fs::path directory;
    std::unique_ptr<UserContext> user_context;
    std::uintmax_t initial_bytes;

    Fixture(const fs::path& directory, bool sdk = true, ContextLimits limits = {})
        : global(std::pmr::new_delete_resource(), 4096, limits), directory(directory) {
        fs::create_directories(directory);
        auto memory = global.memory_resource();
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
        options.working_directory.emplace(directory.native(), memory);
        options.log_format.emplace("json", memory);
        options.environment.emplace(memory);
        options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory),
                                     String("runtime.log", memory));
        auto& logger = global.make_resource<RuntimeLogger>(options);
        user_context = global.make_user_context(logger);
        if (sdk) {
            install_sdk();
        }
        initial_bytes = fs::file_size(directory / "runtime.log");
    }

    void install_sdk(unsigned id = 1) {
        auto& sdk = global.make_resource<Sdk>(events, id);
        user_context->set_runtime_telemetry(global, sdk);
    }

    Vector<Json> records() {
        Vector<Json> result(global.memory_resource());
        std::ifstream input(directory / "runtime.log");
        input.seekg(static_cast<std::streamoff>(initial_bytes));
        std::string line;
        while (std::getline(input, line)) {
            auto value = Json::parse(global.memory_resource(), line);
            check(bool(value), "Every local record is complete JSON");
            result.emplace_back(std::move(*value));
        }
        check(input.eof(), "Local records are readable");
        return result;
    }
};

using Item = Result<unsigned, String>;
using Stream = AsyncStream<Item>;

struct LateChild {
    using allocator_type = Allocator;
    Memory memory;
    Events& events;
    std::uint64_t owner;

    LateChild(std::allocator_arg_t, Allocator allocator, Events& events, std::uint64_t owner)
        : memory(allocator.resource()), events(events), owner(owner) {}

    std::optional<unsigned> poll(WakeSignal&) {
        return {};
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {
        std::terminate();
    }

    void cancel_and_wait(WakeSignal& wake) noexcept {
        if (wake.poll_context().identity<detail::GeneratedExecutionOwner>() != owner) {
            std::terminate();
        }
        ++events.child_closes;
    }
};

struct Producer {
    using allocator_type = Allocator;
    Memory memory;
    Events& events;
    std::uint64_t owner;
    const SqlStatementTelemetry* factory = nullptr;
    unsigned rows, index = 0, pending, quota_at;
    bool error, panic, carried, spawn, stopped = false, polled = false;
    AsyncOperation<unsigned>* child = nullptr;

    Producer(std::allocator_arg_t,
             Allocator allocator,
             const UserContext& user_context,
             Events& events,
             unsigned rows,
             unsigned pending,
             bool error,
             bool panic,
             bool carried,
             bool spawn,
             unsigned quota_at)
        : memory(allocator.resource()), events(events), owner(user_context.scope_identity()),
          rows(rows), pending(pending), quota_at(quota_at), error(error), panic(panic),
          carried(carried), spawn(spawn) {}

    void verify(WakeSignal& wake) {
        if (carried) {
            check(wake.poll_context().identity<detail::GeneratedExecutionOwner>() == owner,
                  "Every poll and close carries the original Context identity");
            auto* current = wake.poll_context().find<SqlStatementTelemetry>(memory, true);
            if (!factory) {
                factory = current;
            }
            check(current && current == factory,
                  "Every poll and close carries the captured statement factory");
            if (events.callback_fault != 1 && events.callback_fault != 3) {
                check(events.active.ends_with(".stream"),
                      "Source execution and cleanup run inside the logical SDK root");
            }
        }
    }

    std::optional<std::optional<Item>> poll_next(WakeSignal& wake) {
        polled = true;
        ++events.polls;
        verify(wake);
        if (events.statement_probe) {
            auto* statement =
                start_sql_statement(wake, memory, "fixture", DataServiceOperation::Query);
            check(statement, "The captured factory starts a physical statement");
            finish_sql_statement(statement, SqlExecutionOutcome::Success);
        }
        if (pending) {
            --pending;
            if (spawn && !child) {
                child = &make_operation<unsigned, LateChild>(memory, events, owner);
            }
            wake.notify();
            return {};
        }
        if (index != rows) {
            if (quota_at && index + 1 == quota_at) {
                auto& arena = resource_arena(memory);
                while (arena.stats().issued_objects + 1 < arena.limits().max_objects) {
                    arena.make<unsigned>();
                }
            }
            return std::optional<Item>(Item::ok(memory, ++index));
        }
        if (panic) {
            throw 73;
        }
        if (std::exchange(error, false)) {
            return std::optional<Item>(Item::err(memory, String("PRIVATE-STREAM-ERROR", memory)));
        }
        return std::optional<Item>{};
    }

    void stop(WakeSignal* wake) noexcept {
        if (std::exchange(stopped, true)) {
            return;
        }
        if (wake && carried && polled) {
            try {
                verify(*wake);
                if (resource_arena(memory).closing()) {
                    try {
                        (void)make_operation<unsigned, LateChild>(memory, events, owner);
                    } catch (const std::logic_error&) {
                        events.closing_rejected_work = true;
                    }
                }
            } catch (...) {
                std::terminate();
            }
        }
        if (child) {
            if (!wake) {
                std::terminate();
            }
            child->cancel_in_context(*wake);
        }
        ++events.closes;
    }

    void finish_and_wait() noexcept {
        stop(nullptr);
    }

    void finish_and_wait(WakeSignal& wake) noexcept {
        stop(&wake);
    }

    void cancel_and_wait() noexcept {
        stop(nullptr);
    }

    void cancel_and_wait(WakeSignal& wake) noexcept {
        stop(&wake);
    }
};

Stream& source(Fixture& fixture,
               unsigned rows = 2,
               unsigned pending = 0,
               bool error = false,
               bool panic = false,
               bool carried = true,
               bool spawn = false,
               unsigned quota_at = 0) {
    return make_stream<Item, Producer>(fixture.user_context->memory_resource(),
                                       *fixture.user_context,
                                       fixture.events,
                                       rows,
                                       pending,
                                       error,
                                       panic,
                                       carried,
                                       spawn,
                                       quota_at);
}

unsigned next(Stream& stream) {
    auto result = stream.poll_next();
    check(result.kind == StreamPoll<Item>::Kind::Item && bool(*result.item),
          "A successful item is published");
    return result.item->value();
}

void restored(Fixture& fixture, Stream& stream) {
    check(fixture.events.active.empty(), "SDK activation is restored outside each poll");
    check(!stream.wake_signal().poll_context().identity<detail::GeneratedExecutionOwner>(),
          "Context ownership is restored outside each poll");
    check(!stream.wake_signal().poll_context().find<SqlStatementTelemetry>(
              fixture.user_context->memory_resource()),
          "The statement factory is restored outside each poll");
}

void outcome(Fixture& fixture, std::string_view error, std::int64_t count) {
    check(fixture.events.errors.size() == 1 && fixture.events.errors[0] == error &&
              fixture.events.counts.size() == 1 && fixture.events.counts[0] == count,
          "The stream finishes once with a private-safe outcome and delivered count");
}

using RequestOutput = Result<unsigned, DataServiceError<String>>;

struct Request {
    using allocator_type = Allocator;
    Memory memory;

    Request(std::allocator_arg_t, Allocator allocator) : memory(allocator.resource()) {}

    std::optional<RequestOutput> poll(WakeSignal&) {
        return RequestOutput::ok(memory, 9);
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

struct OwnershipProducer : Producer {
    using allocator_type = Allocator;
    const UserContext& user_context;
    const UserContext& peer_user_context;
    bool invoked = false;

    OwnershipProducer(std::allocator_arg_t,
                      Allocator allocator,
                      const UserContext& user_context,
                      const UserContext& peer_user_context,
                      Events& events)
        : Producer(std::allocator_arg,
                   allocator,
                   user_context,
                   events,
                   1,
                   0,
                   false,
                   false,
                   true,
                   false,
                   0),
          user_context(user_context), peer_user_context(peer_user_context) {}

    void request(const UserContext& context, WakeSignal& wake, bool owned) {
        auto& body = make_operation<RequestOutput, Request>(context.memory_resource());
        auto& observed = context.observe_data_service_request_in_context(wake, "Nested", body);
        check((&body == &observed) == owned,
              "Request suppression belongs to exactly the owner Context");
        WakeSignal::Forward forwarding;
        forwarding.attach(observed.wake_signal(), wake);
        check(observed.poll() && bool(*observed.poll()), "A nested request retains its value");
    }

    std::optional<std::optional<Item>> poll_next(WakeSignal& wake) {
        if (!std::exchange(invoked, true)) {
            request(user_context, wake, true);
            request(peer_user_context, wake, false);
            auto& inner_source = make_stream<Item, Producer>(
                memory, user_context, events, 1, 0, false, false, true, false, 0);
            auto& inner = user_context.observe_generated_stream("Inner", inner_source);
            WakeSignal::Forward forwarding;
            forwarding.attach(inner.wake_signal(), wake);
            next(inner);
            inner.cancel_in_context(wake);
            check(events.active == "Owner.stream", "Nested cleanup restores the outer SDK root");
        }
        return Producer::poll_next(wake);
    }
};

using MoveItem = Result<unsigned, MoveOnlyError>;

struct MoveSource {
    using allocator_type = Allocator;
    Memory memory;
    Events& events;
    unsigned& destroyed;

    MoveSource(std::allocator_arg_t, Allocator allocator, Events& events, unsigned& destroyed)
        : memory(allocator.resource()), events(events), destroyed(destroyed) {}

    std::optional<std::optional<MoveItem>> poll_next(WakeSignal&) {
        return std::optional<MoveItem>(
            MoveItem::err(memory,
                          std::make_obj_using_allocator<MoveOnlyError>(
                              Allocator(memory), "PRIVATE-MOVE-STREAM", destroyed)));
    }

    void finish_and_wait() noexcept {
        ++events.closes;
    }

    void cancel_and_wait() noexcept {
        ++events.closes;
    }
};

void lifecycle(const fs::path& directory) {
    {
        Fixture fixture(directory / "unpolled");
        auto& stream = fixture.user_context->observe_generated_stream("Unpolled", source(fixture));
        stream.cancel();
        check(fixture.events.starts.empty() && fixture.events.closes == 1,
              "An unpolled stream releases its source without an invented root");
    }
    for (unsigned rows : {0u, 2u}) {
        Fixture fixture(directory / std::to_string(rows));
        auto& stream =
            fixture.user_context->observe_generated_stream("Rows", source(fixture, rows));
        for (unsigned i = 1; i <= rows; ++i) {
            check(next(stream) == i, "Entity order is preserved");
            restored(fixture, stream);
        }
        check(stream.poll_next().kind == StreamPoll<Item>::Kind::End, "Exhaustion returns EOF");
        check(stream.poll_next().kind == StreamPoll<Item>::Kind::End, "EOF remains stable");
        outcome(fixture, "", rows);
        restored(fixture, stream);
    }
    {
        Fixture fixture(directory / "error");
        auto& stream =
            fixture.user_context->observe_generated_stream("Failure", source(fixture, 1, 0, true));
        next(stream);
        auto item = stream.poll_next();
        check(item.kind == StreamPoll<Item>::Kind::Item && !*item.item &&
                  item.item->error() == "PRIVATE-STREAM-ERROR",
              "The original typed error is returned once without export");
        check(stream.poll_next().kind == StreamPoll<Item>::Kind::End,
              "An error is followed by EOF");
        outcome(fixture, "stream_query_error", 1);
    }
    {
        Fixture fixture(directory / "panic");
        auto& stream = fixture.user_context->observe_generated_stream(
            "Panic", source(fixture, 0, 0, false, true));
        bool original = false;
        try {
            stream.poll_next();
        } catch (int value) {
            original = value == 73;
        }
        check(original, "A source exception retains its original type and value");
        outcome(fixture, "stream_query_error", 0);
        restored(fixture, stream);
    }
    unsigned destroyed = 0;
    {
        Fixture fixture(directory / "move_only");
        auto& body = make_stream<MoveItem, MoveSource>(
            fixture.user_context->memory_resource(), fixture.events, destroyed);
        auto& stream = fixture.user_context->observe_generated_stream("Move", body);
        auto result = stream.poll_next();
        check(result.item && !*result.item && result.item->error().message == "PRIVATE-MOVE-STREAM",
              "Move-only errors survive the generated stream boundary");
        outcome(fixture, "stream_query_error", 0);
    }
    check(destroyed == 1, "The move-only error is destroyed exactly once at Context close");
}

void cancellation(const fs::path& directory) {
    for (bool pending : {false, true}) {
        Fixture fixture(directory / (pending ? "pending" : "partial"));
        auto& stream = fixture.user_context->observe_generated_stream(
            "Cancel", source(fixture, 3, pending ? 1 : 0));
        if (pending) {
            check(stream.poll_next().kind == StreamPoll<Item>::Kind::Pending,
                  "Pending does not count an entity");
        } else {
            next(stream);
        }
        stream.cancel();
        stream.cancel();
        outcome(fixture, "stream_cancelled", pending ? 0 : 1);
        restored(fixture, stream);
    }
    Fixture fixture(directory / "overlap");
    auto& a = fixture.user_context->observe_generated_stream("A", source(fixture, 2, 1));
    auto& b = fixture.user_context->observe_generated_stream("B", source(fixture, 2, 1));
    a.poll_next();
    b.poll_next();
    next(a);
    b.cancel();
    a.cancel();
    check(fixture.events.starts.size() == 2 && fixture.events.parents[0].empty() &&
              fixture.events.parents[1].empty() && fixture.events.counts.size() == 2 &&
              fixture.events.counts[0] == 0 && fixture.events.counts[1] == 1,
          "Overlapping streams retain independent roots and counts");
    restored(fixture, a);

    Fixture unwind(directory / "unwind");
    auto& stream = unwind.user_context->observe_generated_stream("Unwind", source(unwind));
    next(stream);
    bool original = false;
    try {
        struct Cancel {
            Stream& stream;

            ~Cancel() {
                stream.cancel();
            }
        } cancel{stream};

        throw 81;
    } catch (int value) {
        original = value == 81;
    }
    check(original, "Explicit cancellation while unwinding preserves the consumer exception");
    outcome(unwind, "stream_query_error", 1);
}

void publication(const fs::path& directory) {
    ContextLimits limits;
    limits.user.max_objects = 128;
    for (unsigned prior : {0u, 1u}) {
        Fixture fixture(directory / std::to_string(prior), true, limits);
        auto& stream = fixture.user_context->observe_generated_stream(
            "Quota", source(fixture, 2, 0, false, false, true, false, prior + 1));
        if (prior) {
            next(stream);
        }
        bool rejected = false;
        try {
            stream.poll_next();
        } catch (const MemoryLimitError& error) {
            rejected = error.kind() == MemoryLimitError::Kind::Objects;
        }
        check(rejected, "Exhausted object identity capacity rejects publication");
        outcome(fixture, "stream_query_error", prior);
        check(fixture.events.closes == 1, "Publication failure closes its source exactly once");
        restored(fixture, stream);
    }
}

void configuration(const fs::path& directory) {
    Fixture fixture(directory / "noop", false);
    auto& raw = source(fixture, 1, 0, false, false, false);
    check(fixture.user_context->runtime_telemetry_is_noop(), "The disabled branch is selected");
    auto before = resource_arena(raw.memory_resource()).stats().issued_objects;
    auto& stream = fixture.user_context->observe_generated_stream("Noop", raw);
    check(&stream == &raw && resource_arena(raw.memory_resource()).stats().issued_objects == before,
          "Disabled telemetry returns the exact original source without wrapper allocation");
    fixture.install_sdk();
    next(stream);
    stream.cancel();
    check(fixture.events.starts.empty(), "The disabled helper branch is retained");

    Fixture captured(directory / "captured");
    captured.events.statement_probe = true;
    auto& observed = captured.user_context->observe_generated_stream("Captured", source(captured));
    captured.install_sdk(2);
    next(observed);
    observed.cancel();
    outcome(captured, "stream_cancelled", 1);
    check(
        captured.events.sdk_ids.size() == 2 && captured.events.sdk_ids[0] == 2 &&
            captured.events.sdk_ids[1] == 1,
        "The first-poll root uses the current SDK while its captured factory retains the original SDK");

    Fixture owner(directory / "owner");
    Fixture peer(directory / "peer");
    check(owner.user_context->identity() == peer.user_context->identity() &&
              owner.user_context->scope_identity() != peer.user_context->scope_identity(),
          "The fixture uses distinct Global domains with colliding local Context IDs");
    auto& body = make_stream<Item, OwnershipProducer>(owner.user_context->memory_resource(),
                                                      *owner.user_context,
                                                      *peer.user_context,
                                                      owner.events);
    auto& owned = owner.user_context->observe_generated_stream("Owner", body);
    next(owned);
    owned.cancel();
    check(peer.events.starts.size() == 1 && peer.events.starts[0] == "Nested.request" &&
              owner.events.starts.size() == 2,
          "Cross-Context requests stay independent and nested streams retain their roots");
    restored(owner, owned);
}

void close_context(const fs::path& directory) {
    Fixture fixture(directory);
    auto& stream = fixture.user_context->observe_generated_stream(
        "Close", source(fixture, 1, 2, false, false, true, true));
    check(stream.poll_next().kind == StreamPoll<Item>::Kind::Pending,
          "A pending poll creates a later-registered child");
    fixture.user_context->close();
    outcome(fixture, "stream_cancelled", 0);
    check(fixture.events.closes == 1 && fixture.events.child_closes == 1 &&
              fixture.events.closing_rejected_work && fixture.events.active.empty(),
          "Context close carries cleanup ancestry, stops children and rejects new async work");
}

void faults(const fs::path& directory) {
    for (unsigned mode = 1; mode <= 5; ++mode) {
        Fixture fixture(directory / std::to_string(mode));
        fixture.events.callback_fault = mode;
        auto& stream = fixture.user_context->observe_generated_stream("Fault", source(fixture, 1));
        check(next(stream) == 1, "An SDK callback fault preserves the business value");
        stream.cancel();
        check(fixture.events.polls == 1 && fixture.events.closes == 1 &&
                  fixture.events.active.empty(),
              "SDK skip, duplicate and throw faults never duplicate execution or cleanup");
    }
}

void seed(UserContext& user_context, std::string_view name) {
    auto& product =
        EntityQuery<cpp_examples::Product, cpp_examples::DataServiceExecutor>(user_context)
            .comment("Create stream fixture")
            .purpose("Verify delivered entity cardinality")
            .newEntity(user_context);
    product.updateName(name);
    cpp_examples::require_value(
        AuditedSaveExt<cpp_examples::Product>::save(
            std::move(product).audit_as("Seed stream fixture"), user_context)
            .wait());
}

void facade(const fs::path& directory) {
    Fixture fixture(directory / "sqlite", false);
    auto& user_context = *fixture.user_context;
    cpp_examples::setup(user_context);
    for (auto name : {"one", "two", "three"}) {
        seed(user_context, name);
    }
    fixture.events.require_source_close = false;
    fixture.events.sqlite = user_context.require_resource<SqliteMutationExecutor>()
                                .value()
                                .get()
                                .connection()
                                .native_handle();
    fixture.install_sdk();
    auto Q = user_context.queries<cpp_examples::query_factory>();
    auto query = Q.productsMinimal()
                     .stream(3)
                     .comment("Stream products")
                     .purpose("Count delivered entities, not provider buffering");
    auto& opening = query.executeForStream(user_context);
    auto& handle = cpp_examples::require_value(opening.wait());
    check(fixture.events.starts.empty(), "Producing the handle does not start its logical root");
    auto& stream = handle.get();
    auto* item = stream.wait_next();
    check(item && bool(*item), "A generated SQLite stream yields data");
    stream.cancel();
    check(fixture.events.counts.size() == 1 && fixture.events.counts[0] == 1,
          "Only the entities requested by the consumer count as delivered");
    for (const auto& name : fixture.events.starts) {
        check(!name.ends_with(".request"), "The generated stream owns lower-level requests");
    }
    check(bool(query.executeForList(user_context).wait()),
          "SQLite resources are reusable immediately after cancellation");
    auto grouped = Q.productsMinimal()
                       .groupBy("name")
                       .comment("Reject grouped stream")
                       .purpose("Verify entity stream shape admission");
    auto starts = fixture.events.starts.size();
    check(!grouped.executeForStream(user_context).wait() && fixture.events.starts.size() == starts,
          "Grouped entity streams fail before SDK or provider work");
    auto aggregate = Q.productsMinimal()
                         .countIdAs("total")
                         .comment("Reject aggregate stream")
                         .purpose("Require entity rows at the generated stream boundary");
    check(!aggregate.executeForStream(user_context).wait() &&
              fixture.events.starts.size() == starts,
          "Aggregate entity streams fail before SDK or provider work");

    Fixture closing(directory / "sqlite_close", false);
    {
        auto& next_user_context = *closing.user_context;
        cpp_examples::setup(next_user_context);
        seed(next_user_context, "close");
        closing.events.require_source_close = false;
        closing.events.sqlite = next_user_context.require_resource<SqliteMutationExecutor>()
                                    .value()
                                    .get()
                                    .connection()
                                    .native_handle();
        closing.install_sdk();
        auto next_Q = next_user_context.queries<cpp_examples::query_factory>();
        auto request = next_Q.productsMinimal()
                           .stream(2)
                           .comment("Close SQLite stream")
                           .purpose("Release native resources before Context reclamation");
        auto& handle =
            cpp_examples::require_value(request.executeForStream(next_user_context).wait());
        auto* value = handle.get().wait_next();
        check(value && bool(*value), "A Context-owned SQLite stream has a delivered entity");
    }
    closing.user_context->close();
    outcome(closing, "stream_cancelled", 1);

    Fixture missing(directory / "missing");
    missing.events.require_source_close = false;
    auto missing_Q = missing.user_context->queries<cpp_examples::query_factory>();
    auto request = missing_Q.productsMinimal()
                       .comment("Missing repository")
                       .purpose("Preserve deferred repository errors");
    auto& missing_handle =
        cpp_examples::require_value(request.executeForStream(*missing.user_context).wait());
    auto& missing_stream = missing_handle.get();
    auto* failed = missing_stream.wait_next();
    check(failed && !*failed && !missing_stream.wait_next(),
          "A missing repository yields one original error then EOF");
    outcome(missing, "stream_query_error", 0);

    Fixture local(directory / "local_missing", false);
    auto local_Q = local.user_context->queries<cpp_examples::query_factory>();
    auto local_request = local_Q.productsMinimal()
                             .comment("Missing local repository")
                             .purpose("Use the generated RuntimeError classification boundary");
    check(!local_request.executeForList(*local.user_context).wait(),
          "An unconfigured local query preserves its failure");
    auto records = local.records();
    check(records.size() == 1, "A generated local failure writes one result record");
    const auto& object = std::get<Json::Object>(records[0].data);
    auto error = object.find("error_code");
    check(error != object.end() && std::get<String>(error->second.data) == "internal",
          "The generated facade uses RuntimeError rather than its C++ SQL carrier type name");
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 3, "Select a generated-stream contract and owned output directory");
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        std::string_view mode(argv[1]);
        fs::path directory(argv[2]);
        if (mode == "lifecycle") {
            lifecycle(directory);
        } else if (mode == "cancellation") {
            cancellation(directory);
        } else if (mode == "publication") {
            publication(directory);
        } else if (mode == "configuration") {
            configuration(directory);
        } else if (mode == "close") {
            close_context(directory);
        } else if (mode == "faults") {
            faults(directory);
        } else if (mode == "facade") {
            facade(directory);
        } else {
            throw std::invalid_argument("Unknown generated-stream contract");
        }
        std::pmr::set_default_resource(previous);
        std::cout << "Generated stream observation passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
