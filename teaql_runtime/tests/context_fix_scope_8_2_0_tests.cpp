#include <teaql/runtime/detail/graph_fix_scope.hpp>
#include <algorithm>
#include <iostream>

namespace {
using namespace teaql;

void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

class AdvancingClock final : public BusinessClock {
public:
    explicit AdvancingClock(std::int64_t first) : next(first) {}

    UtcDateTime business_time() const override {
        ++calls;
        auto millis = next++;
        auto seconds = millis / 1000;
        auto remainder = millis % 1000;
        if (remainder < 0) {
            --seconds;
            remainder += 1000;
        }
        return *UtcDateTime::from_timestamp(seconds, std::uint32_t(remainder) * 1'000'000);
    }

    mutable std::int64_t next;
    mutable std::size_t calls = 0;
};

AdvancingClock& clock(UserContext& user_context, std::int64_t first) {
    auto& value = user_context.make_resource<AdvancingClock>(first);
    user_context.set_business_clock(user_context, value);
    return value;
}

FixEvidence evidence(Memory memory, std::string_view entity) {
    return FixEvidence(std::allocator_arg,
                       Allocator(memory),
                       entity,
                       "created_at",
                       FixEvidenceSource::Clock,
                       "businessClock");
}

class ObservingChecker final : public Checker {
public:
    using allocator_type = Allocator;

    ObservingChecker(std::allocator_arg_t, Allocator allocator) : times(allocator.resource()) {}

    std::string_view entity() const override {
        return "Probe";
    }

    void check_and_fix(const UserContext& user_context,
                       EntityValues&,
                       const ObjectLocation& location,
                       CheckResults& results) const override {
        times.push_back(user_context.fix_time());
        user_context.record_fix_evidence(evidence(user_context.memory_resource(), "Probe"));
        if (throw_exception) {
            throw std::runtime_error("scope failure marker");
        }
        if (nested_context) {
            EntityValues child(std::allocator_arg, Allocator(nested_context->memory_resource()));
            auto result = nested_context->check_and_fix_values("Probe", child);
            require(bool(result), "Nested Context checker completes");
        }
        times.push_back(user_context.fix_time());
        if (reject) {
            results.emplace_back(CheckRule::InvalidType, location);
        }
    }

    mutable Vector<Timestamp> times;
    const UserContext* nested_context = nullptr;
    bool reject = false;
    bool throw_exception = false;
};

ObservingChecker& checker(UserContext& user_context) {
    auto& value = user_context.make<ObservingChecker>();
    auto& registry = user_context.make<InMemoryCheckerRegistry>();
    registry.register_checker(user_context, value);
    user_context.set_checker_registry(user_context, registry);
    return value;
}

struct Notes {
    using allocator_type = Allocator;

    explicit Notes(std::allocator_arg_t, Allocator allocator) : times(allocator.resource()) {
        times.reserve(32);
    }

    Vector<Timestamp> times;
    std::size_t cancellations = 0;
};

struct Child {
    using allocator_type = Allocator;

    Child(std::allocator_arg_t, Allocator, const UserContext& user_context, Notes& notes)
        : user_context(user_context), notes(notes) {}

    std::optional<int> poll(WakeSignal&) {
        notes.times.push_back(user_context.fix_time());
        user_context.record_fix_evidence(evidence(user_context.memory_resource(), "Graph"));
        if (nested) {
            (void)nested->poll();
        }
        notes.times.push_back(user_context.fix_time());
        return ready ? std::optional<int>(7) : std::nullopt;
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {
        ++notes.cancellations;
        notes.times.push_back(user_context.fix_time());
        if (nested) {
            nested->cancel();
        }
    }

    const UserContext& user_context;
    Notes& notes;
    bool ready = false;
    AsyncOperation<int>* nested = nullptr;
};

void business_clock() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& source = clock(*user_context, -1);
    require(user_context->fix_time() == Timestamp(-1) && user_context->fix_time() == Timestamp(0) &&
                source.calls == 2,
            "Unscoped Fix reads the installed business clock with signed millisecond precision");
}

void standalone() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& source = clock(*user_context, 1000);
    auto& observer = checker(*user_context);
    EntityValues values(std::allocator_arg, Allocator(user_context->memory_resource()));
    require(bool(user_context->check_and_fix_values("Probe", values)), "Standalone checker runs");
    require(observer.times == Vector<Timestamp>({Timestamp(1000), Timestamp(1000)},
                                                user_context->memory_resource()) &&
                source.calls == 1,
            "One standalone checker captures one business time for all Fix reads");
    auto first = user_context->last_fix_evidence();
    require(first.size() == 1 && first.front().entity_type == "Probe",
            "Standalone completion publishes its own evidence");
    require(user_context->fix_time() == Timestamp(1001),
            "Standalone scope is restored after return");
}

void context_isolation() {
    GlobalContext global;
    auto first_user_context = global.make_user_context();
    auto second_user_context = global.make_user_context();
    auto& first_clock = clock(*first_user_context, 1000);
    auto& second_clock = clock(*second_user_context, 9000);
    auto& first_checker = checker(*first_user_context);
    auto& second_checker = checker(*second_user_context);
    first_checker.nested_context = second_user_context.get();
    EntityValues values(std::allocator_arg, Allocator(first_user_context->memory_resource()));
    require(bool(first_user_context->check_and_fix_values("Probe", values)), "Nested check runs");
    require(first_clock.calls == 1 && second_clock.calls == 1 &&
                first_checker.times[0] == Timestamp(1000) &&
                first_checker.times[1] == Timestamp(1000) &&
                second_checker.times[0] == Timestamp(9000) &&
                second_checker.times[1] == Timestamp(9000),
            "Contexts never inherit each other's Fix clock snapshots");
    require(first_user_context->last_fix_evidence().size() == 1 &&
                second_user_context->last_fix_evidence().size() == 1,
            "Nested standalone calls have independent evidence collectors");
}

void graph_context_isolation() {
    GlobalContext global;
    auto first_user_context = global.make_user_context();
    auto second_user_context = global.make_user_context();
    auto& second_clock = clock(*second_user_context, 9000);
    auto& second_checker = checker(*second_user_context);
    auto& state = first_user_context->make<detail::GraphFixState>(Timestamp(1000));
    {
        detail::GraphFixActivation active(*first_user_context, state);
        require(first_user_context->fix_time() == Timestamp(1000),
                "Owning graph snapshot is active");
        second_user_context->record_fix_evidence(
            evidence(second_user_context->memory_resource(), "Ignored"));
        require(state.evidence.empty(), "Unscoped sibling evidence cannot enter another graph");
        EntityValues values(std::allocator_arg, Allocator(second_user_context->memory_resource()));
        require(bool(second_user_context->check_and_fix_values("Probe", values)),
                "Sibling check runs");
        require(second_clock.calls == 1 && second_checker.times[0] == Timestamp(9000) &&
                    second_user_context->last_fix_evidence().size() == 1 && state.evidence.empty(),
                "Standalone sibling checks publish separately from the active graph");
        first_user_context->record_fix_evidence(
            evidence(first_user_context->memory_resource(), "Root"));
        require(state.evidence.size() == 1 && first_user_context->fix_time() == Timestamp(1000),
                "Returning from another Context restores the owning graph");
    }
}

void first_poll() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& source = clock(*user_context, 1000);
    auto& notes = global.make<Notes>();
    auto& child_state = user_context->make<Child>(*user_context, notes);
    auto& child = user_context->make_resource<AsyncOperation<int>>(child_state);
    auto& operation = detail::with_graph_fix_scope(*user_context, child);
    require(source.calls == 0, "Creating a graph operation does not sample the clock");
    (void)user_context->business_time();
    require(!operation.poll() && notes.times.size() == 2 && notes.times[0] == Timestamp(1001) &&
                notes.times[1] == Timestamp(1001) && source.calls == 2,
            "Graph first poll captures the current business clock once");
    (void)user_context->business_time();
    require(!operation.poll() && notes.times[2] == Timestamp(1001) && source.calls == 3,
            "Subsequent pending polls retain the captured graph time");
    operation.cancel();
    require(notes.cancellations == 1 && notes.times.back() == Timestamp(1001) &&
                user_context->last_fix_evidence().empty(),
            "Cancellation runs under the graph snapshot without publishing partial evidence");
    require(user_context->fix_time() == Timestamp(1003),
            "Cancellation restores unscoped business time");
}

void nested_graph() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& source = clock(*user_context, 1000);
    auto& outer_notes = global.make<Notes>();
    auto& inner_notes = global.make<Notes>();
    auto& inner_state = user_context->make<Child>(*user_context, inner_notes);
    inner_state.ready = true;
    auto& inner_child = user_context->make_resource<AsyncOperation<int>>(inner_state);
    auto& inner = detail::with_graph_fix_scope(*user_context, inner_child);
    auto& outer_state = user_context->make<Child>(*user_context, outer_notes);
    outer_state.ready = true;
    outer_state.nested = &inner;
    auto& outer_child = user_context->make_resource<AsyncOperation<int>>(outer_state);
    auto& outer = detail::with_graph_fix_scope(*user_context, outer_child);
    require(outer.poll() && outer_notes.times[0] == Timestamp(1000) &&
                outer_notes.times[1] == Timestamp(1000) &&
                inner_notes.times[0] == Timestamp(1001) &&
                inner_notes.times[1] == Timestamp(1001) && source.calls == 2,
            "New graphs in one Context receive independent snapshots and restore their parents");
    require(user_context->last_fix_evidence().size() == 1,
            "Outer completion replaces the inner graph's last evidence without merging collectors");
}

void failure_restoration() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& source = clock(*user_context, 1000);
    auto& observer = checker(*user_context);
    observer.reject = true;
    EntityValues values(std::allocator_arg, Allocator(user_context->memory_resource()));
    auto rejected = user_context->check_and_fix_values("Probe", values);
    require(!rejected && source.calls == 1 && user_context->last_fix_evidence().size() == 1,
            "A returned checker finding retains completed Fix evidence");
    auto previous = user_context->last_fix_evidence();
    observer.throw_exception = true;
    bool thrown = false;
    try {
        (void)user_context->check_and_fix_values("Probe", values);
    } catch (const std::runtime_error&) {
        thrown = true;
    }
    require(thrown && source.calls == 2 && user_context->last_fix_evidence() == previous &&
                user_context->fix_time() == Timestamp(1002),
            "Exceptions restore the activation and preserve the last completed evidence");
}

void close_and_retention() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    clock(*user_context, 1000);
    checker(*user_context);
    EntityValues values(std::allocator_arg, Allocator(user_context->memory_resource()));
    require(bool(user_context->check_and_fix_values("Probe", values)), "Retention fixture runs");
    auto& retained = global.make<Vector<FixEvidence>>(user_context->last_fix_evidence());
    auto& notes = global.make<Notes>();
    auto& child_state = user_context->make<Child>(*user_context, notes);
    auto& child = user_context->make_resource<AsyncOperation<int>>(child_state);
    auto& operation = detail::with_graph_fix_scope(*user_context, child);
    require(!operation.poll(), "Closing fixture has an in-flight graph");
    user_context->close();
    require(
        notes.cancellations == 1 && notes.times.back() == Timestamp(1001) && retained.size() == 1 &&
            retained.front().entity_type == "Probe" &&
            retained.front().memory_resource() == global.memory_resource() &&
            user_context->allocation_stats().live_bytes == 0,
        "Close waits for scoped cancellation, reclaims User blocks and retains explicit Global copies");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        require(argc == 2, "Specify one Context Fix scope contract");
        const auto contract = std::string_view(argv[1]);
        if (contract == "business_clock") {
            business_clock();
        } else if (contract == "standalone") {
            standalone();
        } else if (contract == "context_isolation") {
            context_isolation();
        } else if (contract == "graph_context_isolation") {
            graph_context_isolation();
        } else if (contract == "first_poll") {
            first_poll();
        } else if (contract == "nested_graph") {
            nested_graph();
        } else if (contract == "failure_restoration") {
            failure_restoration();
        } else if (contract == "close_and_retention") {
            close_and_retention();
        } else {
            throw std::invalid_argument("Unknown Context Fix scope contract");
        }
        std::cout << "Rust 8.2.0 Context Fix scope passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
