#include <cpp_native_metadata.hpp>
#include <array>
#include <iostream>
#include <sqlite3.h>
#include <stdexcept>

using namespace teaql;
namespace domain = cpp_native_metadata;

static void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto r = user_context->memory_resource();
        auto executor = domain::setup(*user_context);
        auto& base = user_context->get(executor);
        auto* database = base.transport.connection().native_handle();
        check(sqlite3_exec(database,
                           "INSERT INTO school_data(id,platform,name,rank,version) "
                           "VALUES(11,1,'pending',1,1),(12,1,'pending',2,1)",
                           nullptr,
                           nullptr,
                           nullptr) == SQLITE_OK,
              "Seed the actual generated lifecycle fixture");
        auto request = [&](bool capture) {
            SelectQuery query(std::allocator_arg, Allocator(r), "School");
            query.project("id").comment("Observe pending provider work");
            query.purpose_text.emplace("Verify callback order and Context cancellation", r);
            auto parsed = QueryRequest::from_query(r, query, false, capture);
            check(bool(parsed), "Build the trusted lifecycle request");
            return std::move(parsed).value();
        };
        std::array<int, 8> order{};
        std::size_t calls = 0;
        int cancelled = 0;
        using Executor = domain::DataServiceExecutor;
        using Callback = Executor::QueryMetadataObserver;
        Callback first(std::allocator_arg, Allocator(r), [&](const ExecutionMetadata& metadata) {
            check(calls < order.size(), "Bound the observed callback sequence");
            order[calls++] = 1;
            if (metadata.sql_log.execution_outcome == SqlExecutionOutcome::Cancelled) {
                ++cancelled;
            }
        });
        auto& observed = user_context->make<Executor>(base.with_query_metadata_observer(first));
        auto upstream = [&] {
            return ExecutionObserver(std::allocator_arg, Allocator(r), [&](ExecutionMetadata) {
                check(calls < order.size(), "Bound upstream observations");
                order[calls++] = 2;
            });
        };
        auto& held = base.query_stream(r, request(false), 1);
        check(held.wait_next() != nullptr, "Hold the actual SQLite transaction lease");
        auto& pending = observed.query_observed(r, request(true), upstream());
        check(!pending.poll() && calls == 0, "Provider contention leaves observed work pending");
        Callback second(std::allocator_arg, Allocator(r), [&](const ExecutionMetadata&) {
            check(calls < order.size(), "Bound replacement observations");
            order[calls++] = 3;
        });
        auto& replacement =
            user_context->make<Executor>(observed.with_query_metadata_observer(second));
        pending.cancel();
        check(calls == 2 && order[0] == 1 && order[1] == 2 && cancelled == 1,
              "Pending cancellation calls the frozen persistent observer before upstream");
        held.cancel();
        check(bool(observed.query(r, request(false)).wait()) && calls == 3 && order[2] == 1,
              "Cancellation releases provider work and preserves the first executor choice");
        check(bool(replacement.query(r, request(false)).wait()) && calls == 4 && order[3] == 3,
              "A configured clone retains its independent observer after pending work");
        auto& next_held = base.query_stream(r, request(false), 1);
        check(next_held.wait_next() != nullptr, "Reopen the real SQLite lease");
        auto& close_pending = observed.query_observed(r, request(true), upstream());
        check(!close_pending.poll(), "Leave actual provider work pending at Context close");
        user_context->close();
        check(calls == 6 && order[4] == 1 && order[5] == 2 && cancelled == 2,
              "Context close cancels and observes pending work before callback reclamation");
        check(global.live_user_bytes() == 0, "Context close returns every User arena block");
        std::cout << "Metadata observer lifecycle passed\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
