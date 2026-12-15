#include <teaql/core/json.hpp>
#include <teaql/core/detail/json_parser.hpp>
#include <teaql/core/detail/number_text.hpp>
#include <teaql/memory/scoped.hpp>
#include <charconv>
#include <cmath>
#include <stdexcept>

namespace teaql {
Json::Json(Memory r, double v) : Json(r) {
    if (std::isfinite(v)) {
        data = v;
    }
}

Json::Json(Memory r, const Array& a) : Json(r) {
    Array copy(r);
    copy.reserve(a.size());
    for (const auto& v : a) {
        copy.emplace_back(v);
    }
    data = std::move(copy);
}

Json::Json(Memory r, const Object& o) : Json(r) {
    Object copy(r);
    for (const auto& [k, v] : o) {
        copy.emplace(k, v);
    }
    data = std::move(copy);
}

Json::Json(Memory r, const Json& v) : Json(r) {
    std::visit(
        [&](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, String> || std::same_as<T, Array> ||
                          std::same_as<T, Object>) {
                Json copy(r, item);
                data = std::move(copy.data);
            }
            if constexpr (!(std::same_as<T, String> || std::same_as<T, Array> ||
                            std::same_as<T, Object>)) {
                data = item;
            }
        },
        v.data);
}

Json::Json(Memory r, Json&& v) : Json(r) {
    if (r == v.resource_) {
        data = std::move(v.data);
        return;
    }
    Json copy(r, std::as_const(v));
    data = std::move(copy.data);
}

Json& Json::operator=(Json&& v) {
    return detail::assign_scoped(*this, std::move(v));
}

namespace {
using Parser = detail::BasicJsonParser<Json>;

void quoted(String& out, std::string_view s) {
    constexpr char hex[] = "0123456789abcdef";
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            const auto append_character = [&]() {
                if (c < 32) {
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 15];
                    return;
                }
                out += char(c);
            };
            append_character();
        }
    }
    out += '"';
}

void dump_into(String& out, const Json& v) {
    std::visit(
        [&](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, std::monostate>) {
                out += "null";
            }
            if constexpr (std::same_as<T, bool>) {
                out += item ? "true" : "false";
            }
            if constexpr (std::same_as<T, double>) {
                detail::append_float(out, item, true);
            }
            if constexpr ((std::is_arithmetic_v<T>) && !std::same_as<T, bool> &&
                          !std::same_as<T, double>) {
                char buffer[64];
                auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), item);
                if (ec != std::errc{}) {
                    throw std::runtime_error("JSON number formatting failed");
                }
                out.append(buffer, end);
            }
            if constexpr (std::same_as<T, String>) {
                quoted(out, item);
            }
            if constexpr (std::same_as<T, Json::Array>) {
                out += '[';
                bool comma = false;
                for (const auto& e : item) {
                    if (comma) {
                        out += ',';
                    }
                    dump_into(out, e);
                    comma = true;
                }
                out += ']';
            }
            if constexpr (std::same_as<T, Json::Object>) {
                out += '{';
                bool comma = false;
                for (const auto& [k, e] : item) {
                    if (comma) {
                        out += ',';
                    }
                    quoted(out, k);
                    out += ':';
                    dump_into(out, e);
                    comma = true;
                }
                out += '}';
            }
        },
        v.data);
}
}

std::optional<Json> Json::parse(Memory r, std::string_view s) {
    auto result = parse_result(r, s);
    if (!result) {
        return {};
    }
    return std::move(result).value();
}

Result<Json, JsonParseError> Json::parse_result(Memory r, std::string_view s) {
    try {
        Parser p{r, s};
        auto result = p.value();
        p.whitespace();
        if (p.pos != s.size()) {
            p.fail("trailing characters", true);
        }
        return Result<Json, JsonParseError>::ok(r, std::move(result));
    } catch (const JsonParseError& e) {
        return Result<Json, JsonParseError>::err(r, e);
    }
}

String JsonParseError::to_string(Memory r) const {
    String out(message, r);
    out += " at line ";
    char buffer[32];
    auto end = std::to_chars(buffer, buffer + sizeof(buffer), line).ptr;
    out.append(buffer, end);
    out += " column ";
    end = std::to_chars(buffer, buffer + sizeof(buffer), column).ptr;
    out.append(buffer, end);
    return out;
}

String Json::dump(Memory r) const {
    String out(r);
    dump_into(out, *this);
    return out;
}
}
