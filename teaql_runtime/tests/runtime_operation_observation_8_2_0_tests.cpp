#include <teaql/runtime/operation_observation.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/data_service.hpp>
#include "../../tests/support/audited_save_fixture.hpp"
#include "../../tests/support/entity_graph_plan_fixture.hpp"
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

struct State {
    Memory memory;
    Vector<RuntimeOperation> operations;
    Vector<String> errors;
    unsigned successes = 0, drops = 0, stops = 0, polls = 0, names = 0;
    bool active = false, ended_before_stop = false;

    explicit State(Memory memory) : memory(memory), operations(memory), errors(memory) {}
};

struct Scope final : RuntimeTelemetryScope {
    State& state;
    unsigned previous_stops;

    explicit Scope(State& state) : state(state), previous_stops(state.stops) {}

    ~Scope() override {
        ++state.drops;
    }

    void with_context(FunctionRef<void()> callback) const override {
        struct Restore {
            bool& value;
            bool previous;

            ~Restore() {
                value = previous;
            }
        } restore{state.active, state.active};

        state.active = true;
        callback();
    }

    std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
        return std::make_obj_using_allocator<SqlExecutionCorrelation>(
            Allocator(memory), "physical", "operation");
    }

    void success(const RuntimeAttributes&) override {
        ++state.successes;
        state.ended_before_stop |= state.stops <= previous_stops;
    }

    void failure(std::string_view error) override {
        state.errors.emplace_back(error);
        state.ended_before_stop |= state.stops <= previous_stops;
    }
};

struct Telemetry final : RuntimeTelemetry {
    State& state;

    explicit Telemetry(State& state) : state(state) {}

    Memory memory_resource() const noexcept override {
        return state.memory;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& operation) const override {
        state.operations.emplace_back(operation);
        return detail::resource_arena(memory).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<Scope>, state);
    }
};

struct Fixture {
    GlobalContext global;
    State state{global.memory_resource()};
    fs::path root;
    RuntimeLogger* logger;
    std::unique_ptr<UserContext> user_context;
    std::uintmax_t initial_file_bytes = 0;

    Fixture(const fs::path& root, bool sdk) : root(root) {
        fs::create_directories(root);
        auto memory = global.memory_resource();
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
        options.working_directory.emplace(root.native(), memory);
        options.log_format.emplace("json", memory);
        options.environment.emplace(memory);
        options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory),
                                     String("runtime.log", memory));
        logger = &global.make_resource<RuntimeLogger>(options);
        user_context = global.make_user_context(*logger);
        if (sdk) {
            auto& telemetry = global.make_resource<Telemetry>(state);
            user_context->set_runtime_telemetry(global, telemetry);
        }
        initial_file_bytes = fs::file_size(root / "runtime.log");
    }

    Vector<Json> records() {
        Vector<Json> values(global.memory_resource());
        std::ifstream input(root / "runtime.log");
        input.seekg(static_cast<std::streamoff>(initial_file_bytes));
        std::string line;
        while (std::getline(input, line)) {
            auto value = Json::parse(global.memory_resource(), line);
            check(bool(value), "Runtime output must contain complete JSON records");
            values.emplace_back(std::move(*value));
        }
        check(input.eof(), "Runtime records must be readable");
        return values;
    }
};

const Json& field(const Json& value, std::string_view key) {
    return std::get<Json::Object>(value.data).at(String(key, value.memory_resource()));
}

std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

bool has(const Json& value, std::string_view key) {
    return std::get<Json::Object>(value.data).contains(key);
}

struct Name {
    Memory memory;
    State& state;

    String operator()() const {
        ++state.names;
        return String("Probe", memory);
    }
};

template <class E>
struct Work {
    using allocator_type = Allocator;
    Result<int, E> result;
    State& state;
    bool pending, fail, stopped = false;

    Work(std::allocator_arg_t,
         Allocator allocator,
         Result<int, E> result,
         State& state,
         bool pending,
         bool fail)
        : result(detail::move_in(allocator.resource(), std::move(result))), state(state),
          pending(pending), fail(fail) {}

    std::optional<Result<int, E>> poll(WakeSignal& wake) {
        ++state.polls;
        if (std::exchange(pending, false)) {
            wake.notify();
            return {};
        }
        if (fail) {
            throw std::runtime_error("PRIVATE-BUSINESS-PANIC");
        }
        return std::move(result);
    }

    void stop() noexcept {
        if (!std::exchange(stopped, true)) {
            ++state.stops;
        }
    }

    void finish_and_wait() noexcept {
        stop();
    }

    void cancel_and_wait() noexcept {
        stop();
    }
};

template <class E>
auto& work(Fixture& fixture, Result<int, E> result, bool pending = false, bool fail = false) {
    return make_operation<Result<int, E>, Work<E>>(
        *fixture.user_context, std::move(result), fixture.state, pending, fail);
}

RuntimeError error(Memory memory, unsigned kind) {
    constexpr auto secret = "PermissionError PRIVATE-CANARY";
    switch (kind) {
    case 1:
        return RuntimeError::check(memory, CheckResults(memory));
    case 2:
        return RuntimeError::policy(memory, secret);
    case 3:
        return RuntimeError::transaction(memory, secret);
    case 4:
        return RuntimeError::optimistic_lock_conflict(memory, secret, secret);
    case 5:
        return RuntimeError::sql_compile(memory,
                                         SqlCompileError(std::allocator_arg,
                                                         Allocator(memory),
                                                         SqlCompileError::Code::UnknownEntity,
                                                         secret));
    case 6:
        return RuntimeError::request_intent(
            memory,
            RequestIntentError(
                std::allocator_arg, Allocator(memory), RequestKind::Query, "purpose"));
    case 7:
        return RuntimeError::dynamic_field(memory, DynamicFieldError(memory, secret, secret));
    case 8:
        return RuntimeError::graph(memory, secret);
    case 9:
        return RuntimeError::event(memory, secret);
    case 10:
        return RuntimeError::behavior(memory, secret);
    case 11:
        return RuntimeError::id_generation(memory, secret);
    case 12:
        return RuntimeError::language(memory, secret);
    case 13:
        return RuntimeError::unsupported_locale(memory, secret);
    case 14:
        return RuntimeError::schema(memory, secret);
    case 15:
        return RuntimeError::missing_entity(memory, secret);
    case 16:
        return RuntimeError::missing_relation(memory, secret, secret);
    default:
        return RuntimeError::audit_after_commit(memory, RuntimeError::policy(memory, secret));
    }
}

std::string_view category(unsigned kind) {
    if (kind == 1 || kind == 6 || kind == 7) {
        return "validation";
    }
    if (kind == 2) {
        return "authorization";
    }
    if (kind == 3 || kind == 5) {
        return "provider";
    }
    if (kind == 4) {
        return "conflict";
    }
    return "internal";
}

void classification(const fs::path& root) {
    for (bool sdk : {false, true}) {
        Fixture fixture(root / (sdk ? "sdk" : "local"), sdk);
        auto& user_context = *fixture.user_context;
        auto memory = user_context.memory_resource();
        for (unsigned kind = 1; kind <= 17; ++kind) {
            auto& child =
                work(fixture, Result<int, RuntimeError>::err(memory, error(memory, kind)));
            auto& observed =
                user_context.observe_runtime_mutation_request(Name{memory, fixture.state}, child);
            check(!observed.wait() && observed.wait().error().kind() == error(memory, kind).kind(),
                  "Mutation observation must preserve its exact typed business error");
        }
        for (unsigned kind = 1; kind <= 19; ++kind) {
            using Error = DataServiceError<String>;
            auto value =
                kind <= 17 ? Error::runtime(memory, error(memory, kind))
                : kind == 18
                    ? Error::entity(
                          memory,
                          EntityError(
                              std::allocator_arg, Allocator(memory), "Probe", "PRIVATE-CANARY"))
                    : Error::executor(memory, String("PermissionError PRIVATE-CANARY", memory));
            auto expected_kind = value.kind();
            auto& child = work(fixture, Result<int, Error>::err(memory, std::move(value)));
            auto& observed = user_context.observe_data_service_request("Probe", child);
            check(!observed.wait() && observed.wait().error().kind() == expected_kind,
                  "Query observation preserves runtime/entity/concrete executor variants");
        }
        auto records = fixture.records();
        check(records.size() == 36,
              "Every completed failed request has one local operation record");
        for (std::size_t i = 0; i < records.size(); ++i) {
            const auto& record = records[i];
            auto kind = i < 17 ? unsigned(i + 1) : unsigned(i - 16);
            auto code = i == 34   ? std::string_view("validation")
                        : i == 35 ? std::string_view("provider")
                                  : category(kind);
            check(text(field(record, "error_code")) == code &&
                      text(field(record, "event")) == "operation.failure",
                  "Local categories follow typed rules rather than private messages");
            check(has(record, "trace_id") == sdk, "Only SDK scopes include correlation fields");
            auto rendered = record.dump(fixture.global.memory_resource());
            check(rendered.find("PRIVATE") == String::npos,
                  "Operation diagnostics must not contain private payloads");
        }
        check(fixture.state.names == (sdk ? 17u : 0u),
              "Disabled SDK must not evaluate mutation metadata factories");
        check(fixture.state.errors.size() == (sdk ? 36u : 0u),
              "SDK sees only instrumented completion");
        for (std::size_t i = 0; i < fixture.state.errors.size(); ++i) {
            check(fixture.state.errors[i] == (i < 17 ? "mutation_request_error" : "query_error"),
                  "Local typed categories must not replace SDK error identifiers");
        }
    }
}

void lifecycle(const fs::path& root, bool panic, bool close = false) {
    for (bool sdk : {false, true}) {
        for (bool mutation : {false, true}) {
            Fixture fixture(
                root / (std::string(sdk ? "sdk" : "local") + (mutation ? "mutation" : "query")),
                sdk);
            auto& user_context = *fixture.user_context;
            auto memory = user_context.memory_resource();
            auto run = [&]<class E>(AsyncOperation<Result<int, E>>& child, auto observe) {
                auto& observed = observe(child);
                check(fixture.state.operations.empty() && fixture.state.polls == 0,
                      "Request creation must not start SDK/business work");
                check(!observed.poll() && fixture.state.polls == 1,
                      "Pending work remains pending under its request scope");
                check(!fixture.state.active && fixture.state.names == (sdk && mutation ? 1u : 0u),
                      "Poll activation restores and metadata stays lazy");
                if (panic) {
                    bool failed = false;
                    try {
                        (void)observed.poll();
                    } catch (const std::runtime_error& value) {
                        failed = std::string_view(value.what()) == "PRIVATE-BUSINESS-PANIC";
                    }
                    check(failed && observed.status() == AsyncStatus::Failed,
                          "Observation preserves the business exception");
                } else if (close) {
                    user_context.close();
                } else {
                    observed.cancel();
                }
                check(fixture.state.stops == 1 && !fixture.state.ended_before_stop &&
                          fixture.state.drops == (sdk ? 1u : 0u),
                      "Native work stops before SDK completion and payload release");
                check(fixture.state.errors.size() == (sdk && mutation ? 1u : 0u),
                      "Only instrumented mutation guards report abandonment");
                if (sdk && mutation) {
                    check(fixture.state.errors[0] ==
                              (panic ? "mutation_request_error" : "mutation_request_cancelled"),
                          "Panic and cancellation have distinct SDK endings");
                }
                auto records = fixture.records();
                check(records.size() == (sdk && mutation ? 1u : 0u),
                      "Disabled SDK and abandoned queries must not fabricate operation results");
            };
            if (mutation) {
                auto& child = work(fixture, Result<int, RuntimeError>::ok(memory, 7), true, panic);
                run(child, [&](auto& item) -> auto& {
                    return user_context.observe_runtime_mutation_request(
                        Name{memory, fixture.state}, item);
                });
            } else {
                auto& child = work(
                    fixture, Result<int, DataServiceError<String>>::ok(memory, 7), true, panic);
                run(child, [&](auto& item) -> auto& {
                    return user_context.observe_data_service_request("Probe", item);
                });
            }
        }
    }
}

void isolation(const fs::path& root) {
    Fixture fixture(root, true);
    auto& user_context = *fixture.user_context;
    auto memory = user_context.memory_resource();
    auto& first = work(fixture, Result<int, RuntimeError>::err(memory, error(memory, 2)), true);
    auto& next = work(fixture, Result<int, RuntimeError>::err(memory, error(memory, 8)), true);
    auto& a = user_context.observe_runtime_mutation_request(Name{memory, fixture.state}, first);
    auto& b = user_context.observe_runtime_mutation_request(Name{memory, fixture.state}, next);
    check(!a.poll() && !b.poll(), "Independent operations may overlap while pending");
    check(!a.wait() && !b.wait(), "Independent typed errors remain observable");
    auto records = fixture.records();
    check(records.size() == 2 && text(field(records[0], "error_code")) == "authorization" &&
              text(field(records[1], "error_code")) == "internal",
          "One request's category cannot leak into another request");
}

void bindings(const fs::path& root) {
    Fixture fixture(root, false);
    auto& user_context = *fixture.user_context;
    auto memory = user_context.memory_resource();
    auto next_user_context = fixture.global.make_user_context(*fixture.logger);
    auto& foreign = make_operation<Result<int, RuntimeError>, Work<RuntimeError>>(
        *next_user_context,
        Result<int, RuntimeError>::ok(next_user_context->memory_resource(), 7),
        fixture.state,
        false,
        false);
    bool rejected = false;
    try {
        (void)user_context.observe_runtime_mutation_request(Name{memory, fixture.state}, foreign);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected && fixture.state.polls == 0, "Requests reject sibling work before polling");
    auto& operation = user_context.make<RuntimeOperation>("query", "classification binding");
    auto& scope = user_context.start_runtime_operation(operation);
    auto& foreign_classification = next_user_context->make<detail::RuntimeFailureClassification>();
    rejected = false;
    try {
        (void)user_context.make<ClassifiedRuntimeScope>(scope, foreign_classification);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "Classified scopes reject sibling classification slots");
    scope.close();
    auto& child = work(fixture, Result<int, RuntimeError>::ok(memory, 7));
    auto& unpolled =
        user_context.observe_runtime_mutation_request(Name{memory, fixture.state}, child);
    unpolled.cancel();
    check(fixture.state.polls == 0 && fixture.state.names == 0 && fixture.records().empty(),
          "Unpolled requests do not produce metadata or operation results");
    fs::remove(root / "runtime.log");
    fs::create_directory(root / "runtime.log");
    auto& success = work(fixture, Result<int, RuntimeError>::ok(memory, 42));
    auto& observed =
        user_context.observe_runtime_mutation_request(Name{memory, fixture.state}, success);
    check(observed.wait() && observed.wait().value() == 42,
          "A broken local destination preserves successful execution");
}

void branch(const fs::path& root) {
    for (bool sdk_at_creation : {false, true}) {
        Fixture fixture(root / (sdk_at_creation ? "sdk" : "local"), sdk_at_creation);
        auto& user_context = *fixture.user_context;
        auto memory = user_context.memory_resource();
        auto& child = work(fixture, Result<int, RuntimeError>::ok(memory, 7));
        auto& observed =
            user_context.observe_runtime_mutation_request(Name{memory, fixture.state}, child);
        if (sdk_at_creation) {
            auto& noop = fixture.global.make<NoopRuntimeTelemetry>();
            user_context.set_runtime_telemetry(fixture.global, noop);
        } else {
            auto& telemetry = fixture.global.make_resource<Telemetry>(fixture.state);
            user_context.set_runtime_telemetry(fixture.global, telemetry);
        }
        check(observed.wait() && observed.wait().value() == 7,
              "Changing the SDK preserves business execution");
        auto records = fixture.records();
        check(records.size() == 1 && has(records[0], "trace_id") == sdk_at_creation,
              "The result path is selected at request creation, not its first poll");
        check(has(records[0], "error_code") == sdk_at_creation &&
                  fixture.state.names == (sdk_at_creation ? 1u : 0u),
              "Disabled SDK completion omits optional fields and never invokes metadata factories");
        check(fixture.state.operations.empty(),
              "A later SDK change cannot activate the opposite request path");
    }
}

void query_entry(const fs::path& root) {
    Fixture fixture(root, true);
    auto& user_context = *fixture.user_context;
    auto memory = user_context.memory_resource();
    user_context.disable_sql_log();
    auto& executor = user_context.make<graph_plan_fixture::Executor>();
    executor.rows.emplace_back();
    executor.rows.back().emplace(String("id", memory), Value(memory, std::uint64_t(7)));
    auto& service = EntityDataService<graph_plan_fixture::Executor>::for_executor(
        user_context, "Parent", user_context, executor);
    SelectQuery query(std::allocator_arg, Allocator(memory), "Parent");
    query.comment("Inspect request root");
    PurposedSelectQuery request(
        std::allocator_arg, Allocator(memory), query, "Verify request scope ownership");
    auto& observed = service.fetch_smart_list(request);
    check(fixture.state.operations.empty() && executor.requests.empty(),
          "Public queries remain lazy");
    const auto& result = observed.wait();
    check(result && result.value().len() == 1 && executor.requests.size() == 1,
          "Public query observation preserves actual provider rows and execution count");
    check(!fixture.state.operations.empty() &&
              fixture.state.operations.front().name == "Parent.request",
          "The public query owns a new outer request scope");
    auto records = fixture.records();
    check(!records.empty() && text(field(records.back(), "category")) == "QUERY" &&
              text(field(records.back(), "event")) == "operation.success",
          "The outer request completes after the inner provider/query responsibilities");
}

void move_only(const fs::path& root) {
    unsigned destroyed = 0;
    Fixture fixture(root, true);
    auto& user_context = *fixture.user_context;
    auto memory = user_context.memory_resource();
    using Error = DataServiceError<MoveOnlyError>;
    auto error = Error::executor(
        memory,
        MoveOnlyError(std::allocator_arg, Allocator(memory), "PRIVATE-MOVE-ONLY", destroyed));
    auto& child = work(fixture, Result<int, Error>::err(memory, std::move(error)));
    auto& observed = user_context.observe_data_service_request("Probe", child);
    const auto& result = observed.wait();
    check(!result && result.error().kind() == Error::Kind::Executor && destroyed == 0,
          "A request preserves move-only executor errors without formatting or copying");
    user_context.close();
    check(destroyed == 1, "The concrete executor error is destroyed once before arena reclamation");
}

void entry_branch(const fs::path& root) {
    {
        Fixture fixture(root / "query", false);
        auto& user_context = *fixture.user_context;
        auto memory = user_context.memory_resource();
        user_context.disable_sql_log();
        auto& executor = user_context.make<graph_plan_fixture::Executor>();
        auto& service = EntityDataService<graph_plan_fixture::Executor>::for_executor(
            user_context, "Parent", user_context, executor);
        SelectQuery query(std::allocator_arg, Allocator(memory), "Parent");
        query.comment("Observe public entry timing");
        PurposedSelectQuery request(
            std::allocator_arg, Allocator(memory), query, "Verify lazy SDK selection");
        auto& observed = service.fetch_smart_list(request);
        auto& telemetry = fixture.global.make_resource<Telemetry>(fixture.state);
        user_context.set_runtime_telemetry(fixture.global, telemetry);
        check(bool(observed.wait()) && !fixture.state.operations.empty() &&
                  fixture.state.operations.front().name == "Parent.request",
              "The async public query selects its request path on its first poll");
    }
    for (unsigned entry = 0; entry < 3; ++entry) {
        Fixture fixture(root / ("save_" + std::to_string(entry)), false);
        auto& user_context = *fixture.user_context;
        auto memory = user_context.memory_resource();
        auto& metadata = user_context.make<InMemoryMetadataStore>();
        metadata.register_entity(audited_fixture::Model::entity_descriptor(memory));
        user_context.set_metadata(user_context, metadata);
        user_context.disable_sql_log();
        audited_fixture::Model model(std::allocator_arg, Allocator(memory));
        model.fresh = true;
        model.values.fields.emplace(String("id", memory), Value(memory, std::uint64_t(7)));
        if (entry == 2) {
            model.values.fields.emplace(String("name", memory), Value(memory, "validate entry"));
            auto& state = user_context.make<mutation_fixture::State>();
            auto& checker = user_context.make_resource<audited_fixture::Checker>(state, "error");
            auto& registry = user_context.make<InMemoryCheckerRegistry>();
            registry.register_checker(user_context, checker);
            user_context.set_checker_registry(user_context, registry);
        }
        auto audited = Audited<audited_fixture::Model>(
            std::allocator_arg, Allocator(memory), std::move(model), "entry timing");
        auto enable_sdk = [&] {
            auto& telemetry = fixture.global.make_resource<Telemetry>(fixture.state);
            user_context.set_runtime_telemetry(fixture.global, telemetry);
        };
        if (entry == 0) {
            auto& observed =
                AuditedSaveExt<audited_fixture::Model>::save(std::move(audited), user_context);
            enable_sdk();
            check(!observed.wait(), "Missing saver remains the original returned error");
        } else if (entry == 1) {
            auto& observed = save_audited_ledger_entity(std::move(audited), user_context);
            enable_sdk();
            check(!observed.wait(), "Automatic ledger request preserves missing-saver failure");
        } else {
            auto& executor = user_context.make<graph_plan_fixture::Executor>();
            ResourceBorrow<graph_plan_fixture::Executor> borrow(
                std::allocator_arg, Allocator(memory), executor, detail::resource_arena(memory));
            auto& observed =
                save_audited_ledger_entity_with_executor(std::move(audited), user_context, borrow);
            enable_sdk();
            const auto& result = observed.wait();
            check(!result && result.error().kind() == RuntimeError::Kind::Check,
                  "Caller-owned ledger request preserves Checker rejection before writes");
        }
        auto records = fixture.records();
        check(records.size() == 1 && has(records.back(), "trace_id") == (entry != 0),
              "SaveExt captures at construction while async ledger entries select on first poll");
        check(fixture.state.operations.size() == (entry == 0 ? 0u : 1u),
              "Entry timing controls one outer request and does not activate the opposite path");
    }
}

void save_entry(const fs::path& root) {
    for (bool ledger : {false, true}) {
        Fixture fixture(root / (ledger ? "ledger" : "ordinary"), true);
        auto& user_context = *fixture.user_context;
        auto memory = user_context.memory_resource();
        auto& metadata = user_context.make<InMemoryMetadataStore>();
        metadata.register_entity(audited_fixture::Model::entity_descriptor(memory));
        user_context.set_metadata(user_context, metadata);
        user_context.disable_sql_log();
        audited_fixture::Model model(std::allocator_arg, Allocator(memory));
        model.fresh = true;
        model.values.fields.emplace(String("id", memory), Value(memory, std::uint64_t(7)));
        auto audited = Audited<audited_fixture::Model>(
            std::allocator_arg, Allocator(memory), std::move(model), "verify root");
        auto& observed =
            ledger ? save_audited_ledger_entity(std::move(audited), user_context)
                   : AuditedSaveExt<audited_fixture::Model>::save(std::move(audited), user_context);
        check(fixture.state.operations.empty(), "Actual Save entry keeps its request root lazy");
        check(!observed.wait() && fixture.state.operations.size() == 1 &&
                  fixture.state.operations[0].name == "Order.saveGraph",
              "Actual ordinary and ledger Save share one root through validation failure");
        check(fixture.state.errors.size() == 1 &&
                  fixture.state.errors[0] == "mutation_request_error",
              "Actual Save reports one stable SDK outcome");
    }
}
}

int main(int argc, char** argv) {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        check(argc == 3, "An owned test directory and contract are required");
        std::string_view contract(argv[1]);
        fs::path root(argv[2]);
        if (contract == "classification") {
            classification(root);
        } else if (contract == "lifecycle") {
            lifecycle(root, false);
        } else if (contract == "panic") {
            lifecycle(root, true);
        } else if (contract == "close") {
            lifecycle(root, false, true);
        } else if (contract == "isolation") {
            isolation(root);
        } else if (contract == "bindings") {
            bindings(root);
        } else if (contract == "save_entry") {
            save_entry(root);
        } else if (contract == "query_entry") {
            query_entry(root);
        } else if (contract == "branch") {
            branch(root);
        } else if (contract == "move_only") {
            move_only(root);
        } else if (contract == "entry_branch") {
            entry_branch(root);
        } else {
            throw std::invalid_argument("Unknown operation observation contract");
        }
        std::cout << "Runtime request observation passed: " << contract << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
