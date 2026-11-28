#pragma once
#include <cstdint>
#include <span>

namespace teaql::detail {
// One OS entropy implementation serves references and Context Fix unique strings.
// Failure throws; callers choose their public error boundary and never fall back
// to clocks, counters or a deterministic generator.
void fill_secure_random(std::span<std::uint8_t>);
}
