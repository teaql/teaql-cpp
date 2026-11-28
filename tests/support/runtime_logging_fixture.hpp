#pragma once
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <cstdlib>
#include <filesystem>

namespace teaql::test {
// Isolate legacy LogManager configuration from eager Context logger assembly.
// The fixture owns its temporary destination; the application owns the logger.
class RuntimeLoggingFixture {
public:
    explicit RuntimeLoggingFixture(GlobalContext& global)
        : global_(global), directory_((std::filesystem::temp_directory_path() /
                                       "teaql_legacy_context_logging_XXXXXX")
                                          .string()) {
        if (!::mkdtemp(directory_.data())) {
            throw std::runtime_error("Cannot create the owned logging fixture directory");
        }
        try {
            auto memory = global_.memory_resource();
            RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
            options.working_directory.emplace(directory_, memory);
            options.environment.emplace(memory);
            options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory),
                                         String("runtime.log", memory));
            logger_ = &global_.make_resource<RuntimeLogger>(options);
        } catch (...) {
            cleanup();
            throw;
        }
    }

    RuntimeLoggingFixture(const RuntimeLoggingFixture&) = delete;
    RuntimeLoggingFixture& operator=(const RuntimeLoggingFixture&) = delete;

    ~RuntimeLoggingFixture() {
        cleanup();
    }

    std::unique_ptr<UserContext> make_user_context() {
        return global_.make_user_context(*logger_);
    }

private:
    GlobalContext& global_;
    std::string directory_;
    RuntimeLogger* logger_ = nullptr;

    void cleanup() noexcept {
        std::error_code error;
        std::filesystem::remove_all(directory_, error);
    }
};
}
