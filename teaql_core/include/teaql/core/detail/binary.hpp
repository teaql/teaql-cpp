#pragma once
#include <teaql/memory/types.hpp>
#include <cstdint>
#include <span>

namespace teaql::detail {
String binary_base64(Memory, std::span<const std::uint8_t>);
void append_binary_hex(String&, std::span<const std::uint8_t>);
// Rust's stable identity representation, distinct from text, JSON and lists.
String binary_key(Memory, std::span<const std::uint8_t>);
// Include every representation that can be copied into diagnostic intent.
void collect_binary_strings(std::span<const std::uint8_t>, Vector<String>&);
}
