#include <teaql/runtime/detail/runtime_logging.hpp>
#include <teaql/memory/arena.hpp>

namespace teaql {
namespace {
void validate_text(std::string_view text) {
    // Rust String cannot contain invalid UTF-8. Post-construction assignment
    // otherwise retains its public-field behavior, including controls/unknown
    // formats; presentation/output still apply their own contracts.
    for (std::size_t offset = 0; offset < text.size();) {
        detail::runtime_log_codepoint(text, offset);
    }
}
}

std::unique_lock<std::shared_mutex> RuntimeLogger::configuration_access() {
    auto* arena = dynamic_cast<Arena*>(memory_);
    if (!arena) {
        throw std::logic_error("Logger configuration requires its owning Context");
    }
    arena->check_thread();
    if (arena->closed() || arena->closing()) {
        throw std::logic_error("Logger configuration requires a live Context");
    }
    std::unique_lock guard(configuration_gate_, std::try_to_lock);
    if (!guard.owns_lock()) {
        throw std::logic_error("Logger configuration requires exclusive access");
    }
    return guard;
}

void RuntimeLogger::set_log_name(std::string_view value) {
    auto guard = configuration_access();
    validate_text(value);
    String owned(value, memory_);
    log_name_.swap(owned);
}

void RuntimeLogger::set_log_format(std::string_view value) {
    auto guard = configuration_access();
    validate_text(value);
    String owned(value, memory_);
    log_format_.swap(owned);
}

void RuntimeLogger::set_path(std::optional<std::string_view> value) {
    auto guard = configuration_access();
    if (value) {
        String owned(*value, memory_);
        if (path_) {
            path_->swap(owned);
        } else {
            path_.emplace(std::move(owned));
        }
    } else {
        path_.reset();
    }
}

void RuntimeLogger::set_max_size(std::uint64_t value) {
    auto guard = configuration_access();
    max_size_ = value;
}

void RuntimeLogger::set_max_files(std::uint32_t value) {
    auto guard = configuration_access();
    max_files_ = value;
}
}
