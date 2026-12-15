#pragma once
#include <teaql/runtime/checker_messages.hpp>
#include <teaql/runtime/detail/entity_json_node.hpp>
#include <teaql/core/detail/json_parser.hpp>
#include <teaql/core/detail/text.hpp>

namespace teaql::checker_messages::detail {
struct InvalidData {
    bool model;
};

[[noreturn]] inline void invalid_catalog() {
    throw InvalidData{false};
}

[[noreturn]] inline void invalid_model() {
    throw InvalidData{true};
}

inline RuntimeError invalid_error(Memory r, InvalidData error) {
    return RuntimeError::language(
        r, error.model ? "invalid Checker presentation model" : "invalid Checker message catalog");
}

inline Json strict_value(const entity_json::detail::Node& node) {
    auto r = node.memory_resource();
    return std::visit(
        [&](const auto& value) -> Json {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::same_as<T, entity_json::detail::Node::Object>) {
                Json::Object out(r);
                for (const auto& [key, child] : value) {
                    if (out.contains(key)) {
                        invalid_catalog();
                    }
                    out.emplace(key, strict_value(child));
                }
                return Json(r, out);
            }
            if constexpr (std::same_as<T, entity_json::detail::Node::Array>) {
                Json::Array out(r);
                for (const auto& child : value) {
                    out.emplace_back(strict_value(child));
                }
                return Json(r, out);
            }
            if constexpr (std::same_as<T, std::monostate>) {
                return Json(r);
            }
            if constexpr (!((std::same_as<T, entity_json::detail::Node::Object>) ||
                            (std::same_as<T, entity_json::detail::Node::Array>) ||
                            (std::same_as<T, std::monostate>))) {
                return Json(r, value);
            }
        },
        node.data);
}

inline Json strict_json(Memory r, std::string_view source) {
    try {
        teaql::detail::BasicJsonParser<entity_json::detail::Node, true> parser{r, source};
        parser.limits = teaql::detail::JsonReadLimits{128};
        auto value = parser.value();
        parser.whitespace();
        if (parser.pos != source.size()) {
            invalid_catalog();
        }
        return strict_value(value);
    } catch (const JsonParseError&) {
        invalid_catalog();
    }
}

inline const Json::Object& object(const Json& value, bool model = false) {
    auto* out = std::get_if<Json::Object>(&value.data);
    if (!out) {
        throw InvalidData{model};
    }
    return *out;
}

inline const Json* find(const Json::Object& value, std::string_view key) {
    auto found = value.find(key);
    return found == value.end() ? nullptr : &found->second;
}

inline std::string_view text(const Json* value, bool model = false, bool nonempty = false) {
    auto* out = value ? std::get_if<String>(&value->data) : nullptr;
    if (!out) {
        throw InvalidData{model};
    }
    if (nonempty) {
        std::string_view trimmed = *out;
        teaql::detail::trim(trimmed);
        if (trimmed.empty()) {
            throw InvalidData{model};
        }
    }
    return *out;
}

inline void keys(const Json::Object& value,
                 std::initializer_list<std::string_view> allowed,
                 bool model = false) {
    for (const auto& [key, unused] : value) {
        if (std::ranges::find(allowed, std::string_view(key)) == allowed.end()) {
            throw InvalidData{model};
        }
    }
}

inline bool control(unsigned codepoint) {
    return codepoint < 0x20 || (codepoint >= 0x7f && codepoint <= 0x9f);
}

inline String sanitize(Memory r, std::string_view input) {
    String output(r);
    for (std::size_t i = 0; i < input.size();) {
        auto start = i;
        unsigned first = static_cast<unsigned char>(input[i++]);
        unsigned codepoint = first;
        unsigned continuation = 0;
        if (first >= 0xc0) {
            continuation = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
            codepoint = first & (continuation == 1 ? 0x1f : continuation == 2 ? 0xf : 7);
        }
        for (unsigned j = 0; j < continuation && i < input.size(); ++j) {
            codepoint = (codepoint << 6) | (static_cast<unsigned char>(input[i++]) & 0x3f);
        }
        if (control(codepoint) || codepoint == 0xad || codepoint == 0x61c ||
            (codepoint >= 0x200b && codepoint <= 0x200f) ||
            (codepoint >= 0x2028 && codepoint <= 0x202e) ||
            (codepoint >= 0x2060 && codepoint <= 0x206f) || codepoint == 0xfeff) {
            output += ' ';
            continue;
        }
        output.append(input.substr(start, i - start));
    }
    std::string_view trimmed = output;
    teaql::detail::trim(trimmed);
    return String(trimmed, r);
}

MessageTemplate compile(Memory,
                        std::string_view,
                        std::span<const std::string_view> allowed,
                        std::span<const std::string_view> required);
MessageTemplate compile_rule(Memory, std::string_view rule, MessageShape, std::string_view source);
String default_word(Memory, Language, std::string_view);
}
