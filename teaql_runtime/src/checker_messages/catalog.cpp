#include "support.hpp"
#include <teaql/runtime/detail/checker_message_data.hpp>
#include <algorithm>

namespace teaql::checker_messages {
namespace detail {
MessageTemplate compile(Memory r,
                        std::string_view source,
                        std::span<const std::string_view> allowed,
                        std::span<const std::string_view> required) {
    auto trimmed = source;
    teaql::detail::trim(trimmed);
    if (trimmed.empty()) {
        invalid_catalog();
    }
    MessageTemplate out(r);
    String literal(r);
    auto flush = [&] {
        if (!literal.empty()) {
            out.nodes.emplace_back(false, literal);
            literal.clear();
        }
    };
    for (std::size_t i = 0; i < source.size();) {
        auto c = source[i++];
        if ((c == '{' || c == '}') && i < source.size() && source[i] == c) {
            literal += c;
            ++i;
            continue;
        }
        if (c == '{') {
            flush();
            auto start = i;
            while (i < source.size() && source[i] != '}') {
                if (source[i] == '{') {
                    invalid_catalog();
                }
                ++i;
            }
            if (i == source.size()) {
                invalid_catalog();
            }
            auto name = source.substr(start, i - start);
            if (std::ranges::find(allowed, name) == allowed.end()) {
                invalid_catalog();
            }
            out.nodes.emplace_back(true, name);
            ++i;
            continue;
        }
        if (c == '}') {
            invalid_catalog();
            continue;
        }
        literal += c;
    }
    flush();
    for (auto name : required) {
        if (!std::ranges::any_of(out.nodes, [&](const auto& node) {
                return node.argument && node.text == name;
            })) {
            invalid_catalog();
        }
    }
    return out;
}

MessageTemplate
compile_rule(Memory r, std::string_view rule, MessageShape shape, std::string_view source) {
    Vector<std::string_view> allowed(r), required(r);
    allowed.emplace_back("field");
    required.emplace_back("field");
    const auto set_allowed_fields = [&]() {
        if (rule == "checker.min" || rule == "checker.max") {
            allowed.emplace_back("system");
            allowed.emplace_back("input");
            required.emplace_back("system");
            return;
        }
        if (rule == "checker.minLength" || rule == "checker.maxLength") {
            for (auto name : {"system", "input_len", "unit"}) {
                allowed.emplace_back(name);
                required.emplace_back(name);
            }
            return;
        }
        if (rule != "checker.required" && rule != "checker.invalid") {
            for (auto name : {"system", "input", "input_len", "unit"}) {
                allowed.emplace_back(name);
            }
        }
    };
    set_allowed_fields();
    if (shape != MessageShape::One) {
        auto name = shape == MessageShape::Two ? "object" : "objectPath";
        allowed.emplace_back(name);
        required.emplace_back(name);
    }
    return compile(r, source, allowed, required);
}

String MessageTemplate::render(Memory r, const MessageArguments& arguments) const {
    String out(r);
    for (const auto& node : nodes) {
        if (!node.argument) {
            out += node.text;
            continue;
        }
        auto found = arguments.find(node.text);
        out += found == arguments.end() ? std::string_view("-") : std::string_view(found->second);
    }
    return out;
}

MessageLocale::MessageLocale(Memory r, const MessageLocale& other) : rules(r) {
    for (const auto& [key, value] : other.rules) {
        rules.emplace(std::pair{String(key.first, r), key.second}, MessageTemplate(r, value));
    }
    if (other.patterns) {
        patterns.emplace(r, *other.patterns);
    }
}

String default_word(Memory r, Language language, std::string_view key) {
    for (const auto& row : builtin_words) {
        if (row.language == language && row.key == key) {
            return String(row.value, r);
        }
    }
    throw std::logic_error("The builtin Checker vocabulary must be complete");
}
}

namespace {
MessageShape read_shape(std::string_view value) {
    if (value == "one") {
        return MessageShape::One;
    }
    if (value == "two") {
        return MessageShape::Two;
    }
    if (value == "deep") {
        return MessageShape::Deep;
    }
    detail::invalid_catalog();
}

const detail::BuiltinPatterns& builtin_pattern(Language language) {
    for (const auto& value : detail::builtin_patterns) {
        if (value.language == language) {
            return value;
        }
    }
    throw std::logic_error("The builtin Checker patterns must be complete");
}

detail::LocationPatterns read_patterns(Memory r,
                                       std::string_view reference,
                                       std::string_view item,
                                       std::string_view separator) {
    detail::LocationPatterns out(r);
    constexpr std::array<std::string_view, 1> reference_names{"relation"};
    constexpr std::array<std::string_view, 4> item_names{
        "relation", "position", "ordinal", "classifier"};
    out.reference = detail::compile(r, reference, reference_names, reference_names);
    out.item = detail::compile(r, item, item_names, reference_names);
    if (!std::ranges::any_of(out.item.nodes, [](const auto& node) {
            return node.argument && (node.text == "position" || node.text == "ordinal");
        })) {
        detail::invalid_catalog();
    }
    if (separator.empty()) {
        detail::invalid_catalog();
    }
    for (std::size_t i = 0; i < separator.size(); ++i) {
        auto byte = static_cast<unsigned char>(separator[i]);
        if (byte == '{' || byte == '}' || byte < 0x20 || byte == 0x7f ||
            (byte == 0xc2 && i + 1 < separator.size() &&
             static_cast<unsigned char>(separator[i + 1]) >= 0x80 &&
             static_cast<unsigned char>(separator[i + 1]) <= 0x9f)) {
            detail::invalid_catalog();
        }
    }
    out.separator = separator;
    return out;
}

String decimal_position(Memory r, UInt128 position) {
    std::array<char, 39> reversed{};
    std::size_t count = 0;
    do {
        std::uint64_t carry = 0;
        for (std::size_t i = position.words.size(); i != 0; --i) {
            auto value = (carry << 32) | position.words[i - 1];
            position.words[i - 1] = std::uint32_t(value / 10);
            carry = value % 10;
        }
        reversed[count++] = char('0' + carry);
    } while (std::ranges::any_of(position.words, [](auto word) {
        return word != 0;
    }));
    String out(r);
    out.reserve(count);
    while (count != 0) {
        out += reversed[--count];
    }
    return out;
}
}

String ordinal(Memory r, UInt128 position) {
    auto out = decimal_position(r, position);
    auto last = unsigned(out.back() - '0');
    auto hundred = last;
    if (out.size() > 1) {
        hundred += unsigned(out[out.size() - 2] - '0') * 10;
    }
    if (hundred >= 11 && hundred <= 13) {
        out += "th";
        return out;
    }
    out += last == 1 ? "st" : last == 2 ? "nd" : last == 3 ? "rd" : "th";
    return out;
}

String ordinal(Memory r, std::uint64_t position) {
    return ordinal(r, UInt128::from_u64(position));
}

MessageSelection::MessageSelection(Memory r, Language value, detail::MessageTemplate source)
    : language(value), template_(r, std::move(source)) {}

MessageSelection::MessageSelection(Memory r, const MessageSelection& other)
    : language(other.language), template_(r, other.template_) {}

CheckerMessageCatalog::CheckerMessageCatalog(Memory r) : locales_(r) {}

CheckerMessageCatalog::CheckerMessageCatalog(Memory r, const CheckerMessageCatalog& other)
    : locales_(other.locales_, r), application_(other.application_) {}

CheckerMessageCatalog CheckerMessageCatalog::builtin(Memory r) {
    CheckerMessageCatalog out(r);
    out.application_ = false;
    return out;
}

Result<CheckerMessageCatalog, RuntimeError>
CheckerMessageCatalog::from_json(Memory r, std::string_view source) {
    using Output = Result<CheckerMessageCatalog, RuntimeError>;
    try {
        auto value = detail::strict_json(r, source);
        const auto& root = detail::object(value);
        if (root.size() != 3 ||
            detail::text(detail::find(root, "schema")) != "teaql.checker-messages/v1" ||
            detail::text(detail::find(root, "defaultLocale")) != "en") {
            detail::invalid_catalog();
        }
        auto* locales = detail::find(root, "locales");
        if (!locales) {
            detail::invalid_catalog();
        }
        CheckerMessageCatalog out(r);
        for (const auto& [code, raw] : detail::object(*locales)) {
            auto language = language_from_code(code);
            if (!language) {
                detail::invalid_catalog();
            }
            const auto& entry = detail::object(raw);
            detail::keys(entry, {"rules", "locationPatterns"});
            detail::MessageLocale locale(r);
            if (auto* rules = detail::find(entry, "rules")) {
                for (const auto& [rule, shapes] : detail::object(*rules)) {
                    if (!rule.starts_with("checker.") || rule.size() == 8) {
                        detail::invalid_catalog();
                    }
                    for (const auto& [shape_name, text] : detail::object(shapes)) {
                        auto shape = read_shape(shape_name);
                        auto compiled = detail::compile_rule(r, rule, shape, detail::text(&text));
                        locale.rules.emplace(std::pair{String(rule, r), shape},
                                             std::move(compiled));
                    }
                }
            }
            if (auto* raw_patterns = detail::find(entry, "locationPatterns")) {
                const auto& patterns = detail::object(*raw_patterns);
                if (patterns.size() != 3) {
                    detail::invalid_catalog();
                }
                locale.patterns.emplace(
                    read_patterns(r,
                                  detail::text(detail::find(patterns, "reference")),
                                  detail::text(detail::find(patterns, "item")),
                                  detail::text(detail::find(patterns, "separator"))));
            }
            if (!out.locales_.emplace(*language, std::move(locale)).second) {
                detail::invalid_catalog();
            }
        }
        return Output::ok(r, std::move(out));
    } catch (detail::InvalidData error) {
        return Output::err(r, detail::invalid_error(r, error));
    }
}

std::optional<MessageSelection>
CheckerMessageCatalog::lookup(Language language, std::string_view rule, MessageShape shape) const {
    auto r = memory_resource();
    if (!application_) {
        for (const auto& row : detail::builtin_rules) {
            if (row.language == language && row.rule == rule && row.shape == shape) {
                return MessageSelection(
                    r, language, detail::compile_rule(r, rule, shape, row.text));
            }
        }
        return {};
    }
    if (auto locale = locales_.find(language); locale != locales_.end()) {
        auto value = locale->second.rules.find(std::pair{String(rule, r), shape});
        if (value != locale->second.rules.end()) {
            return MessageSelection(r, language, detail::MessageTemplate(r, value->second));
        }
    }
    return {};
}

MessageSelection
CheckerMessageCatalog::select(Language language, std::string_view rule, MessageShape shape) const {
    auto fallback = builtin(memory_resource());
    for (auto candidate : {language, Language::English}) {
        if (auto selected = lookup(candidate, rule, shape)) {
            return std::move(*selected);
        }
        if (auto selected = fallback.lookup(candidate, rule, shape)) {
            return std::move(*selected);
        }
    }
    return std::move(*fallback.lookup(language, "checker.invalid", shape));
}

std::optional<detail::LocationPatterns> CheckerMessageCatalog::patterns(Language language) const {
    if (auto locale = locales_.find(language);
        locale != locales_.end() && locale->second.patterns) {
        return detail::LocationPatterns(memory_resource(), *locale->second.patterns);
    }
    return {};
}

String
CheckerMessageCatalog::reference(Memory r, Language language, std::string_view relation) const {
    auto source = patterns(language);
    detail::MessageTemplate pattern(r);
    const auto select_arguments = [&]() {
        if (source) {
            pattern = detail::MessageTemplate(r, source->reference);
            return;
        }
        constexpr std::array<std::string_view, 1> names{"relation"};
        pattern = detail::compile(r, builtin_pattern(language).reference, names, names);
    };
    select_arguments();
    MessageArguments args(r);
    args.emplace("relation", relation);
    return pattern.render(r, args);
}

String CheckerMessageCatalog::item(Memory r,
                                   Language language,
                                   std::string_view relation,
                                   std::size_t index,
                                   std::string_view classifier) const {
    auto source = patterns(language);
    detail::MessageTemplate pattern(r);
    const auto select_template = [&]() {
        if (source) {
            pattern = detail::MessageTemplate(r, source->item);
            return;
        }
        constexpr std::array<std::string_view, 4> allowed{
            "relation", "position", "ordinal", "classifier"};
        constexpr std::array<std::string_view, 1> required{"relation"};
        pattern = detail::compile(r, builtin_pattern(language).item, allowed, required);
    };
    select_template();
    auto position = UInt128::from_u64(index);
    std::uint64_t carry = 1;
    for (auto& word : position.words) {
        carry += word;
        word = std::uint32_t(carry);
        carry >>= 32;
    }
    MessageArguments args(r);
    args.emplace("relation", relation);
    args.emplace("position", decimal_position(r, position));
    args.emplace("ordinal", ordinal(r, position));
    args.emplace("classifier", classifier);
    return pattern.render(r, args);
}

String CheckerMessageCatalog::separator(Memory r, Language language) const {
    if (auto source = patterns(language)) {
        return String(source->separator, r);
    }
    return String(builtin_pattern(language).separator, r);
}
}
