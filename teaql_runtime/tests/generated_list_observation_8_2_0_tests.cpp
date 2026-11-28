#include <teaql/runtime/generated_observation.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/entity_query.hpp>
#include "../../examples/generated/include/cpp_examples.hpp"
#include "../../tests/support/move_only_error_fixture.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace teaql;
namespace fs = std::filesystem;

namespace {
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

struct Events {
    Memory memory;
    Vector<String> starts, parents, errors;
    Vector<std::int64_t> counts;
    std::string_view active;
    unsigned stops = 0, drops = 0, polls = 0;
    bool require_stop = true;

    explicit Events(Memory memory)
        : memory(memory), starts(memory), parents(memory), errors(memory), counts(memory) {}
};

struct Scope final : RuntimeTelemetryScope {
    using allocator_type = Allocator;
    Events& events;
    String name;
    unsigned initial_stops;

    Scope(std::allocator_arg_t,
          Allocator allocator,
          Events& events,
          const RuntimeOperation& operation)
        : events(events), name(operation.name, allocator.resource()), initial_stops(events.stops) {}

    ~Scope() override {
        if (events.require_stop && name.ends_with(".list") && events.stops <= initial_stops) {
            std::terminate();
        }
        ++events.drops;
    }

    void with_context(FunctionRef<void()> callback) const override {
        struct Restore {
            std::string_view& current;
            std::string_view previous;

            ~Restore() {
                current = previous;
            }
        } restore{events.active, events.active};

        events.active = name;
        callback();
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        return std::make_obj_using_allocator<SqlExecutionCorrelation>(
            Allocator(memory), "generated-trace", std::string_view(name));
    }

    void success(const RuntimeAttributes& attributes) override {
        auto found = attributes.find("teaql.result.cardinality");
        if (found != attributes.end()) {
            events.counts.push_back(std::get<std::int64_t>(found->second.data));
        }
    }

    void failure(std::string_view error) override {
        events.errors.emplace_back(error);
    }
};

struct Sdk final : RuntimeTelemetry {
    Events& events;

    explicit Sdk(Events& events) : events(events) {}

    Memory memory_resource() const noexcept override {
        return events.memory;
    }

    bool records_sql_diagnostics() const override {
        return true;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& operation) const override {
        events.starts.emplace_back(operation.name);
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

    Fixture(const fs::path& directory, bool sdk) : directory(directory) {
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

    void install_sdk() {
        auto& sdk = global.make_resource<Sdk>(events);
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

using Error = DataServiceError<String>;
using ChildOutput = Result<int, Error>;
using ListOutput = Result<SmartList<std::uint64_t>, Error>;

struct Child {
    using allocator_type = Allocator;
    Memory memory;

    Child(std::allocator_arg_t, Allocator allocator) : memory(allocator.resource()) {}

    std::optional<ChildOutput> poll(WakeSignal&) {
        return ChildOutput::ok(memory, 42);
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

struct Work {
    using allocator_type = Allocator;
    Memory memory;
    const UserContext& user_context;
    Events& events;
    std::optional<ContextBinding> other;
    AsyncOperation<ChildOutput>* prebuilt = nullptr;
    bool pause, fail, panic, nested, stopped = false;
    unsigned phase = 0;

    Work(std::allocator_arg_t,
         Allocator allocator,
         const UserContext& user_context,
         Events& events,
         UserContext* other,
         AsyncOperation<ChildOutput>* prebuilt,
         bool pause,
         bool fail,
         bool panic,
         bool nested = false)
        : memory(allocator.resource()), user_context(user_context), events(events),
          prebuilt(prebuilt), pause(pause), fail(fail), panic(panic), nested(nested) {
        if (other) {
            this->other.emplace(*other);
        }
    }

    static void poll_child(AsyncOperation<ChildOutput>& child, WakeSignal& wake) {
        WakeSignal::Forward forwarding;
        forwarding.attach(child.wake_signal(), wake);
        const auto* result = child.poll();
        check(result && bool(*result), "The nested request returns its original value");
    }

    void invoke(const UserContext& context, WakeSignal& wake, std::string_view name, bool owned) {
        auto& child = make_operation<ChildOutput, Child>(context.memory_resource());
        auto& observed = context.observe_data_service_request_in_context(wake, name, child);
        check((&observed == &child) == owned,
              "Suppression belongs to exactly one Context identity");
        poll_child(observed, wake);
    }

    std::optional<ListOutput> poll(WakeSignal& wake) {
        ++events.polls;
        check(detail::generated_execution_owned(user_context, wake),
              "A list owns every business poll");
        invoke(user_context, wake, "OwnedCount", true);
        if (auto* scope =
                start_sql_statement(wake, memory, "fixture", DataServiceOperation::Query)) {
            finish_sql_statement(scope, SqlExecutionOutcome::Success);
        }
        if (!phase++) {
            if (other) {
                invoke(other->get(), wake, "Independent", false);
            }
            if (prebuilt) {
                poll_child(*prebuilt, wake);
            }
            if (nested) {
                auto& body = make_operation<ListOutput, Work>(
                    memory, user_context, events, nullptr, nullptr, false, false, false);
                auto& inner = user_context.observe_generated_list("Inner", body);
                WakeSignal::Forward forwarding;
                forwarding.attach(inner.wake_signal(), wake);
                check(inner.poll() != nullptr, "A nested generated list completes independently");
                check(events.active == "Outer.list" &&
                          detail::generated_execution_owned(user_context, wake),
                      "Nested completion restores the outer SDK and ownership");
            }
            if (pause) {
                wake.notify();
                return {};
            }
        }
        if (panic) {
            throw 71;
        }
        if (fail) {
            return ListOutput::err(memory,
                                   Error::executor(memory, String("PRIVATE-LIST-ERROR", memory)));
        }
        SmartList<std::uint64_t> rows(std::allocator_arg, Allocator(memory));
        rows.data.push_back(1);
        rows.data.push_back(2);
        rows.total_count = 1000;
        return ListOutput::ok(memory, std::move(rows));
    }

    void stop() noexcept {
        if (!std::exchange(stopped, true)) {
            ++events.stops;
        }
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }
};

auto& work(Fixture& fixture,
           UserContext* other = nullptr,
           AsyncOperation<ChildOutput>* prebuilt = nullptr,
           bool pause = true,
           bool fail = false,
           bool panic = false,
           bool nested = false) {
    return make_operation<ListOutput, Work>(fixture.user_context->memory_resource(),
                                            *fixture.user_context,
                                            fixture.events,
                                            other,
                                            prebuilt,
                                            pause,
                                            fail,
                                            panic,
                                            nested);
}

unsigned named(const Events& events, std::string_view name) {
    return std::count(events.starts.begin(), events.starts.end(), name);
}

void idle(Fixture& fixture, AsyncOperation<ListOutput>& list) {
    check(fixture.events.active.empty() &&
              !list.wake_signal().poll_context().identity<detail::GeneratedExecutionOwner>(),
          "Ownership and SDK activation never survive a yield");
}

void ownership(const fs::path& directory) {
    Fixture fixture(directory / "owner", true);
    Fixture other(directory / "other", true);
    check(fixture.user_context->identity() == other.user_context->identity() &&
              fixture.user_context->scope_identity() != other.user_context->scope_identity(),
          "Distinct Globals may reuse local user numbers without sharing identity");
    auto memory = fixture.user_context->memory_resource();
    auto& child = make_operation<ChildOutput, Child>(memory);
    auto& prebuilt = fixture.user_context->observe_data_service_request("Prebuilt", child);
    auto& list = fixture.user_context->observe_generated_list(
        "Probe", work(fixture, other.user_context.get(), &prebuilt));
    check(fixture.events.starts.empty(), "An unpolled list starts no SDK metadata");
    check(!list.poll(), "The first poll preserves suspension");
    idle(fixture, list);
    check(list.poll() && list.poll()->value().len() == 2, "List rows survive resumption");
    idle(fixture, list);
    check(named(fixture.events, "Probe.list") == 1 &&
              named(fixture.events, "OwnedCount.request") == 0 &&
              named(fixture.events, "Prebuilt.request") == 1 &&
              named(other.events, "Independent.request") == 1,
          "Only source-owned nested query requests are suppressed");
    check(fixture.events.counts.size() == 1 && fixture.events.counts[0] == 2,
          "The logical root records list cardinality once");
    auto& after_raw = make_operation<ChildOutput, Child>(memory);
    auto& after = fixture.user_context->observe_data_service_request("After", after_raw);
    check(bool(after.wait()) && named(fixture.events, "After.request") == 1,
          "A later independent query starts its own request");
    auto& first = fixture.user_context->observe_generated_list("First", work(fixture));
    auto& second = fixture.user_context->observe_generated_list(
        "Second", work(fixture, nullptr, nullptr, true, true));
    check(!first.poll() && !second.poll(), "Independent lists may overlap while pending");
    idle(fixture, first);
    check(bool(first.wait()) && second.wait().error().kind() == Error::Kind::Executor,
          "Overlapping failure preserves the typed executor error");
    check(fixture.events.errors.size() == 1 && fixture.events.errors[0] == "query_error",
          "A list SDK failure never exports the business error payload");
    auto& nested = fixture.user_context->observe_generated_list(
        "Outer", work(fixture, nullptr, nullptr, false, false, false, true));
    check(bool(nested.wait()) && named(fixture.events, "Inner.list") == 1 &&
              named(fixture.events, "Outer.list") == 1,
          "Nested generated lists retain their separate business roots");
    auto& foreign = make_operation<ChildOutput, Child>(other.user_context->memory_resource());
    bool rejected = false;
    {
        WakeSignal wake;
        detail::GeneratedExecutionActivation active(
            wake, fixture.user_context->scope_identity(), nullptr);
        try {
            (void)fixture.user_context->observe_data_service_request_in_context(
                wake, "Foreign", foreign);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
    }
    check(rejected && foreign.status() == AsyncStatus::Pending,
          "Suppression cannot bypass the execution Context ownership check");
}

struct MoveOnlyWork {
    using allocator_type = Allocator;
    using Output = Result<SmartList<std::uint64_t>, MoveOnlyError>;
    Output output;
    Events& events;
    bool stopped = false;

    MoveOnlyWork(std::allocator_arg_t, Allocator allocator, Events& events, unsigned& destroyed)
        : output(Output::err(allocator.resource(),
                             std::make_obj_using_allocator<MoveOnlyError>(
                                 allocator, "PRIVATE-MOVE-ONLY-LIST", destroyed))),
          events(events) {}

    std::optional<Output> poll(WakeSignal&) {
        return std::move(output);
    }

    void finish_and_wait() noexcept {
        if (!std::exchange(stopped, true)) {
            ++events.stops;
        }
    }

    void cancel_and_wait() noexcept {
        finish_and_wait();
    }
};

void lifecycle(const fs::path& directory) {
    Fixture fixture(directory, true);
    auto& unpolled = fixture.user_context->observe_generated_list("Never", work(fixture));
    unpolled.cancel();
    check(fixture.events.starts.empty() && fixture.events.stops == 1,
          "Unpolled cancellation releases work without inventing a root");
    auto& pending = fixture.user_context->observe_generated_list("Pending", work(fixture));
    check(!pending.poll(), "Cancellation fixture is pending");
    pending.cancel();
    idle(fixture, pending);
    check(fixture.events.counts.empty() && fixture.events.errors.empty(),
          "Dropping a list future does not invent a returned result");
    auto& panic = fixture.user_context->observe_generated_list(
        "Panic", work(fixture, nullptr, nullptr, false, false, true));
    bool preserved = false;
    try {
        (void)panic.poll();
    } catch (int value) {
        preserved = value == 71;
    }
    idle(fixture, panic);
    check(preserved && fixture.events.errors.empty(),
          "Business panic is preserved after child cleanup");
    auto& closing = fixture.user_context->observe_generated_list("Closing", work(fixture));
    check(!closing.poll(), "Context closure fixture is pending");
    fixture.user_context.reset();
    check(fixture.events.active.empty() && fixture.events.stops == 4,
          "Context close stops every owned business frame before reclamation");
    unsigned destroyed = 0;
    Fixture move_only(directory / "move_only", true);
    auto& body = make_operation<MoveOnlyWork::Output, MoveOnlyWork>(
        move_only.user_context->memory_resource(), move_only.events, destroyed);
    auto& moved = move_only.user_context->observe_generated_list("MoveOnly", body);
    check(moved.wait().error().message == "PRIVATE-MOVE-ONLY-LIST" && destroyed == 0,
          "List observation preserves move-only error identity without copying");
    move_only.user_context.reset();
    check(destroyed == 1, "A move-only error is destroyed exactly once in its owning Context");
}

const Json& field(const Json& value, std::string_view name) {
    return std::get<Json::Object>(value.data).at(String(name, value.memory_resource()));
}

void configuration(const fs::path& directory) {
    check(runtime_error_category("PermissionTimeoutError") == "timeout" &&
              runtime_error_category("SqlDeadlineError") == "timeout" &&
              runtime_error_category("CancelledTimeoutError") == "cancelled",
          "Overlapping category names follow the locked 8.2.0 precedence");
    for (bool failure : {false, true}) {
        Fixture fixture(directory / (failure ? "failure" : "success"), false);
        auto& list = fixture.user_context->observe_generated_list(
            "NoSdk", work(fixture, nullptr, nullptr, false, failure));
        fixture.install_sdk();
        check(bool(list.wait()) == !failure && fixture.events.starts.empty(),
              "A direct helper retains its disabled SDK branch and suppresses nested requests");
        auto records = fixture.records();
        check(records.size() == 1 && !std::get<Json::Object>(records[0].data).contains("trace_id"),
              "The SDK-disabled list writes exactly one local result without a trace identity");
        if (failure) {
            check(std::get<String>(field(records[0], "error_code").data) == "internal",
                  "Generic list failures retain the source's type-based fallback");
        }
    }
    Fixture deferred(directory / "deferred", false);
    auto& list = detail::defer_generated_list_observation(
        *deferred.user_context, "Deferred", work(deferred, nullptr, nullptr, false));
    deferred.install_sdk();
    check(bool(list.wait()) && named(deferred.events, "Deferred.list") == 1,
          "The generated async facade selects its SDK branch at first poll");
}

void facade(const fs::path& directory) {
    Fixture fixture(directory, false);
    fixture.events.require_stop = false;
    cpp_examples::setup(*fixture.user_context);
    auto Q = fixture.user_context->queries<cpp_examples::query_factory>();
    auto query = Q.productsMinimal()
                     .comment("Read generated empty products")
                     .purpose("Verify one owned SQLite list");
    auto& list = query.executeForList(*fixture.user_context);
    fixture.install_sdk();
    check(list.wait() && list.wait().value().len() == 0,
          "Retained generated models execute actual SQLite");
    check(named(fixture.events, "Product.list") == 1 &&
              named(fixture.events, "Product.request") == 0,
          "The generated list owns its lower-level requests");
    check(!query.executeForOne(*fixture.user_context).wait().value(),
          "One preserves an empty result");
    check(named(fixture.events, "Product.list") == 2 && fixture.events.counts.size() == 2,
          "One and first use the same list observation boundary");
    for (const auto& name : fixture.events.starts) {
        check(!name.ends_with(".request"),
              "Owned SQLite list execution has no duplicated request root");
    }
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 3, "Select one contract and its owned output directory");
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        std::string_view mode(argv[1]);
        fs::path directory(argv[2]);
        if (mode == "ownership") {
            ownership(directory);
        } else if (mode == "lifecycle") {
            lifecycle(directory);
        } else if (mode == "configuration") {
            configuration(directory);
        } else if (mode == "facade") {
            facade(directory);
        } else {
            throw std::invalid_argument("Unknown generated list contract");
        }
        std::pmr::set_default_resource(previous);
        std::cout << "Generated list observation passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
