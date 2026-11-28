#include <teaql/core/value.hpp>
#include <teaql/core/detail/binary.hpp>
#include <charconv>

namespace teaql {
Value::Value(Memory resource, std::span<const std::uint8_t> bytes) : Value(resource) {
    data.emplace<Binary>(bytes.begin(), bytes.end(), resource);
}

Value::Value(Memory resource, const Binary& bytes)
    : Value(resource, std::span<const std::uint8_t>(bytes)) {}

Value::Value(Memory resource, Binary&& bytes) : Value(resource) {
    if (bytes.get_allocator().resource() == resource) {
        data.emplace<Binary>(std::move(bytes));
    } else {
        data.emplace<Binary>(bytes, resource);
    }
}

std::optional<std::span<const std::uint8_t>> Value::try_binary() const {
    if (const auto* bytes = std::get_if<Binary>(&data)) {
        return std::span<const std::uint8_t>(*bytes);
    }
    return {};
}

std::optional<Value> Value::binary_from_base64(Memory resource, std::string_view text) {
    if (text.size() % 4 != 0) {
        return {};
    }
    auto digit = [](char character) -> int {
        if (character >= 'A' && character <= 'Z') {
            return character - 'A';
        }
        if (character >= 'a' && character <= 'z') {
            return character - 'a' + 26;
        }
        if (character >= '0' && character <= '9') {
            return character - '0' + 52;
        }
        if (character == '+') {
            return 62;
        }
        if (character == '/') {
            return 63;
        }
        return -1;
    };
    Binary bytes(resource);
    bytes.reserve(text.size() / 4 * 3);
    for (std::size_t offset = 0; offset < text.size(); offset += 4) {
        const auto a = digit(text[offset]);
        const auto b = digit(text[offset + 1]);
        const bool pad_two = text[offset + 2] == '=';
        const bool pad_one = text[offset + 3] == '=';
        const auto c = pad_two ? 0 : digit(text[offset + 2]);
        const auto d = pad_one ? 0 : digit(text[offset + 3]);
        if (a < 0 || b < 0 || c < 0 || d < 0 || (pad_two && !pad_one) ||
            ((pad_two || pad_one) && offset + 4 != text.size()) || (pad_two && (b & 15) != 0) ||
            (pad_one && !pad_two && (c & 3) != 0)) {
            return {};
        }
        bytes.push_back(static_cast<std::uint8_t>((a << 2) | (b >> 4)));
        if (!pad_two) {
            bytes.push_back(static_cast<std::uint8_t>((b << 4) | (c >> 2)));
        }
        if (!pad_one) {
            bytes.push_back(static_cast<std::uint8_t>((c << 6) | d));
        }
    }
    return Value(resource, std::move(bytes));
}
}

namespace teaql::detail {
namespace {
bool valid_utf8(std::span<const std::uint8_t> bytes) {
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto lead = bytes[offset++];
        if (lead < 0x80) {
            continue;
        }
        const unsigned count = lead >= 0xc2 && lead <= 0xdf   ? 1
                               : lead >= 0xe0 && lead <= 0xef ? 2
                               : lead >= 0xf0 && lead <= 0xf4 ? 3
                                                              : 0;
        if (count == 0 || bytes.size() - offset < count) {
            return false;
        }
        const auto second = bytes[offset];
        if ((lead == 0xe0 && second < 0xa0) || (lead == 0xed && second >= 0xa0) ||
            (lead == 0xf0 && second < 0x90) || (lead == 0xf4 && second >= 0x90)) {
            return false;
        }
        for (unsigned index = 0; index < count; ++index) {
            if ((bytes[offset++] & 0xc0) != 0x80) {
                return false;
            }
        }
    }
    return true;
}
}

String binary_base64(Memory resource, std::span<const std::uint8_t> bytes) {
    constexpr std::string_view alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    String output(resource);
    const auto groups = bytes.size() / 3 + (bytes.size() % 3 != 0);
    if (groups > output.max_size() / 4) {
        throw std::length_error("Binary Base64 output exceeds string capacity");
    }
    output.reserve(groups * 4);
    std::size_t offset = 0;
    while (bytes.size() - offset >= 3) {
        const auto a = bytes[offset++];
        const auto b = bytes[offset++];
        const auto c = bytes[offset++];
        output.push_back(alphabet[a >> 2]);
        output.push_back(alphabet[((a & 3) << 4) | (b >> 4)]);
        output.push_back(alphabet[((b & 15) << 2) | (c >> 6)]);
        output.push_back(alphabet[c & 63]);
    }
    if (offset < bytes.size()) {
        const auto a = bytes[offset++];
        const bool second = offset < bytes.size();
        const auto b = second ? bytes[offset] : 0;
        output.push_back(alphabet[a >> 2]);
        output.push_back(alphabet[((a & 3) << 4) | (b >> 4)]);
        output.push_back(second ? alphabet[(b & 15) << 2] : '=');
        output.push_back('=');
    }
    return output;
}

void append_binary_hex(String& output, std::span<const std::uint8_t> bytes) {
    constexpr std::string_view hex = "0123456789abcdef";
    for (auto byte : bytes) {
        output.push_back(hex[byte >> 4]);
        output.push_back(hex[byte & 15]);
    }
}

String binary_key(Memory resource, std::span<const std::uint8_t> bytes) {
    String output("binary:[", resource);
    bool first = true;
    for (auto byte : bytes) {
        if (!first) {
            output += ", ";
        }
        first = false;
        append_binary_hex(output, std::span(&byte, 1));
    }
    output += ']';
    return output;
}

void collect_binary_strings(std::span<const std::uint8_t> bytes, Vector<String>& output) {
    const auto resource = output.get_allocator().resource();
    if (!bytes.empty() && valid_utf8(bytes)) {
        output.emplace_back(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }
    if (!bytes.empty()) {
        String hex(resource);
        append_binary_hex(hex, bytes);
        output.push_back(std::move(hex));
    }
    String decimal("[", resource);
    bool first = true;
    for (auto byte : bytes) {
        if (!first) {
            decimal += ", ";
        }
        first = false;
        char buffer[3];
        const auto end = std::to_chars(buffer, buffer + sizeof(buffer), unsigned(byte)).ptr;
        decimal.append(buffer, end);
    }
    decimal += ']';
    output.push_back(std::move(decimal));
    output.push_back(binary_base64(resource, bytes));
}
}
