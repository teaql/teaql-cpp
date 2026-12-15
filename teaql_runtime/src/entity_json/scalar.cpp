#include <teaql/runtime/detail/entity_json_node.hpp>
#include <charconv>
#include <cmath>

namespace teaql::entity_json::detail {
namespace {
constexpr std::uint64_t safe = 9'007'199'254'740'991;

bool decimal_integer(std::string_view text, bool signed_value) {
    if (signed_value && text.starts_with('-')) {
        text.remove_prefix(1);
    }
    return !text.empty() && (text.size() == 1 || text.front() != '0') &&
           std::ranges::all_of(text, [](char character) {
               return character >= '0' && character <= '9';
           });
}

bool plain_decimal(std::string_view text) {
    if (text.starts_with('-')) {
        text.remove_prefix(1);
    }
    const auto point = text.find('.');
    if (!decimal_integer(text.substr(0, point), false)) {
        return false;
    }
    if (point == text.npos) {
        return true;
    }
    const auto fraction = text.substr(point + 1);
    return !fraction.empty() && std::ranges::all_of(fraction, [](char character) {
        return character >= '0' && character <= '9';
    });
}

template <class T>
std::optional<T> parse_integer(std::string_view text) {
    T value;
    auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec == std::errc{} && result.ptr == text.data() + text.size()) {
        return value;
    }
    return {};
}

std::optional<std::int64_t> read_signed(const Node& node) {
    if (const auto* text = std::get_if<String>(&node.data); text && decimal_integer(*text, true)) {
        return parse_integer<std::int64_t>(*text);
    }
    if (const auto* value = std::get_if<std::int64_t>(&node.data)) {
        if (*value >= -std::int64_t(safe) && *value <= std::int64_t(safe)) {
            return *value;
        }
    }
    if (const auto* value = std::get_if<std::uint64_t>(&node.data); value && *value <= safe) {
        return std::int64_t(*value);
    }
    return {};
}

std::optional<std::int64_t> number_i64(const Node& node) {
    if (const auto* value = std::get_if<std::int64_t>(&node.data)) {
        return *value;
    }
    if (const auto* value = std::get_if<std::uint64_t>(&node.data);
        value && *value <= std::uint64_t(INT64_MAX)) {
        return std::int64_t(*value);
    }
    return {};
}

std::optional<double> number_f64(const Node& node) {
    if (const auto* value = std::get_if<double>(&node.data)) {
        return *value;
    }
    if (const auto* value = std::get_if<std::int64_t>(&node.data)) {
        return double(*value);
    }
    if (const auto* value = std::get_if<std::uint64_t>(&node.data)) {
        return double(*value);
    }
    return {};
}

std::optional<Date> date(std::string_view text) {
    if (text.size() != 10) {
        return {};
    }
    for (std::size_t index = 0; index < text.size(); ++index) {
        if ((index == 4 || index == 7) ? text[index] != '-'
                                       : (text[index] < '0' || text[index] > '9')) {
            return {};
        }
    }
    auto value = Date::parse(text);
    if (value && value->year() >= 1 && value->year() <= 9999) {
        return value;
    }
    return {};
}

std::optional<String> time(Memory r, std::string_view text) {
    if (text.size() < 8 || text[2] != ':' || text[5] != ':' ||
        (text.size() != 8 && (text.size() < 10 || text.size() > 18 || text[8] != '.'))) {
        return {};
    }
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (index != 2 && index != 5 && index != 8 && (text[index] < '0' || text[index] > '9')) {
            return {};
        }
    }
    auto two = [&](std::size_t index) {
        return (text[index] - '0') * 10 + text[index + 1] - '0';
    };
    if (two(0) > 23 || two(3) > 59 || two(6) > 59) {
        return {};
    }
    unsigned nanos = 0;
    for (std::size_t index = 9; index < 18; ++index) {
        nanos = nanos * 10 + (index < text.size() ? unsigned(text[index] - '0') : 0);
    }
    String result(text.substr(0, 8), r);
    if (nanos != 0) {
        result += '.';
        unsigned digits = nanos % 1'000'000 == 0 ? 3 : nanos % 1000 == 0 ? 6 : 9;
        unsigned divisor = 100'000'000;
        for (unsigned index = 0; index < digits; ++index) {
            result += char('0' + nanos / divisor % 10);
            divisor /= 10;
        }
    }
    return result;
}

std::optional<Timestamp> date_time(std::string_view text, bool& precision) {
    precision = false;
    if (text.size() < 20 || text[4] != '-' || text[7] != '-' ||
        (text[10] != 'T' && text[10] != 't' && text[10] != ' ') || text[13] != ':' ||
        text[16] != ':') {
        return {};
    }
    for (std::size_t index = 0; index < 19; ++index) {
        if (index != 4 && index != 7 && index != 10 && index != 13 && index != 16 &&
            (text[index] < '0' || text[index] > '9')) {
            return {};
        }
    }
    std::size_t offset = 19;
    unsigned nanos = 0;
    if (text[offset] == '.') {
        const auto begin = ++offset;
        while (offset < text.size() && text[offset] >= '0' && text[offset] <= '9') {
            ++offset;
        }
        if (offset == begin) {
            return {};
        }
        for (std::size_t index = 0; index < 9; ++index) {
            nanos = nanos * 10 + (begin + index < offset ? unsigned(text[begin + index] - '0') : 0);
        }
    }
    auto zone = text.substr(offset);
    if (zone != "Z" && zone != "z") {
        const auto strip_sign = [&]() {
            if (zone.starts_with("−")) {
                zone.remove_prefix(3);
                return true;
            }
            if (zone.starts_with('+') || zone.starts_with('-')) {
                zone.remove_prefix(1);
                return true;
            }
            return false;
        };
        if (!strip_sign()) {
            return {};
        }
        if (zone.size() != 5 || zone[2] != ':' || zone[0] < '0' || zone[0] > '9' || zone[1] < '0' ||
            zone[1] > '9' || zone[3] < '0' || zone[3] > '9' || zone[4] < '0' || zone[4] > '9') {
            return {};
        }
    }
    auto value = Timestamp::parse(text);
    if (!value) {
        return {};
    }
    const auto year = *parse_integer<unsigned>(text.substr(0, 4));
    precision = year == 0 || text.substr(17, 2) == "60" || nanos % 1'000'000 != 0;
    return value;
}

String timestamp_text(Memory r, Timestamp value) {
    const auto first = Date::from_ymd(1, 1, 1)->epoch_days() * 86'400'000;
    const auto last = (Date::from_ymd(9999, 12, 31)->epoch_days() + 1) * 86'400'000 - 1;
    if (value.as_millis() < first || value.as_millis() > last) {
        return String(r);
    }
    const auto parts = value.to_datetime();
    String result(parts.date.to_string(r), r);
    result += 'T';
    auto append = [&](unsigned number, unsigned digits) {
        char buffer[10];
        for (unsigned index = 0; index < digits; ++index) {
            buffer[digits - index - 1] = char('0' + number % 10);
            number /= 10;
        }
        result.append(buffer, digits);
    };
    append(parts.hour, 2);
    result += ':';
    append(parts.minute, 2);
    result += ':';
    append(parts.second, 2);
    result += '.';
    append(parts.millisecond, 3);
    result += 'Z';
    return result;
}
}

std::optional<std::uint64_t> read_id(const Node& node) {
    if (const auto* text = std::get_if<String>(&node.data); text && decimal_integer(*text, false)) {
        return parse_integer<std::uint64_t>(*text);
    }
    if (const auto* value = std::get_if<std::uint64_t>(&node.data); value && *value <= safe) {
        return *value;
    }
    if (const auto* value = std::get_if<std::int64_t>(&node.data);
        value && *value >= 0 && std::uint64_t(*value) <= safe) {
        return std::uint64_t(*value);
    }
    return {};
}

Value read_scalar(const Field& field,
                  const Node& node,
                  const ObjectLocation& location,
                  std::string_view path) {
    const auto r = location.memory_resource();
    auto bad = [&]() -> void {
        fail(r, "WIRE_INVALID_TYPE", location, path, field.kind.description());
    };
    if (std::holds_alternative<std::monostate>(node.data)) {
        if (field.is_nullable) {
            return Value(r);
        }
        bad();
    }
    const auto* text = std::get_if<String>(&node.data);
    switch (field.kind.type) {
    case Kind::Type::Id:
        if (auto value = read_id(node)) {
            return Value(r, *value);
        }
        break;
    case Kind::Type::Version:
    case Kind::Type::Long:
        if (auto value = read_signed(node)) {
            return Value(r, *value);
        }
        break;
    case Kind::Type::Integer:
        if (auto value = number_i64(node); value && *value >= INT32_MIN && *value <= INT32_MAX) {
            return Value(r, *value);
        }
        break;
    case Kind::Type::Boolean:
        if (const auto* value = std::get_if<bool>(&node.data)) {
            return Value(r, *value);
        }
        break;
    case Kind::Type::Text:
        if (text) {
            return Value(r, *text);
        }
        break;
    case Kind::Type::Decimal:
        if (text && text->size() <= 4096 && plain_decimal(*text)) {
            auto value = Decimal::from_str_exact(r, *text);
            if (value) {
                return Value(r, value.value());
            }
        }
        break;
    case Kind::Type::Float:
    case Kind::Type::Double:
        if (auto value = number_f64(node); value && std::isfinite(*value)) {
            if (field.kind.type != Kind::Type::Float) {
                return Value(r, *value);
            }
            const float narrowed = float(*value);
            if (std::isfinite(narrowed)) {
                return Value(r, double(narrowed));
            }
        }
        break;
    case Kind::Type::Date:
        if (text) {
            if (auto value = date(*text)) {
                return Value(r, *value);
            }
        }
        break;
    case Kind::Type::Time:
        if (text) {
            if (auto value = time(r, *text)) {
                return Value(r, *value);
            }
        }
        break;
    case Kind::Type::DateTime:
        if (text) {
            bool precision;
            if (auto value = date_time(*text, precision)) {
                if (precision) {
                    fail(r, "WIRE_TEMPORAL_PRECISION", location, path);
                }
                return Value(r, *value);
            }
        }
        break;
    case Kind::Type::Json:
        return Value(r, into_json(node, location, path));
    case Kind::Type::Reference:
    case Kind::Type::One:
    case Kind::Type::Many:
        break;
    }
    fail(r, "WIRE_INVALID_TYPE", location, path, field.kind.description());
}

Json write_scalar(const Field& field,
                  const Value& value,
                  const ObjectLocation& location,
                  std::string_view path) {
    const auto r = location.memory_resource();
    if (std::holds_alternative<std::monostate>(value.data)) {
        if (field.is_nullable) {
            return Json(r);
        }
        fail(r, "WIRE_INVALID_TYPE", location, path, field.kind.description());
    }
    const auto* signed_value = std::get_if<std::int64_t>(&value.data);
    const auto* text = std::get_if<String>(&value.data);
    auto integer_text = [&](auto number) {
        char buffer[32];
        auto end = std::to_chars(buffer, buffer + sizeof(buffer), number).ptr;
        return Json(r, std::string_view(buffer, std::size_t(end - buffer)));
    };
    switch (field.kind.type) {
    case Kind::Type::Id:
        if (const auto* id = std::get_if<std::uint64_t>(&value.data)) {
            return integer_text(*id);
        }
        if (signed_value && *signed_value >= 0) {
            return integer_text(*signed_value);
        }
        break;
    case Kind::Type::Version:
    case Kind::Type::Long:
        if (signed_value) {
            return integer_text(*signed_value);
        }
        break;
    case Kind::Type::Integer:
        if (signed_value && *signed_value >= INT32_MIN && *signed_value <= INT32_MAX) {
            return Json(r, *signed_value);
        }
        break;
    case Kind::Type::Text:
        if (text) {
            return Json(r, *text);
        }
        break;
    case Kind::Type::Boolean:
        if (const auto* boolean = std::get_if<bool>(&value.data)) {
            return Json(r, *boolean);
        }
        break;
    case Kind::Type::Decimal:
        if (const auto* decimal = std::get_if<Decimal>(&value.data)) {
            return Json(r, decimal->to_string(r));
        }
        break;
    case Kind::Type::Float:
    case Kind::Type::Double:
        if (const auto* number = std::get_if<double>(&value.data);
            number && std::isfinite(*number) &&
            (field.kind.type == Kind::Type::Double || double(float(*number)) == *number)) {
            return Json(r, *number);
        }
        break;
    case Kind::Type::Date:
        if (const auto* day = std::get_if<Date>(&value.data);
            day && day->year() >= 1 && day->year() <= 9999) {
            return Json(r, day->to_string(r));
        }
        break;
    case Kind::Type::Time:
        if (text) {
            if (auto clock = time(r, *text)) {
                return Json(r, *clock);
            }
        }
        break;
    case Kind::Type::DateTime:
        if (const auto* instant = std::get_if<Timestamp>(&value.data)) {
            auto encoded = timestamp_text(r, *instant);
            if (!encoded.empty()) {
                return Json(r, encoded);
            }
        }
        break;
    case Kind::Type::Json:
        if (const auto* json = std::get_if<Json>(&value.data)) {
            return Json(r, *json);
        }
        break;
    case Kind::Type::Reference:
    case Kind::Type::One:
    case Kind::Type::Many:
        break;
    }
    fail(r, "WIRE_INVALID_TYPE", location, path, field.kind.description());
}
}
