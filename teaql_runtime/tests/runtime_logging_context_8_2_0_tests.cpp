#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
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

template <class F>
void rejected(F&& callback) {
    bool failed = false;
    try {
        callback();
    } catch (const std::exception&) {
        failed = true;
    }
    check(failed, "A foreign, expired or invalid capability must be rejected");
}

unsigned records(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(bool(input), "A real log destination must exist");
    unsigned count = 0;
    char c;
    while (input.get(c)) {
        if (c == '\n') {
            ++count;
        }
    }
    check(input.eof(), "The complete destination must be readable");
    return count;
}

RuntimeLoggingOptions options(Memory memory, const fs::path& root, std::string_view endpoint) {
    RuntimeLoggingOptions result(std::allocator_arg, Allocator(memory));
    result.environment.emplace(memory);
    result.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory), String(endpoint, memory));
    result.working_directory.emplace(root.native(), memory);
    return result;
}

void defaults(const fs::path& root) {
    GlobalContext global;
    auto first_user_context = global.make_user_context();
    check(records(root / "default.log") == 1, "Startup happens before the first accessor");
    const auto* logger = &first_user_context->runtime_logger();
    auto second_user_context = global.make_user_context();
    check(logger == &second_user_context->runtime_logger() && records(root / "default.log") == 1,
          "One application reuses a frozen logger without another startup record");
    check(logger->memory_resource() == global.memory_resource(),
          "Defaults belong to Global lifetime");
    first_user_context->close();
    rejected([&] {
        first_user_context->runtime_logger();
    });
    check(&second_user_context->runtime_logger() == logger,
          "Closing a borrower does not close its Global logger");
    GlobalContext independent;
    auto independent_user_context = independent.make_user_context();
    check(&independent_user_context->runtime_logger() != logger &&
              records(root / "default.log") == 2,
          "Independent applications do not share a process singleton");
}

void keys(const fs::path& root) {
    GlobalContext global;
    auto first_user_context = global.make_user_context();
    const auto* original = &first_user_context->runtime_logger();
    setenv("TEAQL_LOG_ENDPOINT", "second.log", 1);
    auto second_user_context = global.make_user_context();
    check(&second_user_context->runtime_logger() != original && records(root / "second.log") == 1,
          "A changed environment creates another destination");
    check(first_user_context->runtime_logger().path->ends_with("default.log"),
          "Existing Context destinations do not follow later environment changes");
    setenv("TEAQL_LOG_ENDPOINT", "default.log", 1);
    auto restored_user_context = global.make_user_context();
    check(&restored_user_context->runtime_logger() == original,
          "Restored keys reuse the original logger");
    setenv("TEAQL_LOG_FORMAT", "json", 1);
    auto explicit_user_context = global.make_user_context();
    check(&explicit_user_context->runtime_logger() != original &&
              records(root / "default.log") == 2,
          "Absent and explicitly default-valued environment snapshots are distinct");
    unsetenv("TEAQL_LOG_FORMAT");
    fs::create_directory(root / "other");
    fs::current_path(root / "other");
    auto other_user_context = global.make_user_context();
    check(&other_user_context->runtime_logger() != original &&
              records(root / "other/default.log") == 1,
          "The current working directory participates in cache identity");
    fs::current_path(root);
    auto final_user_context = global.make_user_context();
    check(&final_user_context->runtime_logger() == original,
          "Restoring cwd also restores its cache entry");
}

void injected(const fs::path& root) {
    GlobalContext global;
    setenv("TEAQL_LOG_FORMAT", "debug", 1);
    auto configuration = options(global.memory_resource(), root, "injected.log");
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    auto user_context = global.make_user_context(logger);
    check(&user_context->runtime_logger() == &logger && records(root / "injected.log") == 1 &&
              !fs::exists(root / "default.log"),
          "Injected construction bypasses invalid defaults and emits no additional startup");
    GlobalContext foreign;
    auto foreign_options = options(foreign.memory_resource(), root, "foreign.log");
    auto& foreign_logger = foreign.make_resource<RuntimeLogger>(foreign_options);
    rejected([&] {
        global.make_user_context(foreign_logger);
    });
    auto next_user_context = global.make_user_context(logger);
    check(&next_user_context->runtime_logger() == &logger,
          "Rejected injection restores Context construction state");
    auto stack_options = options(global.memory_resource(), root, "stack.log");
    auto stack_logger = std::make_obj_using_allocator<RuntimeLogger>(
        Allocator(global.memory_resource()), stack_options);
    rejected([&] {
        user_context->set_runtime_logger(global, stack_logger);
    });
    check(&user_context->runtime_logger() == &logger,
          "Rejected replacement preserves the installed capability");
}

void scoped(const fs::path& root) {
    GlobalContext global;
    setenv("TEAQL_LOG_FORMAT", "debug", 1);
    auto setup = options(global.memory_resource(), root, "source.log");
    auto source_user_context = global.make_user_context(setup);
    auto& copied = source_user_context->make<RuntimeLoggingOptions>(
        options(source_user_context->memory_resource(), root, "scoped.log"));
    auto user_context = global.make_user_context(copied);
    check(user_context->runtime_logger().memory_resource() == user_context->memory_resource(),
          "Options construction creates a User-owned capability");
    rejected([&] {
        user_context->set_runtime_logger(
            *source_user_context,
            const_cast<RuntimeLogger&>(source_user_context->runtime_logger()));
    });
    source_user_context->close();
    auto memory = user_context->memory_resource();
    check(user_context->runtime_logger().write(
              memory, "INFO", "after.source.close", "Safe probe", Json(memory)),
          "A scoped logger cannot retain configuration from a sibling Context");
    {
        auto next_options = options(memory, root, "replacement.log");
        auto reference = user_context->make_resource_ref<RuntimeLogger>(next_options);
        auto& next_logger = user_context->get(reference);
        user_context->with_runtime_logger(*user_context, next_logger);
        check(&user_context->runtime_logger() == &next_logger,
              "Trusted same-User replacement is supported");
        user_context->destroy(reference);
        rejected([&] {
            user_context->runtime_logger();
        });
    }
    user_context->close();
    rejected([&] {
        user_context->runtime_logger();
    });
}

void failure(const fs::path& root) {
    GlobalContext global;
    setenv("TEAQL_LOG_FORMAT", "debug", 1);
    rejected([&] {
        global.make_user_context();
    });
    check(!fs::exists(root / "default.log"),
          "Invalid initialization performs no destination write");
    auto configuration = options(global.memory_resource(), root, "recovery.log");
    auto user_context = global.make_user_context(configuration);
    check(user_context->runtime_logger().memory_resource() == user_context->memory_resource(),
          "An unpublished failed Context must not keep the application live count or User memory");
    auto bad = options(global.memory_resource(), root, "missing.log");
    bad.log_format.emplace("invalid", global.memory_resource());
    rejected([&] {
        global.make_user_context(bad);
    });
    const auto surviving_bytes = global.live_user_bytes();
    MemoryLimits exhausted;
    exhausted.max_objects = 0;
    bool object_limit_preserved = false;
    try {
        global.make_user_context(exhausted, configuration);
    } catch (const MemoryLimitError& error) {
        object_limit_preserved = error.kind() == MemoryLimitError::Kind::Objects;
    }
    check(object_limit_preserved && global.live_user_bytes() == surviving_bytes,
          "Failed scoped construction preserves the typed allocation limit and reclaims its arena");
    check(global.live_user_bytes() > 0, "The independent surviving Context remains usable");
    user_context.reset();
    check(global.live_user_bytes() == 0,
          "All failed and successful User allocations are reclaimed");
}

void cache_poison(const fs::path& root) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    const auto* original = &user_context->runtime_logger();
    setenv("TEAQL_LOG_FORMAT", "human", 1);
    rejected([&] {
        global.make_user_context();
    });
    setenv("TEAQL_LOG_FORMAT", "json", 1);
    rejected([&] {
        global.make_user_context();
    });
    check(&user_context->runtime_logger() == original &&
              original->write(user_context->memory_resource(),
                              "INFO",
                              "existing.logger",
                              "Existing logger remains usable",
                              Json(user_context->memory_resource())),
          "A failed default cache cannot invalidate already bound loggers");
    auto injected_user_context = global.make_user_context(const_cast<RuntimeLogger&>(*original));
    check(&injected_user_context->runtime_logger() == original,
          "Explicit injection bypasses a failed default cache");
    auto configuration = options(global.memory_resource(), root, "explicit.log");
    auto scoped_user_context = global.make_user_context(configuration);
    check(scoped_user_context->runtime_logger().memory_resource() ==
              scoped_user_context->memory_resource(),
          "Explicit scoped options bypass a failed default cache");
    GlobalContext independent;
    auto independent_user_context = independent.make_user_context();
    check(&independent_user_context->runtime_logger() != original,
          "Failed cache state belongs to its explicit application domain");
}

void cache_growth(const fs::path& root) {
    std::string name(65536, 'n');
    setenv("TEAQL_DOMAIN", name.c_str(), 1);
    GlobalContext global;
    { auto user_context = global.make_user_context(); }
    auto before = global.allocation_stats();
    for (unsigned index = 0; index < 16; ++index) {
        auto user_context = global.make_user_context();
        check(user_context->runtime_logger().log_name.size() == name.size(),
              "Every hit reads the original owned snapshot");
    }
    auto after = global.allocation_stats();
    check(after.issued_objects == before.issued_objects &&
              after.live_bytes <= before.live_bytes + 131072,
          "Cache hits cannot retain per-request environment snapshots in Global storage");
    check(global.live_user_bytes() == 0 && records(root / "default.log") == 1,
          "Lookup scratch is reclaimed with each User and startup happens once");
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 3) {
            throw std::invalid_argument("A contract and owned root are required");
        }
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        std::string_view mode = argv[1];
        fs::path root = argv[2];
        if (mode == "defaults") {
            defaults(root);
        } else if (mode == "keys") {
            keys(root);
        } else if (mode == "injected") {
            injected(root);
        } else if (mode == "scoped") {
            scoped(root);
        } else if (mode == "failure") {
            failure(root);
        } else if (mode == "cache_growth") {
            cache_growth(root);
        } else if (mode == "cache_poison") {
            cache_poison(root);
        } else {
            throw std::invalid_argument("Unknown Context logging contract");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
