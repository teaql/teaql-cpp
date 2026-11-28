#include <cpp_native_metadata.hpp>
#include <teaql/runtime/detail/query_execution_publication.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Model>
using Query = EntityQuery<Model, cpp_native_metadata::DataServiceExecutor>;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

struct Control {
    bool ready = false;
    unsigned starts = 0, stops = 0;
    WakeSignal* wake = nullptr;
};

struct PendingWork {
    using allocator_type = Allocator;
    Control& control;

    PendingWork(std::allocator_arg_t, Allocator, Control& control) : control(control) {}

    std::optional<std::uint64_t> poll(WakeSignal& wake) {
        control.wake = &wake;
        if (!control.ready) {
            return {};
        }
        return 42;
    }

    void finish_and_wait() noexcept {
        ++control.stops;
        control.wake = nullptr;
    }

    void cancel_and_wait() noexcept {
        finish_and_wait();
    }
};

void deferred_owner() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    std::array<Ref<Control>, 4> controls;
    for (std::size_t mode = 0; mode < controls.size(); ++mode) {
        auto reference = user_context->make_global<Control>();
        controls[mode] = reference;
        auto factory = [binding = ContextBinding(*user_context), reference]() -> auto& {
            auto& user_context = binding.get();
            auto& control = user_context.get(reference);
            auto& operation =
                make_operation<std::uint64_t, PendingWork>(user_context.memory_resource(), control);
            ++control.starts;
            return operation;
        };
        auto& operation =
            detail::defer_published_query<std::uint64_t>(user_context->memory_resource(), factory);
        auto& control = user_context->get(reference);
        check(control.starts == 0, "Creating deferred work does not invoke its factory");
        if (mode == 0) {
            operation.cancel();
            check(control.starts == 0 && control.stops == 0,
                  "Unpolled cancellation starts no business work");
            continue;
        }
        check(operation.poll() == nullptr && control.starts == 1 && control.wake &&
                  control.wake->forwards_to(operation.wake_signal()),
              "Pending work starts once and forwards its wake signal");
        auto* child_wake = control.wake;
        auto ticket = operation.wake_signal().ticket();
        child_wake->notify();
        check(operation.wake_signal().ticket() != ticket,
              "Child completion wakes the outer operation");
        if (mode == 1) {
            control.ready = true;
            check(operation.wait() == 42 && control.starts == 1 && control.stops == 1,
                  "Completion consumes the child result and stops it exactly once");
            check(!child_wake->forwards_to(operation.wake_signal()),
                  "Completed work detaches wake forwarding");
        } else if (mode == 2) {
            operation.cancel();
            check(control.stops == 1 && !control.wake &&
                      !child_wake->forwards_to(operation.wake_signal()),
                  "Pending cancellation quiesces work and detaches the outer signal");
            ticket = operation.wake_signal().ticket();
            child_wake->notify();
            check(operation.wake_signal().ticket() == ticket,
                  "A detached late wake cannot reach the outer operation");
        }
    }
    user_context.reset();
    auto next_user_context = global.make_user_context();
    for (std::size_t index = 0; index < controls.size(); ++index) {
        const auto& control =
            next_user_context->get(next_user_context->rebind_global(controls[index]));
        check(control.starts == (index == 0 ? 0u : 1u) && control.stops == (index == 0 ? 0u : 1u) &&
                  !control.wake,
              "Context deletion stops every initialized child exactly once");
    }
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Deferred work retains no User arena blocks");
}

void global_publication() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    module(*user_context).apply_to(*user_context);
    module(*next_user_context).apply_to(*next_user_context);
    auto source = Query<Enrollment>(*user_context).copyToGlobal(*user_context);
    String reason(8192, 'x', global.memory_resource());
    auto parent = source
                      .rollUpTo("school",
                                "school_id",
                                Query<School>(*user_context).copyToGlobal(*user_context),
                                "rollUpToSchool")
                      .comment("Global parent")
                      .limit(7)
                      .purpose(reason);
    auto before = source.selection();
    auto& cancelled = parent.executeForRows(*user_context);
    check(source.selection() == before, "A newly returned operation has not published purpose");
    cancelled.cancel();
    check(source.selection() == before,
          "Cancelling before polling leaves the last publication intact");
    const auto& result = parent.executeForOne(*user_context).wait();
    check(!result, "An unconfigured executor reports a runtime result");
    {
        auto after = source.selection();
        const auto& target = after.query_options.object_group_bys.front().query.query;
        check(target.slice && target.slice->limit == 1 && target.trace_chain.size() == 1 &&
                  target.trace_chain.front().kind == TraceKind::Purpose &&
                  target.trace_chain.front().comment == reason &&
                  target.trace_chain.front().comment.get_allocator().resource() ==
                      global.memory_resource(),
              "First poll publishes limit one and an owned Global purpose before lookup failure");
    }
    parent.comment("   ");
    auto invalid_before = source.selection();
    auto& invalid = parent.executeForRows(*user_context);
    check(source.selection() == invalid_before,
          "Invalid-comment validation is also deferred for linked execution");
    bool rejected = false;
    try {
        (void)invalid.wait();
    } catch (const std::invalid_argument& error) {
        rejected = std::string_view(error.what()) == "query comment must not be empty";
    }
    check(rejected && source.selection() == invalid_before,
          "Comment rejection precedes purpose publication and business work");
    parent.comment("Global parent");
    auto before_close = source.selection();
    (void)parent.executeForRows(*user_context);
    user_context.reset();
    {
        auto rebound = source.rebindGlobal(*next_user_context);
        check(rebound.selection() == before_close,
              "Context deletion cancels unpolled publication instead of executing it");
    }
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Global publication keeps no execution Context alive");
}

class FailingResource : public std::pmr::memory_resource {
public:
    bool fail = false;

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (fail) {
            throw std::bad_alloc();
        }
        return std::pmr::new_delete_resource()->allocate(bytes, alignment);
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

void failed_plan_publication(bool global_target) {
    FailingResource upstream;
    GlobalContext global(&upstream, 256);
    auto user_context = global.make_user_context(256);
    {
        auto memory = user_context->memory_resource();
        SelectQuery query(std::allocator_arg, Allocator(memory), "School");
        request::QuerySelection base(std::allocator_arg, Allocator(memory), query);
        auto publication = global_target
                               ? detail::QueryPublication::create_global(*user_context, base)
                               : detail::QueryPublication::create(*user_context, base);
        auto original = publication.base_selection();
        auto frozen = user_context->make_ref<detail::QueryDescription>("School");
        user_context->get(frozen).intent.assign(32768, 'x');
        auto reference = user_context->make_ref<detail::QueryExecutionPublication>(
            frozen, detail::QueryPublicationAccess::reference(publication), base, true);
        bool failed = false;
        for (std::size_t attempt = 0; attempt < 128 && !failed; ++attempt) {
            upstream.fail = true;
            try {
                user_context->get(reference).publish(*user_context,
                                                     user_context->get(frozen).intent);
            } catch (const std::bad_alloc&) {
                failed = true;
            }
            upstream.fail = false;
            if (!failed) {
                publication.publish(original);
            }
        }
        check(failed && publication.base_selection() == original,
              "Failed purpose/limit staging preserves the previous User or Global publication");
    }
    user_context.reset();
    check(global.live_user_bytes() == 0, "Failed plan publication retains no User blocks");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    deferred_owner();
    global_publication();
    failed_plan_publication(false);
    failed_plan_publication(true);
    std::cout << "Parent execution publication 8.2.0 passed\n";
}
