#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <charconv>
#include <iostream>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class FailingUpstream final : public std::pmr::memory_resource {
public:
    std::size_t attempts = 0;
    std::size_t live_bytes = 0;
    std::size_t live_blocks = 0;
    std::size_t fail_at = 0;
    bool fault_reached = false;

    void arm(std::size_t position) {
        attempts = 0;
        fail_at = position;
        fault_reached = false;
    }

    void disarm() noexcept {
        fail_at = 0;
    }

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (++attempts == fail_at) {
            fault_reached = true;
            throw std::bad_alloc{};
        }
        auto* value = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        live_bytes += bytes;
        ++live_blocks;
        return value;
    }

    void do_deallocate(void* value, std::size_t bytes, std::size_t alignment) override {
        if (live_bytes < bytes || live_blocks == 0) {
            std::terminate();
        }
        live_bytes -= bytes;
        --live_blocks;
        std::pmr::new_delete_resource()->deallocate(value, bytes, alignment);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

RuntimeLoggingOptions options(Memory memory) {
    RuntimeLoggingOptions result(std::allocator_arg, Allocator(memory));
    result.log_name.emplace("constructor_probe", memory);
    result.log_format.emplace("json", memory);
    result.environment.emplace(memory);
    result.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory), String("off", memory));
    return result;
}

template <class Visit>
void construct(unsigned mode,
               GlobalContext& global,
               RuntimeLogger& logger,
               const RuntimeLoggingOptions& configuration,
               MemoryLimits limits,
               Visit&& visit) {
    if (mode < 6) {
        std::unique_ptr<UserContext> user_context;
        switch (mode) {
        case 0:
            user_context = global.make_user_context(64);
            break;
        case 1:
            user_context = global.make_user_context(limits, 64);
            break;
        case 2:
            user_context = global.make_user_context(logger, 64);
            break;
        case 3:
            user_context = global.make_user_context(configuration, 64);
            break;
        case 4:
            user_context = global.make_user_context(limits, logger, 64);
            break;
        case 5:
            user_context = global.make_user_context(limits, configuration, 64);
            break;
        default:
            throw std::logic_error("Unreachable constructor selection");
        }
        visit(*user_context);
        return;
    }
    switch (mode) {
    case 6: {
        UserContext user_context(global, 64);
        visit(user_context);
        break;
    }
    case 7: {
        UserContext user_context(global, limits, 64);
        visit(user_context);
        break;
    }
    case 8: {
        UserContext user_context(global, logger, 64);
        visit(user_context);
        break;
    }
    case 9: {
        UserContext user_context(global, configuration, 64);
        visit(user_context);
        break;
    }
    case 10: {
        UserContext user_context(global, limits, logger, 64);
        visit(user_context);
        break;
    }
    case 11: {
        UserContext user_context(global, limits, configuration, 64);
        visit(user_context);
        break;
    }
    default:
        throw std::invalid_argument("Unknown constructor contract");
    }
}

struct AttemptResult {
    bool failed = false;
    bool fault_reached = false;
    std::size_t allocations = 0;
};

AttemptResult attempt(unsigned mode, std::size_t fail_at) {
    FailingUpstream upstream;
    AttemptResult result;
    bool failed = false, published = false;
    {
        GlobalContext global(&upstream, 64);
        auto configuration = options(global.memory_resource());
        auto& logger = global.make_resource<RuntimeLogger>(configuration);
        upstream.arm(fail_at);
        try {
            construct(mode,
                      global,
                      logger,
                      configuration,
                      global.limits().user,
                      [&](UserContext& user_context) {
                          published = true;
                          bool scoped = mode % 6 == 3 || mode % 6 == 5;
                          auto expected =
                              scoped ? user_context.memory_resource() : global.memory_resource();
                          check(user_context.runtime_logger().memory_resource() == expected,
                                "All constructor paths bind the declared logger lifetime");
                          if (mode % 6 == 2 || mode % 6 == 4) {
                              check(
                                  &user_context.runtime_logger() == &logger,
                                  "Injected constructors preserve the registered logger identity");
                          }
                      });
        } catch (const std::bad_alloc&) {
            failed = true;
        } catch (const RuntimeLoggingError&) {
            failed = true;
        }
        result = {failed, upstream.fault_reached, upstream.attempts};
        upstream.disarm();
        check(!failed || !published, "Failed construction never publishes a UserContext");
        check(global.live_user_bytes() == 0,
              "Failed or completed construction reclaims every User block");
        {
            auto next_user_context = global.make_user_context(logger, 64);
            check(
                &next_user_context->runtime_logger() == &logger,
                "Recovery uses an explicit logger even after a failed default-cache initialization");
        }
        check(global.live_user_bytes() == 0, "The recovery Context also releases every User block");
    }
    check(upstream.live_bytes == 0 && upstream.live_blocks == 0,
          "Global teardown returns every tracked block after constructor failure and recovery");
    return result;
}

void typed_limit(unsigned mode) {
    if (mode % 6 != 1 && mode % 6 != 4 && mode % 6 != 5) {
        return;
    }
    GlobalContext global;
    auto configuration = options(global.memory_resource());
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    MemoryLimits limits;
    limits.max_objects = 0;
    bool rejected = false, published = false;
    try {
        construct(mode, global, logger, configuration, limits, [&](UserContext& user_context) {
            published = true;
            check(mode % 6 != 5, "A scoped logger consumes a managed User object slot");
            try {
                (void)user_context.make<std::uint64_t>(7);
            } catch (const MemoryLimitError& error) {
                rejected = error.kind() == MemoryLimitError::Kind::Objects;
            }
            check(user_context.runtime_logger().memory_resource() == global.memory_resource(),
                  "Borrowing a Global logger does not consume a User object slot");
        });
    } catch (const MemoryLimitError& error) {
        rejected = error.kind() == MemoryLimitError::Kind::Objects;
    }
    check(
        rejected && published == (mode % 6 != 5) && global.live_user_bytes() == 0,
        "Object limits govern managed objects, while both constructor paths reclaim their arenas");
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "Select exactly one constructor contract");
        unsigned mode = 12;
        auto text = std::string_view(argv[1]);
        auto parsed = std::from_chars(text.data(), text.data() + text.size(), mode);
        check(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && mode < 12,
              "The constructor selection must be in 0..11");
        auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
        const auto baseline = attempt(mode, 0);
        check(!baseline.failed && !baseline.fault_reached,
              "Every constructor first succeeds without injected faults");
        const auto allocations = baseline.allocations;
        check(allocations > 0 && allocations < 128,
              "The complete constructor allocation sweep is bounded");
        std::size_t reached_faults = 0, unreached_faults = 0;
        for (std::size_t position = 1; position <= allocations; ++position) {
            const auto result = attempt(mode, position);
            if (result.fault_reached) {
                check(result.failed,
                      "Each executed constructor allocation fault must reject publication");
                check(result.allocations >= position,
                      "The selected upstream fault was actually reached");
                ++reached_faults;
            } else {
                // Fresh arenas need not make the same number of upstream block
                // requests. An unreached fault must be a successful construction.
                check(!result.failed && result.allocations < position,
                      "An unreached fault must remain beyond successful constructor allocation");
                ++unreached_faults;
            }
        }
        check(reached_faults > 0 && reached_faults + unreached_faults == allocations,
              "Every scheduled fault has an explicit, checked execution outcome");
        typed_limit(mode);
        std::pmr::set_default_resource(previous);
        std::cout << "Constructor " << mode << ": success, " << reached_faults
                  << " reached allocation faults, " << unreached_faults
                  << " unreached faults, recovery and complete block reclamation passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
