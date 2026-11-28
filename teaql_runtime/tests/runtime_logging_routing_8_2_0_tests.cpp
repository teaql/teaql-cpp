#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/telemetry.hpp>
#include <teaql/runtime/module.hpp>
#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/detail/runtime_log_events.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>

using namespace teaql;
namespace fs = std::filesystem;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::string contents(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(bool(input), "A retained log file must be readable");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

Vector<Json> records(Memory memory, const fs::path& path) {
    Vector<Json> result(memory);
    std::ifstream input(path);
    std::string line;
    while (std::getline(input, line)) {
        auto value = Json::parse(memory, line);
        check(bool(value), "Every ordinary record must be complete JSON");
        result.emplace_back(std::move(value).value());
    }
    check(input.eof(), "The complete log must be readable");
    return result;
}

const Json& field(const Json& value, std::string_view key) {
    return std::get<Json::Object>(value.data).at(String(key, value.memory_resource()));
}

std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

RuntimeLogger& logger(GlobalContext& global, const fs::path& root) {
    auto memory = global.memory_resource();
    RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
    options.working_directory.emplace(root.native(), memory);
    options.environment.emplace(memory);
    options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory),
                                 String("runtime.log", memory));
    return global.make_resource<RuntimeLogger>(options);
}

ExecutionMetadata metadata(Memory memory) {
    ExecutionMetadata result(std::allocator_arg, Allocator(memory), DataServiceOperation::Query);
    result.backend = "sqlite";
    result.parameterized_query.emplace("SELECT ?, ?, ?", memory);
    result.debug_query.emplace("UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY", memory);
    result.params.emplace_back(Value(memory, std::uint64_t(17)));
    result.params.emplace_back(Value(memory, "PRIVATE-BUSINESS"));
    result.params.emplace_back(Value(memory, "PASSWORD-CANARY"));
    result.sql_log.generated_sql = true;
    result.sql_log.parameter_policies = {SqlParameterLogPolicy::Plain,
                                         SqlParameterLogPolicy::Masked,
                                         SqlParameterLogPolicy::Credential};
    result.sql_log.execution_outcome = SqlExecutionOutcome::Success;
    result.comment.emplace("root PRIVATE-BUSINESS PASSWORD-CANARY", memory);
    result.trace_chain.emplace_back(TraceKind::Comment, "Customer", "descendant shadow");
    result.trace_chain.emplace_back(TraceKind::Purpose, "Customer", "purpose PRIVATE-BUSINESS");
    result.trace_chain.emplace_back(TraceKind::AuditReason, "Customer", "lineage PASSWORD-CANARY");
    result.sql_log.request_trace_chain.emplace_back(
        TraceKind::Request, "Customer", "root request PRIVATE-BUSINESS");
    auto& state = result.sql_log.ensure_telemetry();
    state.correlation.emplace(std::allocator_arg,
                              Allocator(memory),
                              "0123456789abcdef0123456789abcdef",
                              "0123456789abcdef");
    state.mutation_lineage.emplace_back(TraceKind::AuditReason, "Customer", "stale lineage");
    result.started_at = SystemTime(std::chrono::nanoseconds(0));
    result.ended_at = SystemTime(std::chrono::nanoseconds(1000001500));
    result.result_count = 3;
    return result;
}

struct Collector final : RuntimeTelemetry {
    using allocator_type = Allocator;
    mutable Vector<RuntimeDiagnosticEvent> events;
    bool throw_capability = false, throw_record = false;
    UserContext* close_during_record = nullptr;

    Collector(std::allocator_arg_t, Allocator allocator) : events(allocator.resource()) {}

    Memory memory_resource() const noexcept override {
        return events.get_allocator().resource();
    }

    bool records_sql_diagnostics() const override {
        if (throw_capability) {
            throw std::runtime_error("PRIVATE-CAPABILITY-ERROR");
        }
        return true;
    }

    void record_diagnostic(const RuntimeDiagnosticEvent& event) const override {
        if (close_during_record) {
            close_during_record->close();
        }
        if (throw_record) {
            throw std::runtime_error("PRIVATE-DIAGNOSTIC-ERROR");
        }
        events.emplace_back(event);
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation& operation) const override {
        NoopRuntimeTelemetry delegate(std::allocator_arg, Allocator(memory_resource()));
        return delegate.start(memory, operation);
    }
};

void sql(const fs::path& root) {
    GlobalContext global;
    auto& destination = logger(global, root);
    auto user_context = global.make_user_context(destination);
    auto memory = user_context->memory_resource();
    auto& buffer = global.make<UnifiedLogBuffer>();
    user_context->insert_resource(global, buffer);
    auto source = metadata(memory);
    user_context->record_metadata_log(source);
    auto rows = records(global.memory_resource(), root / "runtime.log");
    check(rows.size() == 2 && text(field(rows[1], "event")) == "sql.success",
          "Context SQL uses its bound logger exactly once");
    check(text(field(rows[1], "comment")).starts_with("root ") &&
              text(field(rows[1], "comment")).find("shadow") == std::string_view::npos,
          "Executed intent stays request owned");
    check(text(field(rows[1], "trace_id")) == "0123456789abcdef0123456789abcdef",
          "Local SQL uses the physical correlation rather than guessing a Context ID");
    check(std::get<std::uint64_t>(field(rows[1], "elapsed_us").data) == 1000001,
          "Elapsed time preserves integer microseconds");
    auto output = contents(root / "runtime.log");
    check(output.find("PRIVATE-BUSINESS") == output.npos &&
              output.find("PASSWORD-CANARY") == output.npos &&
              output.find("UNTRUSTED") == output.npos,
          "SQL and intent pass through privacy projection");
    check(buffer.entries.size() == 1 && buffer.entries[0].trace_chain[0].kind == TraceKind::Request,
          "Unified history uses business ancestry when available");
    check(source.sql_log.telemetry->mutation_lineage[0].comment == "stale lineage",
          "Recording does not mutate provider telemetry state");
}

void diagnostics(const fs::path& root, bool reentrant_close) {
    GlobalContext global;
    auto& destination = logger(global, root);
    auto& collector = global.make_resource<Collector>();
    {
        auto user_context = global.make_user_context(destination);
        auto memory = user_context->memory_resource();
        user_context->set_runtime_telemetry(global, collector);
        user_context->disable_sql_log();
        auto view = std::make_obj_using_allocator<detail::UserContextMetadata>(Allocator(memory),
                                                                               *user_context);
        check(
            view.capture_execution_metadata() && view.capture_query_debug() &&
                view.query_diagnostic_observer(memory) && view.mutation_diagnostic_observer(memory),
            "Provider adapters retain diagnostic metadata and observers with local logs disabled");
        if (reentrant_close) {
            collector.close_during_record = user_context.get();
        }
        auto source = metadata(memory);
        source.sql_log.request_tree.emplace(memory);
        source.sql_log.request_tree->emplace_back(1,
                                                  std::nullopt,
                                                  TraceKind::Request,
                                                  "Probe PRIVATE-BUSINESS",
                                                  "request PASSWORD-CANARY",
                                                  std::nullopt);
        user_context->record_metadata_log(source);
        check(user_context->sql_logs().empty() &&
                  records(global.memory_resource(), root / "runtime.log").size() == 1,
              "Disabled local logging still permits independent safe diagnostic export");
        check(collector.events.size() == 1,
              "The configured diagnostic sink receives exactly one event");
        auto& event = collector.events.front();
        auto& debug = std::get<String>(
            event.attributes.find(std::string_view("teaql.sql.debug"))->second.data);
        auto& lineage = std::get<String>(
            event.attributes.find(std::string_view("teaql.mutation_lineage"))->second.data);
        const auto& tree = std::get<String>(
            event.attributes.find(std::string_view("teaql.request_tree"))->second.data);
        check(tree.find("PRIVATE-BUSINESS") == String::npos &&
                  tree.find("PASSWORD-CANARY") == String::npos,
              "Diagnostic request trees retain their privacy projection");
        check(debug.find("PASSWORD-CANARY") == String::npos &&
                  debug.find("PRIVATE-BUSINESS") == String::npos &&
                  lineage.find("PASSWORD-CANARY") == String::npos &&
                  lineage.find("stale lineage") == String::npos,
              "Diagnostic SQL and actual mutation lineage remain projected");
        check(lineage.find("audit_reason") != String::npos &&
                  lineage.find("lineage") != String::npos,
              "Diagnostic ancestry retains canonical kind and current lineage");
        collector.throw_record = true;
        user_context->record_metadata_log(source);
        check(collector.events.size() == 1, "Sink exceptions fail open without a duplicate record");
        collector.throw_capability = true;
        user_context->record_metadata_log(source);
        check(user_context->sql_logs().empty(),
              "Capability exceptions fail open without enabling local logs");
    }
    check(global.live_user_bytes() == 0 &&
              collector.events[0].correlation.trace_id == "0123456789abcdef0123456789abcdef" &&
              collector.events[0].memory_resource() == global.memory_resource(),
          "A retaining sink explicitly copies diagnostics to its Global lifetime");
}

struct AuditCollector final : SafeAuditEventSink {
    using allocator_type = Allocator;
    mutable Vector<SafeAuditEvent> events;
    bool reject = false;

    AuditCollector(std::allocator_arg_t, Allocator allocator) : events(allocator.resource()) {}

    Memory memory_resource() const noexcept {
        return events.get_allocator().resource();
    }

    Result<std::monostate, RuntimeError>
    on_safe_event(Memory memory, const UserContext&, const SafeAuditEvent& event) const override {
        events.emplace_back(event);
        if (reject) {
            return Result<std::monostate, RuntimeError>::err(
                memory, RuntimeError::transaction(memory, "PRIVATE-CUSTOM-SINK-ERROR"));
        }
        return Result<std::monostate, RuntimeError>::ok(memory, {});
    }
};

void audit(const fs::path& root) {
    setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
           "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
           1);
    setenv("TEAQL_AUDIT_LOG", "_full_with_payload", 1);
    setenv("TEAQL_LOG_ENDPOINT", "off", 1);
    setenv("TEAQL_LOG_FORMAT", "debug", 1);
    const auto debug_path = (root / "sensitive.log").string();
    setenv("TEAQL_AUDIT_DEBUG_ENDPOINT", debug_path.c_str(), 1);
    GlobalContext global;
    auto& destination = logger(global, root);
    auto user_context = global.make_user_context(destination);
    auto memory = user_context->memory_resource();
    auto& module = global.make<RuntimeModule>();
    EntityDescriptor descriptor(
        std::allocator_arg, Allocator(global.memory_resource()), "Customer");
    descriptor.audit_mask_fields.emplace_back("name");
    module.descriptor(std::move(descriptor)).apply_to(*user_context);
    auto& collector = global.make_resource<AuditCollector>();
    user_context->set_custom_event_sink(global, collector);
    Record values(memory);
    values.emplace("id", Value(memory, std::uint64_t(42)));
    values.emplace("name", Value(memory, "PRIVATE-AUDIT-BUSINESS"));
    values.emplace("address", Value(memory, "1 Runtime Road"));
    values.emplace("password", Value(memory, "PASSWORD-CANARY"));
    auto event = RawAuditEvent::created(memory, "Customer", values);
    event.trace_chain.emplace_back(
        TraceKind::AuditReason, "Customer", "change PRIVATE-AUDIT-BUSINESS PASSWORD-CANARY");
    check(bool(user_context->send_event(event)),
          "Safe runtime audit does not replace successful event delivery");
    auto ordinary = contents(root / "runtime.log");
    auto debug = contents(root / "sensitive.log");
    check(ordinary.find("audit.event") != ordinary.npos &&
              ordinary.find("PRIVATE-AUDIT-BUSINESS") == ordinary.npos &&
              ordinary.find("PASSWORD-CANARY") == ordinary.npos &&
              ordinary.find("1 Runtime Road") != ordinary.npos,
          "Plaintext acknowledgement does not upgrade the ordinary model-aware audit projection");
    check(
        debug.find("PRIVATE-AUDIT-BUSINESS") != debug.npos &&
            debug.find("PASSWORD-CANARY") == debug.npos,
        "Explicit audit debug remains independent and credential safe even with the ordinary legacy endpoint off");
    bool custom_plaintext = false;
    for (const auto& field : collector.events[0].fields) {
        if (field.name == "name") {
            custom_plaintext = field.value == "PRIVATE-AUDIT-BUSINESS" && !field.masked;
        }
    }
    check(custom_plaintext,
          "The customer-owned event projection retains its explicit acknowledgement semantics");
    collector.reject = true;
    const auto before = records(global.memory_resource(), root / "runtime.log").size();
    check(!user_context->send_event(event) &&
              records(global.memory_resource(), root / "runtime.log").size() == before + 1,
          "A rejecting custom sink prevents audit output and retains its operation failure");
}

void failure(const fs::path& root) {
    GlobalContext global;
    auto& destination = logger(global, root);
    auto user_context = global.make_user_context(destination);
    auto memory = user_context->memory_resource();
    fs::remove(root / "runtime.log");
    fs::create_directory(root / "runtime.log");
    auto source = metadata(memory);
    user_context->record_metadata_log(source);
    check(user_context->sql_logs().size() == 1,
          "Failed ordinary output does not discard the retained execution log");
    Record values(memory);
    values.emplace("id", Value(memory, std::uint64_t(42)));
    check(bool(user_context->send_event(RawAuditEvent::created(memory, "Customer", values))),
          "A broken ordinary destination cannot replace successful audit delivery");
}

struct LocalTelemetry final : RuntimeTelemetry {
    using allocator_type = Allocator;
    Memory memory;
    mutable unsigned failures = 0, drops = 0, activations = 0;

    struct Scope final : RuntimeTelemetryScope {
        const LocalTelemetry& owner;

        explicit Scope(const LocalTelemetry& owner) : owner(owner) {}

        ~Scope() override {
            ++owner.drops;
        }

        std::optional<SqlExecutionCorrelation> correlation(Memory memory) const override {
            return std::make_obj_using_allocator<SqlExecutionCorrelation>(
                Allocator(memory), "fedcba9876543210fedcba9876543210", "fedcba9876543210");
        }

        void with_context(FunctionRef<void()> callback) const override {
            ++owner.activations;
            callback();
        }

        void success(const RuntimeAttributes&) override {}

        void failure(std::string_view) override {
            ++owner.failures;
        }

        void failure_with_attributes(std::string_view error,
                                     const RuntimeAttributes& attributes) override {
            check(error == "ValidationError" && attributes.size() == 1,
                  "The SDK receives its native error type and completion attributes");
            ++owner.failures;
        }
    };

    LocalTelemetry(std::allocator_arg_t, Allocator allocator) : memory(allocator.resource()) {}

    Memory memory_resource() const noexcept override {
        return memory;
    }

    ContextBox<RuntimeTelemetryScope>& start(Memory memory,
                                             const RuntimeOperation&) const override {
        return detail::resource_arena(memory).make<ContextBox<RuntimeTelemetryScope>>(
            std::in_place_type<Scope>, *this);
    }
};

void local_scope(const fs::path& root) {
    GlobalContext global;
    auto& destination = logger(global, root);
    auto& telemetry = global.make_resource<LocalTelemetry>();
    auto user_context = global.make_user_context(destination);
    auto memory = user_context->memory_resource();
    user_context->set_runtime_telemetry(global, telemetry);
    RuntimeOperation operation(
        std::allocator_arg, Allocator(memory), "query", "PRIVATE-OPERATION-NAME");
    operation.attribute("application.fixture", "PRIVATE-ATTRIBUTE");
    auto& scope = user_context->start_runtime_operation(operation);
    auto correlation = scope.correlation(memory);
    check(correlation && correlation->trace_id == "fedcba9876543210fedcba9876543210",
          "A Context operation preserves the delegated correlation");
    unsigned polls = 0;
    scope.poll_with_context([&] {
        ++polls;
        return true;
    });
    RuntimeAttributes attributes(memory);
    attributes.emplace(
        String("completion", memory),
        std::make_obj_using_allocator<RuntimeAttributeValue>(Allocator(memory), true));
    scope.failure_with_attributes("ValidationError", attributes);
    scope.success(attributes);
    scope.close();
    check(polls == 1 && telemetry.activations == 1 && telemetry.failures == 1 &&
              telemetry.drops == 1,
          "SDK activation, terminal completion and native destruction happen exactly once");
    auto rows = records(global.memory_resource(), root / "runtime.log");
    check(rows.size() == 2 && text(field(rows[1], "event")) == "operation.failure" &&
              text(field(rows[1], "level")) == "WARN" &&
              text(field(rows[1], "error_code")) == "validation" &&
              text(field(rows[1], "trace_id")) == "fedcba9876543210fedcba9876543210",
          "Local operation records keep category and actual SDK correlation");
    auto output = contents(root / "runtime.log");
    check(output.find("PRIVATE-OPERATION-NAME") == output.npos &&
              output.find("PRIVATE-ATTRIBUTE") == output.npos,
          "Local operation records do not serialize arbitrary operation metadata");
    check(runtime_error_category("CancellationAuthorizationTimeout") == "cancelled" &&
              runtime_error_category("AuthorizationTimeout") == "timeout",
          "Cancellation and timeout precede authorization in Rust 8.2.0 classification");
}

void copies(const fs::path& root) {
    GlobalContext global;
    auto& destination = logger(global, root);
    const SqlLogContext* retained = nullptr;
    {
        auto user_context = global.make_user_context(destination);
        auto source = metadata(user_context->memory_resource());
        retained = &global.make<SqlLogContext>(source.sql_log);
        check(*retained == source.sql_log &&
                  retained->telemetry.get() != source.sql_log.telemetry.get(),
              "Telemetry copies preserve value while isolating mutable state");
        auto plan = source.sql_log.plan_template(global.memory_resource());
        check(!plan.telemetry, "Plan templates cannot retain execution correlation or lineage");
        source.sql_log.telemetry->correlation->trace_id = "changed";
    }
    check(retained->telemetry->correlation->trace_id == "0123456789abcdef0123456789abcdef" &&
              retained->telemetry->correlation->memory_resource() == global.memory_resource() &&
              retained->telemetry->mutation_lineage.get_allocator().resource() ==
                  global.memory_resource(),
          "Explicit Global retention owns nested telemetry after User destruction");
    check(detail::runtime_diagnostic_elapsed_us(
              {std::numeric_limits<std::uint64_t>::max(), 999999999}) ==
              std::numeric_limits<std::int64_t>::max(),
          "Diagnostic durations saturate to the source's signed range");
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 3) {
            throw std::invalid_argument("A routing contract and owned root are required");
        }
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        std::string_view mode = argv[1];
        fs::path root = argv[2];
        if (mode == "sql") {
            sql(root);
        } else if (mode == "diagnostics" || mode == "diagnostic_close") {
            diagnostics(root, mode == "diagnostic_close");
        } else if (mode == "audit") {
            audit(root);
        } else if (mode == "failure") {
            failure(root);
        } else if (mode == "copies") {
            copies(root);
        } else if (mode == "local_scope") {
            local_scope(root);
        } else {
            throw std::invalid_argument("Unknown routing contract");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
