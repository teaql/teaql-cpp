#include <teaql/runtime/generated_sample_data.hpp>
#include <iostream>
#include <cstdlib>
#include <exception>
using namespace teaql;

static void check(bool value, const char* message) {
    if (!value) {
        throw std::logic_error(message);
    }
}

class Sink final : public SampleDataLogSink {
public:
    using allocator_type = Allocator;

    Sink(std::allocator_arg_t,
         Allocator a,
         bool active = true,
         bool fail = false,
         bool close = false)
        : messages(a.resource()), active_(active), fail_(fail), close_(close) {}

    Memory memory_resource() const noexcept override {
        return messages.get_allocator().resource();
    }

    bool enabled(const UserContext&) const override {
        return active_;
    }

    void info(const UserContext& user_context, std::string_view message) const override {
        if (close_) {
            const_cast<UserContext&>(user_context).close();
        }
        if (fail_) {
            throw std::runtime_error("Controlled sample log failure");
        }
        messages.emplace_back(message);
    }

    mutable Vector<String> messages;
    bool active_, fail_, close_;
};

class RecordSink final : public SampleDataLogSink {
public:
    using allocator_type = Allocator;

    RecordSink(std::allocator_arg_t, Allocator a)
        : records(a.resource()), legacy(a.resource()), accepted_target(a.resource()) {}

    Memory memory_resource() const noexcept override {
        return records.get_allocator().resource();
    }

    bool enabled(const UserContext& user_context,
                 const SampleDataLogMetadata& metadata) const override {
        ++metadata_calls;
        check(metadata.level == "INFO", "Sample metadata retains Info severity");
        if (close_enabled) {
            const_cast<UserContext&>(user_context).close();
        }
        if (fail_enabled) {
            throw std::runtime_error("Controlled metadata filter failure");
        }
        return !filter || metadata.target == accepted_target;
    }

    void info(const UserContext&, std::string_view message) const override {
        legacy.emplace_back(message);
    }

    void on_record(const UserContext& user_context,
                   const SampleDataLogRecord& record) const override {
        check(record.memory_resource() == user_context.memory_resource(),
              "Delivered records belong to the operation Context");
        check(record.location.line() != 0 && record.location.file_name()[0] != '\0' &&
                  record.location.function_name()[0] != '\0',
              "Native source coordinates identify a real emission site");
        if (close_record) {
            const_cast<UserContext&>(user_context).close();
        }
        if (fail_record) {
            throw std::runtime_error("Controlled structured sample log failure");
        }
        records.emplace_back(record);
    }

    mutable Vector<SampleDataLogRecord> records;
    mutable Vector<String> legacy;
    String accepted_target;
    mutable unsigned metadata_calls = 0;
    bool filter = false, fail_enabled = false, fail_record = false;
    bool close_enabled = false, close_record = false;
};

struct Gate {
    bool ready = false;
    unsigned started = 0, cancelled = 0;
    bool fail = false;
};

struct GateResource {
    using allocator_type = Allocator;
    Gate& gate;

    GateResource(std::allocator_arg_t, Allocator, Gate& value) : gate(value) {}
};

struct Work {
    using allocator_type = Allocator;
    Memory r;
    Gate& gate;

    Work(std::allocator_arg_t, Allocator a, Gate& gate) : r(a.resource()), gate(gate) {
        ++gate.started;
    }

    std::optional<SampleDataStepResult> poll(WakeSignal&) {
        if (!gate.ready) {
            return {};
        }
        if (gate.fail) {
            return SampleDataStepResult::err(r,
                                             SampleDataError(std::allocator_arg,
                                                             Allocator(r),
                                                             "Controlled sample step failure"));
        }
        return SampleDataStepResult::ok(r, {});
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {
        ++gate.cancelled;
    }
};

static SampleDataStepFuture& step(UserContext& user_context, SampleDataState&) {
    auto& gate = user_context.get_resource<GateResource>()->gate;
    return make_operation<SampleDataStepResult, Work>(user_context.memory_resource(), gate);
}

static void register_sink(UserContext& user_context, Sink& sink) {
    user_context.insert_resource(user_context, static_cast<SampleDataLogSink&>(sink));
}

static SampleDataFuture& empty_sample(UserContext& user_context) {
    const std::array<GeneratedSampleStep, 0> steps{};
    return run_generated_sample_data(user_context, {}, steps);
}

static SampleDataFuture& source_sample(UserContext& user_context, std::string_view target) {
    const std::array<GeneratedSampleStep, 0> steps{};
    return run_generated_sample_data(user_context, {}, steps, target);
}

static void source_filtering_and_legacy_delivery() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& sink = user_context->make<RecordSink>();
    sink.filter = true;
    sink.accepted_target = "accepted::sample_data";
    user_context->insert_resource(*user_context, static_cast<SampleDataLogSink&>(sink));
    check(source_sample(*user_context, "other::sample_data").poll() && sink.records.empty() &&
              sink.metadata_calls == 2,
          "Source-aware filtering rejects both Info emissions without legacy delivery");
    check(source_sample(*user_context, sink.accepted_target).poll() && sink.records.size() == 2 &&
              sink.legacy.empty(),
          "Structured delivery retains both actual records");
    check(sink.records[0].metadata().target == sink.accepted_target &&
              sink.records[0].level == "INFO" &&
              std::string_view(sink.records[0].location.file_name())
                  .ends_with("generated_sample_data.hpp"),
          "Metadata identifies the selected target and actual runtime emission source");
    check(empty_sample(*user_context).poll() && sink.legacy.size() == 2 && sink.records.size() == 2,
          "Legacy emitters retain their existing message-only callback");
    sink.filter = false;
    check(source_sample(*user_context, "").poll() && sink.records.size() == 4 &&
              sink.records.back().target.empty(),
          "An explicitly empty target is distinct from absent legacy metadata");
    auto& legacy_sink = user_context->make<Sink>();
    register_sink(*user_context, legacy_sink);
    check(source_sample(*user_context, "current::sample_data").poll() &&
              legacy_sink.messages.size() == 2,
          "Existing sinks receive current records through default forwarding");
}

static void source_laziness_replacement_and_cancellation() {
    for (bool cancel : {false, true}) {
        Gate gate;
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto& resource = user_context->make<GateResource>(gate);
        user_context->insert_resource(*user_context, resource);
        auto& first = user_context->make<RecordSink>();
        user_context->insert_resource(*user_context, static_cast<SampleDataLogSink&>(first));
        const std::array<GeneratedSampleStep, 1> steps{step};
        auto& operation = [&]() -> SampleDataFuture& {
            String target("owned_long_domain_namespace::sample_data",
                          user_context->memory_resource());
            auto& pending = run_generated_sample_data(*user_context, {}, steps, target);
            target = "changed_after_construction";
            return pending;
        }();
        check(first.records.empty() && first.metadata_calls == 0, "Unpolled records are lazy");
        check(!operation.poll() && !operation.poll() && first.records.size() == 1 &&
                  first.records[0].target == "owned_long_domain_namespace::sample_data",
              "Pending execution owns the original target and emits start once");
        if (cancel) {
            operation.cancel();
            check(first.records.size() == 1, "Cancelled source-aware samples have no completion");
        } else {
            auto& second = user_context->make<RecordSink>();
            user_context->insert_resource(*user_context, static_cast<SampleDataLogSink&>(second));
            gate.ready = true;
            check(operation.poll() && second.records.size() == 1 && first.records.size() == 1 &&
                      second.records[0].target == "owned_long_domain_namespace::sample_data",
                  "Replacement receives only the later completion with the same owned target");
        }
        user_context.reset();
        check(global.live_user_bytes() == 0 && gate.cancelled == (cancel ? 1u : 0u),
              "Source-aware child work finishes before Context storage is reclaimed");
    }
}

static void source_retention_and_failures() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& shared = global.make<RecordSink>();
    user_context->insert_resource(global, static_cast<SampleDataLogSink&>(shared));
    check(source_sample(*user_context, "retained::sample_data").poll(),
          "Global sink receives real records");
    auto& state = user_context->make<SampleDataState>(SampleDataPlan{}, "copied::sample_data");
    auto& copied = global.make<SampleDataState>(state);
    user_context.reset();
    check(shared.records.size() == 2 &&
              shared.records[0].memory_resource() == global.memory_resource() &&
              shared.records[0].target.get_allocator().resource() == global.memory_resource() &&
              shared.records[0].message.starts_with("Starting sample data") && copied.log_target &&
              copied.log_target->get_allocator().resource() == global.memory_resource() &&
              *copied.log_target == "copied::sample_data" && global.live_user_bytes() == 0,
          "Explicit allocator copies retain complete records and state after User deletion");
    for (bool enabled_failure : {false, true}) {
        auto next_user_context = global.make_user_context();
        auto& sink = next_user_context->make<RecordSink>();
        sink.fail_enabled = enabled_failure;
        sink.fail_record = !enabled_failure;
        next_user_context->insert_resource(*next_user_context,
                                           static_cast<SampleDataLogSink&>(sink));
        auto& operation = source_sample(*next_user_context, "failed::sample_data");
        bool rejected = false;
        try {
            (void)operation.poll();
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        check(rejected && operation.status() == AsyncStatus::Failed && sink.records.empty(),
              "Metadata/record exceptions fail the operation without completion");
        next_user_context.reset();
        check(global.live_user_bytes() == 0, "Failed source-aware callbacks release User storage");
    }
    auto next_user_context = global.make_user_context();
    Gate gate;
    gate.ready = true;
    gate.fail = true;
    auto& resource = next_user_context->make<GateResource>(gate);
    next_user_context->insert_resource(*next_user_context, resource);
    auto& sink = next_user_context->make<RecordSink>();
    next_user_context->insert_resource(*next_user_context, static_cast<SampleDataLogSink&>(sink));
    const std::array<GeneratedSampleStep, 1> steps{step};
    const auto& result =
        run_generated_sample_data(*next_user_context, {}, steps, "step::sample_data").wait();
    check(!result && sink.records.size() == 1,
          "Failed child execution never emits successful completion");
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Failed child resources close before their external gate");
}

static void lazy_and_replacement() {
    Gate gate;
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& resource = user_context->make<GateResource>(gate);
    user_context->insert_resource(*user_context, resource);
    auto& first = user_context->make<Sink>();
    register_sink(*user_context, first);
    const std::array<GeneratedSampleStep, 1> steps{step};
    auto& operation = run_generated_sample_data(*user_context, {}, steps);
    check(first.messages.empty(), "Unpolled samples emit no progress");
    check(!operation.poll() && !operation.poll() && first.messages.size() == 1,
          "Pending re-polls do not duplicate start");
    auto& second = user_context->make<Sink>();
    register_sink(*user_context, second);
    gate.ready = true;
    check(operation.poll() && second.messages.size() == 1 && first.messages.size() == 1,
          "Resource replacement receives only later completion");
    check(
        second.messages[0] ==
            "Sample data generation completed successfully. Generated: 0 tables, Skipped: 0 tables.",
        "Completion retains source report counts");
}

static void cancellation_and_deletion() {
    for (bool explicit_cancel : {false, true}) {
        Gate gate;
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto& resource = user_context->make<GateResource>(gate);
        user_context->insert_resource(*user_context, resource);
        auto& sink = user_context->make<Sink>();
        register_sink(*user_context, sink);
        const std::array<GeneratedSampleStep, 1> steps{step};
        auto& operation = run_generated_sample_data(*user_context, {}, steps);
        check(!operation.poll() && sink.messages.size() == 1,
              "Pending operation records only start");
        if (explicit_cancel) {
            operation.cancel();
            check(sink.messages.size() == 1, "Cancellation emits no successful completion");
        }
        user_context.reset();
        check(gate.cancelled == 1 && global.live_user_bytes() == 0,
              "Deleting Context cancels child before reclamation");
    }
}

static void missing_disabled_and_exceptions() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    check(empty_sample(*user_context).poll(), "Missing sink permits sample execution");
    auto& disabled = user_context->make<Sink>(false);
    register_sink(*user_context, disabled);
    check(empty_sample(*user_context).poll() && disabled.messages.empty(),
          "Disabled sink permits execution without delivery");
    auto& throwing = user_context->make<Sink>(true, true);
    register_sink(*user_context, throwing);
    const std::array<GeneratedSampleStep, 0> steps{};
    auto& operation = run_generated_sample_data(*user_context, {}, steps);
    bool rejected = false;
    try {
        (void)operation.poll();
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    check(rejected && operation.status() == AsyncStatus::Failed,
          "Sink exceptions propagate without fake completion");
    user_context.reset();
    check(global.live_user_bytes() == 0, "Throwing sink leaves callback registrations detachable");
}

static void owner_and_expired_resource() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& shared = global.make<Sink>();
    user_context->insert_resource(global, static_cast<SampleDataLogSink&>(shared));
    check(empty_sample(*user_context).poll(), "Global-owned sink permits execution");
    user_context.reset();
    check(shared.messages.size() == 2 && shared.messages[0].starts_with("Starting sample data") &&
              global.live_user_bytes() == 0,
          "Global sink retains an explicit owner-domain copy after User deletion");
    auto next_user_context = global.make_user_context();
    auto reference = next_user_context->make_ref<Sink>();
    register_sink(*next_user_context, next_user_context->get(reference));
    next_user_context->destroy(reference);
    bool rejected = false;
    try {
        (void)empty_sample(*next_user_context).poll();
    } catch (const std::exception&) {
        rejected = true;
    }
    check(rejected, "Expired resource rejects before callback dereference");
    GlobalContext foreign_global;
    auto& foreign = foreign_global.make<Sink>();
    rejected = false;
    try {
        next_user_context->insert_resource(foreign_global,
                                           static_cast<SampleDataLogSink&>(foreign));
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "Unrelated Global resource cannot be registered");
}

int main(int argc, char** argv) {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    if (argc > 1) {
        std::set_terminate([] {
            std::_Exit(86);
        });
        GlobalContext global;
        auto user_context = global.make_user_context();
        if (std::string_view(argv[1]) == "metadata_close" ||
            std::string_view(argv[1]) == "record_close") {
            auto& sink = user_context->make<RecordSink>();
            sink.close_enabled = std::string_view(argv[1]) == "metadata_close";
            sink.close_record = !sink.close_enabled;
            user_context->insert_resource(*user_context, static_cast<SampleDataLogSink&>(sink));
            (void)source_sample(*user_context, "guarded::sample_data").poll();
            return 5;
        }
        auto& sink = user_context->make<Sink>(true, false, true);
        register_sink(*user_context, sink);
        (void)empty_sample(*user_context).poll();
        return 4;
    }
    try {
        lazy_and_replacement();
        cancellation_and_deletion();
        missing_disabled_and_exceptions();
        owner_and_expired_resource();
        source_filtering_and_legacy_delivery();
        source_laziness_replacement_and_cancellation();
        source_retention_and_failures();
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
