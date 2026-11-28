#include <teaql/runtime.hpp>
#include <teaql/runtime/runtime_id_debug.hpp>
#include <algorithm>
#include <array>
#include <barrier>
#include <iostream>
#include <limits>
#include <string_view>
#include <thread>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class FixedIdGenerator final : public InternalIdGenerator {
public:
    using allocator_type = Allocator;

    FixedIdGenerator(std::allocator_arg_t,
                     Allocator allocator,
                     std::uint64_t value,
                     bool fail = false)
        : resource_(allocator.resource()), value_(value), fail_(fail) {}

    Memory memory_resource() const noexcept {
        return resource_;
    }

    Result<std::uint64_t, RuntimeError> generate_id(Memory resource,
                                                    std::string_view) const override {
        using Output = Result<std::uint64_t, RuntimeError>;
        if (fail_) {
            return Output::err(resource,
                               RuntimeError::id_generation(resource, "configured ID failure"));
        }
        return Output::ok(resource, value_);
    }

private:
    Memory resource_;
    std::uint64_t value_;
    bool fail_;
};

void counter_boundaries() {
    GlobalContext global;
    auto user_context_owner = global.make_user_context();
    auto& user_context = *user_context_owner;
    auto resource = user_context.memory_resource();
    auto& counter = user_context.make<AtomicCounterIdGenerator>(UINT64_MAX - 1);
    auto last = counter.generate_id(resource, "Order");
    check(last && last.value() == UINT64_MAX, "The last nonzero u64 ID remains valid");
    for (unsigned attempt = 0; attempt != 3; ++attempt) {
        auto exhausted = counter.generate_id(resource, "Order");
        check(exhausted.is_err() && exhausted.error().kind() == RuntimeError::Kind::IdGeneration,
              "Exhaustion returns an ID-generation error on every attempt");
        check(exhausted.error().to_string(resource).find("internal ID counter exhausted") !=
                  String::npos,
              "Exhaustion retains the source diagnostic");
        auto floor = counter.ensure_floor(resource, "Other", 1);
        check(floor.is_ok(), "A lower reservation floor does not reset the counter");
    }
    auto diagnostic = debug_string(resource, counter);
    check(diagnostic == "AtomicCounterIdGenerator { counter: 18446744073709551615 }",
          "Failed generation leaves the exhausted counter unchanged");
    auto& already_exhausted = user_context.make<AtomicCounterIdGenerator>(UINT64_MAX);
    check(already_exhausted.generate_id(resource, "Order").is_err(),
          "An initially exhausted counter fails without wrapping");
}

void context_zero() {
    GlobalContext global;
    auto user_context_owner = global.make_user_context();
    auto& user_context = *user_context_owner;
    auto resource = user_context.memory_resource();
    auto zero = user_context.make_ref<FixedIdGenerator>(0);
    user_context.set_internal_id_generator(zero);
    auto raw = user_context.generate_id("Order");
    check(raw && raw.value() && *raw.value() == 0,
          "The low-level optional generator result remains observable");
    auto admitted = user_context.next_id("Order");
    check(admitted.is_err() && admitted.error().kind() == RuntimeError::Kind::IdGeneration,
          "Context admission rejects the reserved zero ID");
    check(admitted.error().to_string(resource).find("reserved zero ID for Order") != String::npos,
          "Zero-ID rejection identifies the requested model");
    auto fallback_owner = global.make_user_context();
    auto fallback = fallback_owner->next_id("Order");
    check(fallback && fallback.value() == 1001,
          "A configured zero does not consume an ID from the fallback generator");
}

void context_error() {
    GlobalContext global;
    auto user_context_owner = global.make_user_context();
    auto& user_context = *user_context_owner;
    auto resource = user_context.memory_resource();
    auto missing = user_context.generate_id("Order");
    check(missing && !missing.value(), "Missing optional ID configuration remains distinct");
    auto first = user_context.next_id("Order");
    check(first && first.value() == 1001, "Missing configuration uses the explicit Global owner");
    auto failed = user_context.make_ref<FixedIdGenerator>(7, true);
    user_context.set_internal_id_generator(failed);
    auto refused = user_context.next_id("Order");
    check(refused.is_err() && refused.error().kind() == RuntimeError::Kind::IdGeneration &&
              refused.error().to_string(resource).find("configured ID failure") != String::npos,
          "Configured failures propagate without fallback");
    auto next_owner = global.make_user_context();
    auto next = next_owner->next_id("Order");
    check(next && next.value() == 1002, "A configured failure leaves fallback state unchanged");
}

void concurrent_last_ids() {
    constexpr std::size_t workers = 6;
    constexpr std::size_t calls = 24;
    constexpr std::size_t remaining = 17;

    struct Observations {
        std::array<std::uint64_t, calls> values{};
        std::size_t successes = 0;
        std::size_t failures = 0;
        bool unexpected = false;
        std::exception_ptr exception;
    };

    GlobalContext global;
    auto& counter = global.make<AtomicCounterIdGenerator>(UINT64_MAX - remaining);
    std::array<Observations, workers> observations{};
    std::barrier start(static_cast<std::ptrdiff_t>(workers));
    {
        std::array<std::jthread, workers> threads;
        for (std::size_t worker = 0; worker != workers; ++worker) {
            threads[worker] = std::jthread([&, worker] {
                auto& result = observations[worker];
                start.arrive_and_wait();
                try {
                    GlobalContext worker_global;
                    auto user_context_owner = worker_global.make_user_context();
                    auto resource = user_context_owner->memory_resource();
                    for (std::size_t call = 0; call != calls; ++call) {
                        auto id = counter.generate_id(resource, "Order");
                        if (id) {
                            result.values[result.successes++] = id.value();
                        } else if (id.error().kind() == RuntimeError::Kind::IdGeneration) {
                            ++result.failures;
                        } else {
                            result.unexpected = true;
                        }
                    }
                } catch (...) {
                    result.exception = std::current_exception();
                }
            });
        }
    }
    std::array<std::uint64_t, workers * calls> values{};
    std::size_t count = 0;
    std::size_t failures = 0;
    for (const auto& result : observations) {
        if (result.exception) {
            std::rethrow_exception(result.exception);
        }
        check(!result.unexpected, "Concurrent exhaustion returns errors without exceptions");
        for (std::size_t i = 0; i != result.successes; ++i) {
            values[count++] = result.values[i];
        }
        failures += result.failures;
    }
    check(count == remaining && failures == workers * calls - remaining,
          "Exactly the remaining nonzero IDs can be allocated concurrently");
    std::sort(values.begin(), values.begin() + count);
    for (std::size_t i = 0; i != count; ++i) {
        check(values[i] == UINT64_MAX - remaining + i + 1,
              "Concurrent generation has no duplicate, missing or wrapped ID");
    }
    auto final_user_context = global.make_user_context();
    auto resource = final_user_context->memory_resource();
    check(counter.generate_id(resource, "Order").is_err(),
          "The exhausted state persists after concurrent work completes");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify exactly one ID admission contract");
        }
        const auto name = std::string_view(argv[1]);
        if (name == "counter_boundaries") {
            counter_boundaries();
        } else if (name == "context_zero") {
            context_zero();
        } else if (name == "context_error") {
            context_error();
        } else if (name == "concurrent_last_ids") {
            concurrent_last_ids();
        } else {
            throw std::invalid_argument("Unknown ID admission contract");
        }
        std::cout << "Rust 8.2.0 ID admission contract passed: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
