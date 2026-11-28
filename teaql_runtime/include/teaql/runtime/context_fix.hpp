#pragma once
#include <teaql/runtime/checker.hpp>
#include <map>
#include <utility>

namespace teaql {
// This is a synchronous borrow for one resolver call. Retention requires copies.
struct ContextFixInput {
    std::string_view entity;
    std::string_view field;
    std::string_view function;
    std::span<const String> arguments;
    CheckObjectStatus status;
    Timestamp now;
};

// Provider failures deliberately carry no diagnostic payload or nested cause.
struct ContextFixError {
    bool operator==(const ContextFixError&) const = default;
};

class ContextFixResolver {
public:
    virtual ~ContextFixResolver() = default;
    virtual Result<Value, ContextFixError> resolve(const UserContext& user_context,
                                                   const ContextFixInput&) const = 0;
};

namespace detail {
enum class ContextFixShape { Scalar, Optional, List, Map };

template <class T>
struct ContextFixTarget {
    static constexpr auto shape = ContextFixShape::Scalar;
};

template <class T>
struct ContextFixTarget<std::optional<T>> {
    static constexpr auto shape = ContextFixShape::Optional;
    using element = T;
};

template <class T>
struct ContextFixTarget<Vector<T>> {
    static constexpr auto shape = ContextFixShape::List;
    using element = T;
};

template <class T>
struct ContextFixTarget<std::pmr::map<String, T, std::less<>>> {
    static constexpr auto shape = ContextFixShape::Map;
    using element = T;
};

template <class>
inline constexpr bool unsupported_context_fix_target = false;
}

// Applications may specialize this JSON conversion for their Context-owned
// types. It is separate from generated entity conversion: serde input does not
// fill required defaults, coerce booleans or accept numeric strings as integers.
template <class T>
struct ContextFixDecoder {
    static std::optional<T> decode(Memory memory, const Json& value) {
        using Target = detail::ContextFixTarget<T>;
        if constexpr (Target::shape == detail::ContextFixShape::Optional) {
            if (std::holds_alternative<std::monostate>(value.data)) {
                return std::optional<T>(std::in_place, std::nullopt);
            }
            auto converted = ContextFixDecoder<typename Target::element>::decode(memory, value);
            if (converted) {
                return T(std::move(*converted));
            }
        } else if constexpr (Target::shape == detail::ContextFixShape::List) {
            if (const auto* items = std::get_if<Json::Array>(&value.data)) {
                T output(memory);
                output.reserve(items->size());
                for (const auto& item : *items) {
                    auto converted =
                        ContextFixDecoder<typename Target::element>::decode(memory, item);
                    if (!converted) {
                        return {};
                    }
                    output.emplace_back(std::move(*converted));
                }
                return output;
            }
        } else if constexpr (Target::shape == detail::ContextFixShape::Map) {
            if (const auto* items = std::get_if<Json::Object>(&value.data)) {
                T output(memory);
                for (const auto& [name, item] : *items) {
                    auto converted =
                        ContextFixDecoder<typename Target::element>::decode(memory, item);
                    if (!converted) {
                        return {};
                    }
                    output.emplace(String(name, memory), std::move(*converted));
                }
                return output;
            }
        } else if constexpr (std::same_as<T, Json>) {
            return Json(memory, value);
        } else if constexpr (std::same_as<T, String>) {
            if (const auto* text = std::get_if<String>(&value.data)) {
                return String(*text, memory);
            }
        } else if constexpr (std::same_as<T, bool>) {
            if (const auto* boolean = std::get_if<bool>(&value.data)) {
                return *boolean;
            }
        } else if constexpr (std::integral<T> && !std::same_as<T, char>) {
            if (const auto* number = std::get_if<std::int64_t>(&value.data);
                number && std::in_range<T>(*number)) {
                return static_cast<T>(*number);
            }
            if (const auto* number = std::get_if<std::uint64_t>(&value.data);
                number && std::in_range<T>(*number)) {
                return static_cast<T>(*number);
            }
        } else if constexpr (std::floating_point<T>) {
            if (const auto* number = std::get_if<double>(&value.data)) {
                return static_cast<T>(*number);
            }
            if (const auto* number = std::get_if<std::int64_t>(&value.data)) {
                return static_cast<T>(*number);
            }
            if (const auto* number = std::get_if<std::uint64_t>(&value.data)) {
                return static_cast<T>(*number);
            }
        } else if constexpr (std::same_as<T, Decimal>) {
            return Decimal::from_json_value(value);
        } else if constexpr (std::same_as<T, Date>) {
            if (const auto* text = std::get_if<String>(&value.data)) {
                return Date::parse(*text);
            }
        } else if constexpr (std::same_as<T, Timestamp>) {
            return Timestamp::from_json_value(value);
        } else if constexpr (requires { T::from_json_value(memory, value); }) {
            auto converted = T::from_json_value(memory, value);
            if (converted) {
                return std::move(converted).value();
            }
        } else {
            static_assert(detail::unsupported_context_fix_target<T>,
                          "Provide ContextFixDecoder for a Context-owned JSON target type");
        }
        return {};
    }
};
}
