#pragma once
#include <teaql/runtime/runtime_logging.hpp>

namespace teaql::detail {
struct RuntimeLoggingConfig {
    String name, format, stream;
    std::optional<String> path;
    std::uint64_t max_size = 0;
    std::uint32_t max_files = 0;

    RuntimeLoggingConfig(Memory memory) : name(memory), format(memory), stream(memory) {}
};

RuntimeLoggingConfig resolve_runtime_logging(Memory, const RuntimeLoggingOptions&);
RuntimeLoggingEnvironment runtime_logging_environment(Memory);
String runtime_log_timestamp(Memory);
String runtime_log_human_record(Memory, const Json&);
bool runtime_log_human_header(std::string_view);
void runtime_logging_failure(Memory, std::string_view name, std::string_view code) noexcept;
char32_t runtime_log_codepoint(std::string_view, std::size_t&);

inline bool runtime_log_control(char32_t value) {
    return value <= 0x1f || (value >= 0x7f && value <= 0x9f);
}
}
