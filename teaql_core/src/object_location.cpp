#include <teaql/core/object_location.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/uppercase_tables.hpp>
#include <algorithm>
#include <charconv>

namespace teaql {
namespace {
char32_t next_codepoint(std::string_view text, std::size_t& i) {
    auto byte = static_cast<unsigned char>(text[i++]);
    char32_t code = byte;
    if (byte < 0x80) {
        return code;
    }
    unsigned count = byte >= 0xF0 && byte <= 0xF4   ? 3
                     : byte >= 0xE0 && byte <= 0xEF ? 2
                     : byte >= 0xC2 && byte <= 0xDF ? 1
                                                    : 0;
    if (!count || i + count > text.size()) {
        throw std::invalid_argument("Invalid UTF-8 in object location");
    }
    code &= (1u << (6 - count)) - 1;
    for (unsigned j = 0; j < count; ++j) {
        auto next = static_cast<unsigned char>(text[i++]);
        if ((next & 0xC0) != 0x80) {
            throw std::invalid_argument("Invalid UTF-8 in object location");
        }
        code = (code << 6) | (next & 63);
    }
    if ((count == 1 && code < 0x80) || (count == 2 && code < 0x800) ||
        (count == 3 && code < 0x10000) || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
        throw std::invalid_argument("Invalid UTF-8 in object location");
    }
    return code;
}

void append_codepoint(String& out, char32_t c) {
    if (c < 0x80) {
        out += char(c);
        return;
    }
    if (c < 0x800) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 63));
        return;
    }
    if (c < 0x10000) {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 63));
        out += char(0x80 | (c & 63));
        return;
    }
    out += char(0xF0 | (c >> 18));
    out += char(0x80 | ((c >> 12) & 63));
    out += char(0x80 | ((c >> 6) & 63));
    out += char(0x80 | (c & 63));
}

String uppercase_initial(Memory r, std::string_view text) {
    String out(r);
    out.reserve(text.size());
    std::size_t i = 0;
    if (i < text.size()) {
        auto code = next_codepoint(text, i);
        auto expanded = std::lower_bound(detail::uppercase_expansions.begin(),
                                         detail::uppercase_expansions.end(),
                                         code,
                                         [](const auto& e, char32_t c) {
                                             return e.from < c;
                                         });
        if (expanded != detail::uppercase_expansions.end() && expanded->from == code) {
            for (auto c : expanded->to) {
                if (c) {
                    append_codepoint(out, c);
                }
            }
            out += text.substr(i);
            return out;
        }
        auto range = std::lower_bound(detail::uppercase_ranges.begin(),
                                      detail::uppercase_ranges.end(),
                                      code,
                                      [](const auto& e, char32_t c) {
                                          return e.last < c;
                                      });
        if (range != detail::uppercase_ranges.end() && code >= range->first &&
            (code - range->first) % range->step == 0) {
            code = char32_t(std::int64_t(code) + range->delta);
        }
        append_codepoint(out, code);
    }
    out += text.substr(i);
    return out;
}

void append_index(String& out, std::size_t value) {
    char buffer[3 * sizeof(std::size_t)];
    auto result = std::to_chars(std::begin(buffer), std::end(buffer), value);
    out.append(buffer, result.ptr);
}

String render_name(Memory r, std::string_view name, JsonFieldNamingProfile profile) {
    if (profile == JsonFieldNamingProfile::SnakeCase) {
        return String(name, r);
    }
    String result(r);
    std::size_t start = 0;
    bool first = true;
    for (;;) {
        auto end = name.find('_', start);
        auto part = name.substr(start, end == name.npos ? name.size() - start : end - start);
        const auto append_part = [&]() {
            if (first) {
                result += part;
                return;
            }
            result += uppercase_initial(r, part);
        };
        append_part();
        first = false;
        if (end == name.npos) {
            break;
        }
        start = end + 1;
    }
    return profile == JsonFieldNamingProfile::PascalCase ? uppercase_initial(r, result)
                                                         : std::move(result);
}

}

String json_field_name(Memory r, std::string_view name, JsonFieldNamingProfile profile) {
    return render_name(r, name, profile);
}

Result<JsonFieldNamingProfile, String> json_field_naming_from_model_value(Memory r,
                                                                          std::string_view value) {
    using R = Result<JsonFieldNamingProfile, String>;
    if (value.empty() || value == "camelCase") {
        return R::ok(r, JsonFieldNamingProfile::CamelCase);
    }
    if (value == "snake_case") {
        return R::ok(r, JsonFieldNamingProfile::SnakeCase);
    }
    if (value == "PascalCase") {
        return R::ok(r, JsonFieldNamingProfile::PascalCase);
    }
    String message("unsupported json_field_naming: ", r);
    message += value;
    return R::err(r, std::move(message));
}

String ObjectLocation::model_path(Memory r) const {
    String out(r);
    for (const auto& segment : segments_) {
        if (auto* name = std::get_if<String>(&segment.data)) {
            if (!out.empty()) {
                out += '.';
            }
            out += *name;
            continue;
        }
        out += '[';
        append_index(out, std::get<std::size_t>(segment.data));
        out += ']';
    }
    return out;
}

String ObjectLocation::to_string(Memory r) const {
    if (is_root()) {
        return String("$", r);
    }
    String out(r);
    bool first = true;
    for (const auto& segment : segments_) {
        const auto append_path_component = [&]() {
            if (auto* name = std::get_if<String>(&segment.data)) {
                if (!first) {
                    out += '.';
                }
                out += *name;
                return;
            }
            out += '[';
            append_index(out, std::get<std::size_t>(segment.data));
            out += ']';
        };
        append_path_component();
        first = false;
    }
    return out;
}

String ObjectLocation::instance_path_with(Memory r, JsonFieldNamingProfile profile) const {
    String out(r);
    for (const auto& segment : segments_) {
        out += '/';
        if (auto* name = std::get_if<String>(&segment.data)) {
            for (auto c : render_name(r, *name, profile)) {
                if (c == '~') {
                    out += "~0";
                    continue;
                }
                if (c == '/') {
                    out += "~1";
                    continue;
                }
                out += c;
            }
            continue;
        }
        append_index(out, std::get<std::size_t>(segment.data));
    }
    return out;
}

Json WireLocationSegment::to_json(Memory r) const {
    auto out = detail::model_json(r);
    if (auto* name = std::get_if<String>(&data)) {
        detail::model_put(out, "kind", "property");
        detail::model_put(out, "name", *name);
        return out;
    }
    detail::model_put(out, "kind", "index");
    detail::model_put(out, "index", std::get<std::size_t>(data));
    return out;
}

}
