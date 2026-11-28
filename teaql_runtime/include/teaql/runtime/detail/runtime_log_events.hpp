#pragma once
#include <teaql/runtime/logging.hpp>
#include <teaql/core/json.hpp>

namespace teaql::detail {
std::string_view runtime_trace_kind(TraceKind, bool diagnostic = false);
Json runtime_trace(Memory, std::span<const TraceNode>, bool diagnostic = false);
std::uint64_t runtime_elapsed_us(LogDuration);
std::int64_t runtime_diagnostic_elapsed_us(LogDuration) noexcept;
}
