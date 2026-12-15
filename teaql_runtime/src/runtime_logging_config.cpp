#include <teaql/runtime/detail/runtime_logging.hpp>
#include <teaql/core/detail/text.hpp>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <limits>

namespace teaql {
RuntimeLoggingOptions::RuntimeLoggingOptions(std::allocator_arg_t, Allocator allocator)
    : model_names(allocator.resource()) {}

RuntimeLoggingOptions::RuntimeLoggingOptions(std::allocator_arg_t,
                                             Allocator allocator,
                                             const RuntimeLoggingOptions& other)
    : log_name(detail::clone_in(allocator.resource(), other.log_name)),
      log_format(detail::clone_in(allocator.resource(), other.log_format)),
      working_directory(detail::clone_in(allocator.resource(), other.working_directory)),
      model_names(other.model_names, allocator.resource()),
      environment(detail::clone_in(allocator.resource(), other.environment)) {}

RuntimeLoggingOptions::RuntimeLoggingOptions(std::allocator_arg_t,
                                             Allocator allocator,
                                             RuntimeLoggingOptions&& other)
    : RuntimeLoggingOptions(
          std::allocator_arg, allocator, static_cast<const RuntimeLoggingOptions&>(other)) {}

Result<std::uint64_t, RuntimeLoggingError> parse_log_size(Memory memory, std::string_view value) {
    using Output = Result<std::uint64_t, RuntimeLoggingError>;
    detail::trim(value);
    auto boundary = value.find_first_not_of("0123456789");
    if (boundary == std::string_view::npos) {
        boundary = value.size();
    }
    if (boundary == 0) {
        return Output::err(memory, {});
    }
    std::uint64_t amount = 0;
    auto parsed = std::from_chars(value.data(), value.data() + boundary, amount);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + boundary) {
        return Output::err(memory, {});
    }
    value.remove_prefix(boundary);
    detail::trim(value);
    char suffix[2]{};
    if (value.size() > 2) {
        return Output::err(memory, {});
    }
    for (std::size_t index = 0; index < value.size(); ++index) {
        char c = value[index];
        suffix[index] = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    }
    std::string_view unit(suffix, value.size());
    std::uint64_t multiplier = unit.empty()                  ? 1
                               : unit == "K" || unit == "KB" ? 1024
                               : unit == "M" || unit == "MB" ? 1024 * 1024
                               : unit == "G" || unit == "GB" ? 1024 * 1024 * 1024
                                                             : 0;
    if (!amount || !multiplier ||
        amount > std::uint64_t(std::numeric_limits<std::int64_t>::max()) / multiplier) {
        return Output::err(memory, {});
    }
    return Output::ok(memory, amount * multiplier);
}

namespace detail {
namespace {
[[noreturn]] void invalid() {
    throw RuntimeLoggingError{};
}

bool valid_name(std::string_view value) {
    if (value.empty() || value == "." || value == ".." || value.ends_with('.') ||
        value.ends_with(' ')) {
        return false;
    }
    auto stem = value.substr(0, value.find('.'));
    char device[4]{};
    if (stem.size() <= 4) {
        for (std::size_t index = 0; index < stem.size(); ++index) {
            char c = stem[index];
            device[index] = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
        }
        std::string_view upper(device, stem.size());
        if (upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL" ||
            (upper.size() == 4 && (upper.starts_with("COM") || upper.starts_with("LPT")) &&
             upper[3] >= '1' && upper[3] <= '9')) {
            return false;
        }
    }
    for (std::size_t offset = 0; offset < value.size();) {
        auto scalar = runtime_log_codepoint(value, offset);
        if (runtime_log_control(scalar) ||
            (scalar < 128 &&
             std::string_view("<>:\"/\\|?*").find(char(scalar)) != std::string_view::npos)) {
            return false;
        }
    }
    return true;
}

bool valid_utf8(std::string_view value) {
    try {
        for (std::size_t offset = 0; offset < value.size();) {
            runtime_log_codepoint(value, offset);
        }
        return true;
    } catch (const RuntimeLoggingError&) {
        return false;
    }
}

RuntimeLoggingEnvironment environment(Memory memory) {
    RuntimeLoggingEnvironment result(memory);
    for (const char* key : {"TEAQL_DOMAIN",
                            "TEAQL_LOG_ENDPOINT",
                            "TEAQL_LOG_MAX_SIZE",
                            "TEAQL_LOG_MAX_FILES",
                            "TEAQL_LOG_FORMAT"}) {
        if (const char* value = std::getenv(key); value && valid_utf8(value)) {
            result.emplace(String(key, memory), String(value, memory));
        }
    }
    return result;
}

int hex(char value) {
    return value >= '0' && value <= '9'   ? value - '0'
           : value >= 'a' && value <= 'f' ? value - 'a' + 10
           : value >= 'A' && value <= 'F' ? value - 'A' + 10
                                          : -1;
}

String percent_decode(Memory memory, std::string_view value) {
    String result(memory);
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] == '%' && value.size() - index >= 3 && hex(value[index + 1]) >= 0 &&
            hex(value[index + 2]) >= 0) {
            result += char((hex(value[index + 1]) << 4) | hex(value[index + 2]));
            index += 2;
            continue;
        }
        result += value[index];
    }
    if (result.find('\0') != String::npos) {
        invalid();
    }
    return result;
}

// The retained provider accepts local file URLs only. Filesystem RAII objects
// are short-lived native I/O wrappers; no request data is cached in them.
std::filesystem::path endpoint_path(Memory memory, std::string_view endpoint) {
    if (!endpoint.starts_with("file:")) {
        if (endpoint.find("://") != endpoint.npos || endpoint.find('\0') != endpoint.npos) {
            invalid();
        }
        return std::filesystem::path(endpoint);
    }
    String url(memory);
    for (char c : endpoint.substr(5)) {
        if (c != '\t' && c != '\n' && c != '\r') {
            url += c == '\\' ? '/' : c;
        }
    }
    while (!url.empty() && static_cast<unsigned char>(url.back()) <= 0x20) {
        url.pop_back();
    }
    if (url.find_first_of("?#") != String::npos) {
        invalid();
    }
    std::string_view path = url;
    if (path.starts_with("//")) {
        path.remove_prefix(2);
        auto boundary = path.find('/');
        auto host = percent_decode(memory, path.substr(0, boundary));
        for (char& c : host) {
            if (c >= 'A' && c <= 'Z') {
                c = char(c - 'A' + 'a');
            }
        }
        if (!host.empty() && host != "localhost") {
            invalid();
        }
        path = boundary == path.npos ? std::string_view{} : path.substr(boundary);
    }
    String absolute("/", memory);
    if (path.starts_with('/')) {
        absolute.clear();
    }
    absolute += path;
    // File-URL dot segments are resolved before directory creation, including
    // percent-encoded dots. Percent-encoded slashes remain filesystem bytes.
    String normalized(memory);
    Vector<String> segments(memory);
    std::string_view remaining = absolute;
    while (true) {
        auto slash = remaining.find('/');
        auto segment = remaining.substr(0, slash);
        auto decoded = percent_decode(memory, segment);
        const auto append_segment = [&]() {
            if (decoded == "..") {
                if (!segments.empty()) {
                    segments.pop_back();
                }
                return;
            }
            if (decoded != ".") {
                segments.emplace_back(segment);
            }
        };
        append_segment();
        if (slash == remaining.npos) {
            break;
        }
        remaining.remove_prefix(slash + 1);
    }
    for (std::size_t index = 0; index < segments.size(); ++index) {
        if (index) {
            normalized += '/';
        }
        normalized += segments[index];
    }
    if (normalized.empty() || normalized.front() != '/') {
        normalized.insert(normalized.begin(), '/');
    }
    return std::filesystem::path(percent_decode(memory, normalized));
}
}

RuntimeLoggingEnvironment runtime_logging_environment(Memory memory) {
    return environment(memory);
}

RuntimeLoggingConfig resolve_runtime_logging(Memory memory, const RuntimeLoggingOptions& options) {
    String valid("teaql", memory);
    try {
        auto env =
            options.environment ? clone_in(memory, *options.environment) : environment(memory);
        auto lookup = [&](std::string_view key) -> std::optional<std::string_view> {
            auto found = env.find(key);
            if (found == env.end()) {
                return {};
            }
            return found->second;
        };
        auto domain = lookup("TEAQL_DOMAIN");
        std::string_view name = options.log_name             ? std::string_view(*options.log_name)
                                : domain && !domain->empty() ? *domain
                                : options.model_names.size() == 1
                                    ? std::string_view(options.model_names.front())
                                    : "teaql";
        if (!valid_name(name)) {
            invalid();
        }
        valid = name;
        RuntimeLoggingConfig result(memory);
        result.name = name;
        result.format = options.log_format ? std::string_view(*options.log_format)
                                           : lookup("TEAQL_LOG_FORMAT").value_or("json");
        if (result.format != "json" && result.format != "human") {
            invalid();
        }
        auto size = parse_log_size(memory, lookup("TEAQL_LOG_MAX_SIZE").value_or("50M"));
        if (!size) {
            invalid();
        }
        result.max_size = size.value();
        auto retention = lookup("TEAQL_LOG_MAX_FILES").value_or("7");
        if (retention.empty() || retention.find_first_not_of("0123456789") != retention.npos) {
            invalid();
        }
        auto parsed = std::from_chars(
            retention.data(), retention.data() + retention.size(), result.max_files);
        if (parsed.ec != std::errc{} || parsed.ptr != retention.data() + retention.size() ||
            result.max_files > std::uint32_t(std::numeric_limits<std::int32_t>::max())) {
            invalid();
        }
        String default_endpoint("./logs/", memory);
        default_endpoint += name;
        default_endpoint += ".log";
        auto endpoint = lookup("TEAQL_LOG_ENDPOINT");
        if (!endpoint || endpoint->empty()) {
            endpoint = default_endpoint;
        }
        if (*endpoint == "stdout" || *endpoint == "stderr" || *endpoint == "-") {
            result.stream = *endpoint;
            return result;
        }
        namespace fs = std::filesystem;
        auto destination = endpoint_path(memory, *endpoint);
        if (!destination.is_absolute()) {
            auto base = options.working_directory ? fs::path(*options.working_directory)
                                                  : fs::current_path();
            destination = base / destination;
        }
        // Rust Path components ignore terminal separators and current-directory
        // components before selecting the file name. Preserve that observable
        // behavior rather than treating a trailing slash as a format error.
        while (destination.has_relative_path() &&
               (destination.filename().empty() || destination.filename() == ".")) {
            destination = destination.parent_path();
        }
        auto parent = destination.parent_path();
        auto filename = destination.filename();
        if (parent.empty()) {
            invalid();
        }
        fs::create_directories(parent);
        if (filename.empty() || filename == "." || filename == "..") {
            invalid();
        }
        destination = fs::canonical(parent) / filename;
        std::error_code error;
        auto resolved = fs::canonical(destination, error);
        const auto resolve_destination = [&]() {
            if (!error) {
                destination = std::move(resolved);
                return;
            }
            if (error != std::errc::no_such_file_or_directory) {
                invalid();
            }
        };
        resolve_destination();
        result.path.emplace(destination.native(), memory);
        return result;
    } catch (...) {
        runtime_logging_failure(memory, valid, "log_destination_unavailable");
        throw RuntimeLoggingError{};
    }
}
}
}
