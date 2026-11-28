#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <semaphore>
#include <thread>

using namespace teaql;
namespace fs = std::filesystem;

namespace {
void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

RuntimeLoggingOptions
options(Memory memory, const fs::path& directory, std::string_view endpoint = "events.log") {
    RuntimeLoggingOptions result(std::allocator_arg, Allocator(memory));
    result.working_directory.emplace(directory.native(), memory);
    result.environment.emplace(memory);
    result.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory), String(endpoint, memory));
    return result;
}

void ownership(const fs::path& directory) {
    GlobalContext global;
    auto configuration = options(global.memory_resource(), directory, "stdout");
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        auto& name = user_context->make<String>(512, 'n');
        auto& format = user_context->make<String>("human");
        auto& path = user_context->make<String>((directory / "owned.log").native());
        logger.set_log_name(name);
        logger.set_log_format(format);
        logger.set_path(std::string_view(path));
        check(logger.log_name.get_allocator().resource() == global.memory_resource() &&
                  logger.log_format.get_allocator().resource() == global.memory_resource() &&
                  logger.path->get_allocator().resource() == global.memory_resource(),
              "Configuration updates must copy every string into the logger owner");
        check(memory != global.memory_resource(),
              "The source must be a different allocation domain");
    }
    auto next_user_context = global.make_user_context();
    auto memory = next_user_context->memory_resource();
    check(logger.log_name.size() == 512 && logger.log_format == "human" &&
              logger.write(memory, "INFO", "after.close", "Safe probe", Json(memory)),
          "Assigned strings must remain valid after their source Context closes");
    logger.set_log_name(logger.log_name);
    logger.set_log_format(logger.log_format);
    logger.set_path(std::string_view(*logger.path));
    check(logger.write(memory, "INFO", "after.alias", "Safe probe", Json(memory)),
          "An assignment may safely borrow the current configuration value");
    logger.set_max_size(std::numeric_limits<std::uint64_t>::max());
    logger.set_max_files(std::numeric_limits<std::uint32_t>::max());
    check(logger.max_size == std::numeric_limits<std::uint64_t>::max() &&
              logger.max_files == std::numeric_limits<std::uint32_t>::max(),
          "Direct public field assignment retains full unsigned ranges");
}

struct BlockingMemory final : std::pmr::memory_resource {
    std::binary_semaphore entered{0}, released{0};
    bool armed = false, signaled = false;

    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (armed) {
            armed = false;
            signaled = true;
            entered.release();
            released.acquire();
        }
        return std::pmr::new_delete_resource()->allocate(bytes, alignment);
    }

    void do_deallocate(void* value, std::size_t bytes, std::size_t alignment) override {
        std::pmr::new_delete_resource()->deallocate(value, bytes, alignment);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

void growth_overlap(const fs::path& directory) {
    GlobalContext global;
    auto configuration = options(global.memory_resource(), directory);
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    BlockingMemory upstream;
    bool written = false;
    std::exception_ptr failure;
    std::jthread worker([&] {
        try {
            GlobalContext scratch_context(&upstream);
            auto memory = scratch_context.memory_resource();
            auto fields = detail::model_json(memory);
            detail::model_put(fields, "text", String(65536, 's', memory));
            upstream.armed = true;
            written = logger.write(memory, "INFO", "held.write", "Safe probe", fields);
            if (!upstream.signaled) {
                upstream.entered.release();
            }
        } catch (...) {
            failure = std::current_exception();
            if (!upstream.signaled) {
                upstream.entered.release();
            }
        }
    });
    upstream.entered.acquire();
    bool rejected = false;
    try {
        logger.set_max_size(0);
    } catch (const std::logic_error&) {
        rejected = true;
    }
    upstream.released.release();
    worker.join();
    if (failure) {
        std::rethrow_exception(failure);
    }
    check(
        upstream.signaled && rejected && written && logger.max_size == 50 * 1024 * 1024,
        "A live write retains configuration during scratch growth and rejects overlapping mutation");
    logger.set_max_size(0);
    check(logger.max_size == 0, "Exclusive access becomes available after the writer finishes");
}

void thread(const fs::path& directory) {
    GlobalContext global;
    auto configuration = options(global.memory_resource(), directory);
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    bool rejected = false;
    std::jthread worker([&] {
        try {
            logger.set_log_name("OtherThread");
        } catch (const std::logic_error&) {
            rejected = true;
        }
    });
    worker.join();
    check(rejected && logger.log_name == "teaql", "Updates require the allocation owner's thread");
    logger.set_log_name("OwnerThread");
    check(logger.log_name == "OwnerThread",
          "The owner may still update after rejected foreign access");
}

void mutation_overlap(const fs::path& directory) {
    BlockingMemory upstream;
    GlobalContext global(&upstream);
    auto configuration = options(global.memory_resource(), directory);
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    auto user_context = global.make_user_context();
    auto& name = user_context->make<String>(65536, 'n');
    bool written = true;
    std::exception_ptr failure;
    std::jthread worker([&] {
        try {
            GlobalContext scratch_context;
            upstream.entered.acquire();
            auto memory = scratch_context.memory_resource();
            written = logger.write(memory, "INFO", "overlapping.write", "Safe probe", Json(memory));
        } catch (...) {
            failure = std::current_exception();
        }
        upstream.released.release();
    });
    upstream.armed = true;
    try {
        logger.set_log_name(name);
    } catch (...) {
        if (!upstream.signaled) {
            upstream.entered.release();
        }
        worker.join();
        throw;
    }
    if (!upstream.signaled) {
        upstream.entered.release();
    }
    worker.join();
    if (failure) {
        std::rethrow_exception(failure);
    }
    check(
        upstream.signaled && !written && logger.log_name.size() == 65536,
        "A write during native configuration allocation must fail without blocking or reading changing state");
    auto memory = user_context->memory_resource();
    check(logger.write(memory, "INFO", "after.mutation", "Safe probe", Json(memory)),
          "Normal output resumes after exclusive mutation releases its gate");
}

void text_nul(const fs::path& directory) {
    GlobalContext global;
    auto memory = global.memory_resource();
    auto configuration = options(memory, directory);
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    char invalid[] = {char(0xff)};
    for (bool name : {true, false}) {
        bool rejected = false;
        try {
            if (name) {
                logger.set_log_name(std::string_view(invalid, 1));
            } else {
                logger.set_log_format(std::string_view(invalid, 1));
            }
        } catch (const RuntimeLoggingError&) {
            rejected = true;
        }
        check(rejected && logger.log_name == "teaql" && logger.log_format == "json",
              "Invalid Rust String representations must preserve previous state");
    }
    auto victim = directory / "victim";
    {
        std::ofstream stream(victim, std::ios::binary);
        stream << "Retain this file";
        stream.close();
        check(bool(stream), "The protected fixture must be written");
    }
    auto native = victim.native();
    native.push_back('\0');
    native += "suffix";
    logger.set_path(std::string_view(native));
    check(!logger.write(memory, "INFO", "nul.path", "Safe probe", Json(memory)),
          "A NUL native path must reject output before passing a C string to fopen");
    std::ifstream stream(victim, std::ios::binary);
    std::string content{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    check(content == "Retain this file" && !fs::exists(directory / "victim.lock"),
          "A rejected NUL path must not truncate or lock the prefix filename");
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 3) {
            throw std::invalid_argument("A contract and owned directory are required");
        }
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        std::string_view contract = argv[1];
        if (contract == "ownership") {
            ownership(argv[2]);
        } else if (contract == "growth_overlap") {
            growth_overlap(argv[2]);
        } else if (contract == "thread") {
            thread(argv[2]);
        } else if (contract == "mutation_overlap") {
            mutation_overlap(argv[2]);
        } else if (contract == "text_nul") {
            text_nul(argv[2]);
        } else {
            throw std::invalid_argument("Unknown public reconfiguration contract");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
