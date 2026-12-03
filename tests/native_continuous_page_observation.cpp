// A current regression, separate from sealed historical parity drivers.
#include "parity/teaql_runtime/queue_fixture.hpp"
#include <teaql/core/detail/query_debug.hpp>
#include <teaql/runtime/pagination.hpp>

using namespace original_runtime_queue;

int main() {
    try {
        Fixture fixture;
        auto& executor = fixture.user->make<QueueExecutor>();
        for (std::uint64_t id : {3, 4}) {
            executor.batches.emplace_back();
            executor.batches.back().emplace_back(
                record(fixture.owner,
                       {{"id", Value(fixture.owner, id)},
                        {"version", Value(fixture.owner, std::int64_t(1))},
                        {"name", Value(fixture.owner, "page-observation")}}));
        }
        fixture.user->insert_resource(*fixture.user, executor);
        auto bound = fixture.user->entity_data_service<QueueExecutor>("Order");
        check(bool(bound), "bind current pagination regression");
        SelectQuery cold(std::allocator_arg, Allocator(fixture.owner), "Order");
        cold.comment("Read a cold nonzero-offset page")
            .purpose("Verify fallback reason and the next cursor seek");
        cold.order_asc("id").page(2, 1).optimize_for_continuous_page_fetch_with("cold", 60);
        const auto& first = Access::fetch_all(bound.value().get(), cold).wait();
        check(first && first.value().size() == 1 && *first.value()[0].get("id")->try_u64() == 3,
              "cold fallback retains its exact row");
        auto missed = fixture.user->continuous_page_plan();
        check(missed && *missed == "OFFSET_FALLBACK:CACHE_MISS",
              "successful cursor put preserves CACHE_MISS instead of FIRST_PAGE");
        check(executor.queries.size() == 1 && executor.queries[0].slice &&
                  executor.queries[0].slice->offset == 2,
              "cold fallback retains nonzero SQL offset");
        SelectQuery next(std::allocator_arg, Allocator(fixture.owner), "Order");
        next.comment("Read the boundary established by the cold fallback")
            .purpose("Verify fallback reason and the next cursor seek");
        next.order_asc("id").page(3, 1).optimize_for_continuous_page_fetch_with("cold", 60);
        const auto& second = Access::fetch_all(bound.value().get(), next).wait();
        check(second && second.value().size() == 1 && *second.value()[0].get("id")->try_u64() == 4,
              "next seek retains its exact row");
        auto seek = fixture.user->continuous_page_plan();
        check(seek && *seek == "CURSOR_SEEK", "cold boundary still enables a seek");
        check(executor.queries.size() == 2 && executor.queries[1].slice &&
                  executor.queries[1].slice->offset == 0 && executor.queries[1].predicate,
              "next seek resets SQL offset and installs its predicate");
        auto predicate = detail::debug_expr(fixture.owner, *executor.queries[1].predicate);
        check(predicate.find("Gt") != String::npos && predicate.find("U64(3)") != String::npos,
              "next seek uses the exact cold-page boundary");
        std::cout << "Native continuous-page observation regression passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
