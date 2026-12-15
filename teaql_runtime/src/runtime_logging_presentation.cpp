#include <teaql/runtime/detail/runtime_logging.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/text.hpp>
#include <teaql/core/time.hpp>
#include <array>
#include <chrono>
#include <cstdio>

namespace teaql::detail {
namespace {
constexpr std::array<std::string_view, 6> event_fields{
    "timestamp", "level", "log_name", "runtime", "event", "message"};

bool reserved(std::string_view field) {
    for (auto name : event_fields) {
        if (name == field) {
            return true;
        }
    }
    return false;
}

String human_text(Memory memory, std::string_view value, bool escape_backslash) {
    String result(memory);
    for (std::size_t offset = 0; offset < value.size();) {
        auto begin = offset;
        auto scalar = runtime_log_codepoint(value, offset);
        if (escape_backslash && scalar == '\\') {
            result += "\\\\";
            continue;
        }
        if (runtime_log_control(scalar) || scalar == 0x2028 || scalar == 0x2029) {
            char escaped[16]{};
            std::snprintf(escaped, sizeof(escaped), "\\u%04x", unsigned(scalar));
            result += escaped;
            continue;
        }
        result.append(value.substr(begin, offset - begin));
    }
    return result;
}

std::string_view text_field(const Json::Object& object, std::string_view key) {
    auto found = object.find(key);
    if (found != object.end()) {
        if (auto* text = std::get_if<String>(&found->second.data)) {
            return *text;
        }
    }
    return {};
}

bool unicode_whitespace(char32_t value) {
    return (value >= 9 && value <= 13) || value == 32 || value == 0x85 || value == 0xa0 ||
           value == 0x1680 || (value >= 0x2000 && value <= 0x200a) || value == 0x2028 ||
           value == 0x2029 || value == 0x202f || value == 0x205f || value == 0x3000;
}

bool utc_rfc3339(std::string_view value) {
    if (value.size() < 20 || value[4] != '-' || value[7] != '-' ||
        (value[10] != 'T' && value[10] != 't') || value[13] != ':' || value[16] != ':') {
        return false;
    }
    for (std::size_t index = 0; index < 19; ++index) {
        if (index == 4 || index == 7 || index == 10 || index == 13 || index == 16) {
            continue;
        }
        if (value[index] < '0' || value[index] > '9') {
            return false;
        }
    }
    auto suffix = value.substr(19);
    if (suffix.starts_with('.')) {
        suffix.remove_prefix(1);
        auto digits = suffix.find_first_not_of("0123456789");
        if (!digits || digits == suffix.npos) {
            return false;
        }
        suffix.remove_prefix(digits);
    }
    if (suffix != "Z" && suffix != "z" && suffix != "+00:00" && suffix != "-00:00" &&
        suffix != "−00:00") {
        return false;
    }
    return Timestamp::parse(value).has_value();
}
}

char32_t runtime_log_codepoint(std::string_view value, std::size_t& offset) {
    if (offset >= value.size()) {
        throw RuntimeLoggingError{};
    }
    auto first = static_cast<unsigned char>(value[offset++]);
    if (first < 0x80) {
        return first;
    }
    unsigned count = first >= 0xc2 && first <= 0xdf   ? 2
                     : first >= 0xe0 && first <= 0xef ? 3
                     : first >= 0xf0 && first <= 0xf4 ? 4
                                                      : 0;
    if (!count || count - 1 > value.size() - offset) {
        throw RuntimeLoggingError{};
    }
    char32_t scalar = first & (0x7f >> count);
    for (unsigned index = 1; index < count; ++index) {
        auto next = static_cast<unsigned char>(value[offset++]);
        if (next < 0x80 || next > 0xbf) {
            throw RuntimeLoggingError{};
        }
        scalar = (scalar << 6) | (next & 0x3f);
    }
    if ((count == 2 && scalar < 0x80) || (count == 3 && scalar < 0x800) ||
        (count == 4 && scalar < 0x10000) || scalar > 0x10ffff ||
        (scalar >= 0xd800 && scalar <= 0xdfff)) {
        throw RuntimeLoggingError{};
    }
    return scalar;
}

String runtime_log_timestamp(Memory memory) {
    using namespace std::chrono;
    auto current = floor<milliseconds>(system_clock::now());
    auto day = floor<days>(current);
    year_month_day date(day);
    hh_mm_ss time(current - day);
    char text[40]{};
    std::snprintf(text,
                  sizeof(text),
                  "%04d-%02u-%02uT%02u:%02u:%02u.%03uZ",
                  int(date.year()),
                  unsigned(date.month()),
                  unsigned(date.day()),
                  unsigned(time.hours().count()),
                  unsigned(time.minutes().count()),
                  unsigned(time.seconds().count()),
                  unsigned(time.subseconds().count()));
    return String(text, memory);
}

String runtime_log_human_record(Memory memory, const Json& record) {
    const auto& fields = std::get<Json::Object>(record.data);
    auto text = [&](std::string_view key) {
        return human_text(memory, text_field(fields, key), true);
    };
    String output = text("timestamp");
    output += " [TeaQL][";
    output += text("log_name");
    output += "][";
    output += text("level");
    output += "] ";
    output += text("event");
    output += " runtime=";
    output += text("runtime");
    output += "\n  ";
    output += text("message");
    output += '\n';
    // Json::Object is ordered by UTF-8 key bytes, as in the locked source.
    for (const auto& [key, value] : fields) {
        if (reserved(key)) {
            continue;
        }
        auto* sql = key == "sql" ? std::get_if<String>(&value.data) : nullptr;
        if (sql) {
            output += "  sql:\n";
            std::string_view remaining = *sql;
            while (true) {
                auto newline = remaining.find('\n');
                output += "    ";
                output += human_text(memory, remaining.substr(0, newline), true);
                output += '\n';
                if (newline == remaining.npos) {
                    break;
                }
                remaining.remove_prefix(newline + 1);
            }
            continue;
        }
        output += "  ";
        output += human_text(memory, key, true);
        output += '=';
        output += human_text(memory, value.dump(memory), false);
        output += '\n';
    }
    return output;
}

bool runtime_log_human_header(std::string_view line) {
    auto space = line.find(' ');
    if (space == line.npos || !utc_rfc3339(line.substr(0, space))) {
        return false;
    }
    auto rest = line.substr(space + 1);
    auto marker = rest.rfind(" runtime=");
    if (!rest.starts_with("[TeaQL][") || marker == rest.npos) {
        return false;
    }
    auto runtime = rest.substr(marker + 9);
    if (runtime.empty()) {
        return false;
    }
    for (std::size_t offset = 0; offset < runtime.size();) {
        if (unicode_whitespace(runtime_log_codepoint(runtime, offset))) {
            return false;
        }
    }
    auto event = rest.substr(0, marker);
    if (event.find("][INFO] ") == event.npos && event.find("][WARN] ") == event.npos &&
        event.find("][ERROR] ") == event.npos) {
        return false;
    }
    for (std::size_t offset = 0; offset < line.size();) {
        auto scalar = runtime_log_codepoint(line, offset);
        if (runtime_log_control(scalar) || scalar == 0x2028 || scalar == 0x2029) {
            return false;
        }
    }
    return true;
}

void runtime_logging_failure(Memory memory, std::string_view name, std::string_view code) noexcept {
    try {
        Json record(memory, Json::Object(memory));
        model_put(record, "timestamp", runtime_log_timestamp(memory));
        model_put(record, "level", "ERROR");
        model_put(record, "log_name", name);
        model_put(record, "runtime", "cpp");
        model_put(record, "event", "logging.failure");
        model_put(record, "message", "Runtime logging failed");
        model_put(record, "error_code", code);
        auto bytes = record.dump(memory);
        bytes += '\n';
        std::fwrite(bytes.data(), 1, bytes.size(), stderr);
        std::fflush(stderr);
    } catch (...) {
        // Allocation failure cannot make a diagnostic change business results.
        constexpr std::string_view fallback = "Runtime logging failed\n";
        std::fwrite(fallback.data(), 1, fallback.size(), stderr);
    }
}
}
