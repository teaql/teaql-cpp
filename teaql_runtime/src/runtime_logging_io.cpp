#include <teaql/runtime/detail/runtime_logging.hpp>
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <thread>

namespace teaql {
namespace {
namespace fs = std::filesystem;
using File = std::unique_ptr<std::FILE, decltype(&std::fclose)>;

[[noreturn]] void unavailable() {
    throw RuntimeLoggingError{};
}

struct DestinationLock {
    fs::path path;
    File file{nullptr, std::fclose};

    explicit DestinationLock(const fs::path& destination) : path(destination) {
        path += ".lock";
        auto started = std::chrono::steady_clock::now();
        while (true) {
            file.reset(std::fopen(path.c_str(), "wbx"));
            if (file) {
                return;
            }
            if (errno != EEXIST ||
                std::chrono::steady_clock::now() - started >= std::chrono::seconds(30)) {
                unavailable();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    ~DestinationLock() {
        file.reset();
        std::error_code ignored;
        fs::remove(path, ignored);
    }
};

std::optional<fs::file_status> active_status(const fs::path& path) {
    std::error_code error;
    auto status = fs::status(path, error);
    if (error == std::errc::no_such_file_or_directory ||
        status.type() == fs::file_type::not_found) {
        return {};
    }
    if (error || !fs::is_regular_file(status)) {
        unavailable();
    }
    return status;
}

void check_presentation(Memory memory, const fs::path& path, std::string_view format) {
    if (!active_status(path) || fs::file_size(path) == 0) {
        return;
    }
    File input(std::fopen(path.c_str(), "rb"), std::fclose);
    if (!input) {
        unavailable();
    }
    String first(memory);
    int value;
    while ((value = std::fgetc(input.get())) != EOF && value != '\n') {
        first += char(value);
    }
    if (value != '\n' || std::ferror(input.get())) {
        unavailable();
    }
    if (format == "human" && detail::runtime_log_human_header(first)) {
        return;
    }
    if (format == "json") {
        auto record = Json::parse(memory, first);
        if (record) {
            if (auto* fields = std::get_if<Json::Object>(&record->data)) {
                for (auto key : {"timestamp", "level", "log_name", "runtime", "event", "message"}) {
                    auto found = fields->find(std::string_view(key));
                    if (found == fields->end() ||
                        !std::holds_alternative<String>(found->second.data)) {
                        unavailable();
                    }
                }
                const auto& level =
                    std::get<String>(fields->find(std::string_view("level"))->second.data);
                if (level == "INFO" || level == "WARN" || level == "ERROR") {
                    return;
                }
            }
        }
    }
    unavailable();
}

fs::path archive_path(const fs::path& path, std::uint32_t number) {
    char digits[10]{};
    auto result = std::to_chars(digits, digits + sizeof(digits), number);
    auto output = path;
    output += '.';
    output += std::string_view(digits, result.ptr);
    return output;
}

using Archive = std::pair<std::uint32_t, fs::path>;

Vector<Archive> archives(Memory memory, const fs::path& path) {
    String prefix(path.filename().native(), memory);
    prefix += '.';
    Vector<Archive> result(memory);
    for (const auto& entry : fs::directory_iterator(path.parent_path())) {
        const auto name = entry.path().filename().native();
        std::string_view suffix = name;
        if (!suffix.starts_with(prefix)) {
            continue;
        }
        suffix.remove_prefix(prefix.size());
        if (suffix.empty() || suffix.starts_with('0') ||
            suffix.find_first_not_of("0123456789") != suffix.npos) {
            continue;
        }
        std::uint32_t number;
        auto parsed = std::from_chars(suffix.data(), suffix.data() + suffix.size(), number);
        if (parsed.ec != std::errc{} || parsed.ptr != suffix.data() + suffix.size() ||
            !fs::is_regular_file(entry.symlink_status())) {
            unavailable();
        }
        result.emplace_back(number, entry.path());
    }
    std::sort(result.begin(), result.end(), [](const auto& left, const auto& right) {
        return left.first > right.first;
    });
    return result;
}

void write_all(std::FILE* output, const String& bytes) {
    if (std::fwrite(bytes.data(), 1, bytes.size(), output) != bytes.size() ||
        std::fflush(output) != 0) {
        unavailable();
    }
}
}

void RuntimeLogger::emit(Memory memory, const Json& record) const {
    auto bytes = log_format == "human" ? detail::runtime_log_human_record(memory, record)
                                       : record.dump(memory);
    if (log_format != "human") {
        bytes += '\n';
    }
    std::lock_guard guard(gate_);
    if (!path) {
        write_all(stream_ == "stderr" ? stderr : stdout, bytes);
        return;
    }
    if (path->find('\0') != String::npos) {
        unavailable();
    }
    fs::path destination(*path);
    DestinationLock ownership(destination);
    check_presentation(memory, destination, log_format);
    auto saved = archives(memory, destination);
    for (const auto& [number, file] : saved) {
        if (number > max_files) {
            fs::remove(file);
        }
    }
    if (active_status(destination)) {
        using namespace std::chrono;
        auto length = fs::file_size(destination);
        auto old = fs::file_time_type::clock::to_sys(fs::last_write_time(destination));
        bool exceeds = length > max_size || bytes.size() > max_size - length;
        if (length > 0 && (exceeds || floor<days>(old) != floor<days>(system_clock::now()))) {
            for (const auto& [number, file] : saved) {
                if (number <= max_files) {
                    if (number == max_files) {
                        fs::remove(file);
                        continue;
                    }
                    fs::rename(file, archive_path(destination, number + 1));
                }
            }
            const auto rotate_file = [&]() {
                if (!max_files) {
                    fs::remove(destination);
                    return;
                }
                fs::rename(destination, archive_path(destination, 1));
            };
            rotate_file();
        }
    }
    File output(std::fopen(destination.c_str(), "ab"), std::fclose);
    if (!output) {
        unavailable();
    }
    write_all(output.get(), bytes);
}
}
