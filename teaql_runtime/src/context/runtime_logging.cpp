#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/runtime_logging.hpp>
#include <filesystem>

namespace teaql::detail {
struct RuntimeLoggerDefaults {
    using allocator_type = Allocator;

    struct Entry {
        using allocator_type = Allocator;
        String directory;
        RuntimeLoggingEnvironment environment;
        ResourceBorrow<const RuntimeLogger> logger;

        Entry(std::allocator_arg_t,
              Allocator allocator,
              const RuntimeLoggingOptions& options,
              RuntimeLogger& value)
            : directory(*options.working_directory, allocator.resource()),
              environment(*options.environment, allocator.resource()),
              logger(std::allocator_arg,
                     allocator,
                     static_cast<const RuntimeLogger&>(value),
                     resource_arena(value.memory_resource())) {}

        Entry(Entry&&) noexcept = default;

        Entry(std::allocator_arg_t, Allocator allocator, Entry&& other)
            : directory(std::move(other.directory), allocator.resource()),
              environment(std::move(other.environment), allocator.resource()),
              logger(std::allocator_arg, allocator, std::move(other.logger)) {}
    };

    Vector<Entry> entries;
    bool poisoned = false;

    RuntimeLoggerDefaults(std::allocator_arg_t, Allocator allocator)
        : entries(allocator.resource()) {}
};
}

namespace teaql {
RuntimeLogger& GlobalContext::default_runtime_logger(Memory scratch) {
    memory_.check_thread();
    if (memory_.closed()) {
        throw std::logic_error("Default logger requires a live application Context");
    }
    try {
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(scratch));
        options.environment.emplace(detail::runtime_logging_environment(scratch));
        options.working_directory.emplace(std::filesystem::current_path().native(), scratch);
        if (!runtime_logger_defaults_) {
            runtime_logger_defaults_ = &make<detail::RuntimeLoggerDefaults>();
        }
        if (runtime_logger_defaults_->poisoned) {
            throw RuntimeLoggingError{};
        }
        try {
            for (auto& entry : runtime_logger_defaults_->entries) {
                if (entry.directory == *options.working_directory &&
                    entry.environment == *options.environment) {
                    return const_cast<RuntimeLogger&>(entry.logger.get());
                }
            }
            auto& logger = make_resource<RuntimeLogger>(options);
            runtime_logger_defaults_->entries.emplace_back(options, logger);
            return logger;
        } catch (...) {
            // Preserve the locked source's failed default-cache lock. Existing
            // logger borrows and explicit assembly do not consult this cache.
            runtime_logger_defaults_->poisoned = true;
            throw;
        }
    } catch (const RuntimeLoggingError&) {
        throw;
    } catch (const std::bad_alloc&) {
        detail::runtime_logging_failure(scratch, "teaql", "log_destination_unavailable");
        throw;
    } catch (...) {
        detail::runtime_logging_failure(scratch, "teaql", "log_destination_unavailable");
        throw RuntimeLoggingError{};
    }
}

void UserContext::initialize_runtime_logger(RuntimeLogger* injected,
                                            const RuntimeLoggingOptions* scoped_options) {
    auto& logger = injected         ? *injected
                   : scoped_options ? memory_.make_resource<RuntimeLogger>(*scoped_options)
                                    : global_.default_runtime_logger(&memory_);
    install_runtime_logger(logger.memory_resource(), logger);
}

void UserContext::install_runtime_logger(Memory origin, RuntimeLogger& logger) {
    auto registered = detail::ContextResources::entry(memory_, origin, logger);
    if (!registered.slot) {
        throw std::invalid_argument("Context logger must be a managed Context resource");
    }
    runtime_logger_.emplace(std::allocator_arg,
                            Allocator(&memory_),
                            static_cast<const RuntimeLogger&>(logger),
                            *registered.owner,
                            registered.slot);
}

const RuntimeLogger& UserContext::runtime_logger() const {
    ensure_open();
    return runtime_logger_->get();
}
}
