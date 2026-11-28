#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/secure_random.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace teaql {
namespace {
bool finite_json(const Json& value) {
    return std::visit(
        [](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, double>) {
                return std::isfinite(item);
            } else if constexpr (std::same_as<T, Json::Array>) {
                return std::ranges::all_of(item, finite_json);
            } else if constexpr (std::same_as<T, Json::Object>) {
                return std::ranges::all_of(item, [](const auto& member) {
                    return finite_json(member.second);
                });
            } else {
                return true;
            }
        },
        value.data);
}

bool finite(const Value& value) {
    return std::visit(
        [](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, double>) {
                return std::isfinite(item);
            } else if constexpr (std::same_as<T, Value::List>) {
                return std::ranges::all_of(item, finite);
            } else if constexpr (std::same_as<T, Value::Object>) {
                return std::ranges::all_of(item, [](const auto& member) {
                    return finite(member.second);
                });
            } else if constexpr (std::same_as<T, Json>) {
                return finite_json(item);
            } else {
                return true;
            }
        },
        value.data);
}
}

Result<Value, ContextFixError> UserContext::resolve_context_fix(std::string_view entity,
                                                                std::string_view field,
                                                                std::string_view function,
                                                                std::span<const String> arguments,
                                                                CheckObjectStatus status) const {
    check_public();
    const auto memory = memory_resource();
    using Output = Result<Value, ContextFixError>;
    const ContextFixResolver* resolver = nullptr;
    std::optional<detail::CheckerCallScope> owner_call;
    if (context_fix_resolver_) {
        resolver = &context_fix_resolver_->get();
        auto origin = context_fix_resolver_->origin_memory_resource();
        if (origin != memory) {
            owner_call.emplace(detail::resource_arena(origin));
        }
    }
    try {
        const ContextFixInput input{entity, field, function, arguments, status, fix_time()};
        auto result = [&]() -> Output {
            if (resolver) {
                return resolver->resolve(*this, input);
            }
            if (function == "now") {
                return Output::ok(memory, Value(memory, input.now.as_millis()));
            }
            if (function == "uniStr") {
                std::array<std::uint8_t, 16> random{};
                detail::fill_secure_random(random);
                String text(arguments.empty() ? std::string_view{}
                                              : std::string_view(arguments.front()),
                            memory);
                constexpr std::string_view hex = "0123456789abcdef";
                for (auto byte : random) {
                    text += hex[byte >> 4];
                    text += hex[byte & 15];
                }
                return Output::ok(memory, Value(memory, std::move(text)));
            }
            return Output::err(memory, ContextFixError{});
        }();
        if (result && finite(result.value())) {
            return result;
        }
    } catch (const ReferenceError&) {
        throw;
    } catch (...) {
        // Provider/entropy exceptions cannot turn into public causes or payloads.
    }
    return Output::err(memory, ContextFixError{});
}
}
