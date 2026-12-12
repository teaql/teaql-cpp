#include "order_item.hpp"
#include <charconv>
#include <iostream>

namespace {
std::int64_t number(std::string_view text) {
    std::int64_t value;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) {
        throw std::invalid_argument("invalid integer");
    }
    return value;
}

template <class T>
T get(teaql::Result<T, teaql::entity_json::Error> result) {
    if (!result) {
        throw std::runtime_error(std::string(result.error().code));
    }
    return std::move(result).value();
}
}

int main(int argc, char** argv) {
    using namespace teaql;
    namespace ref = object_reference;
    try {
        GlobalContext global;
        ref::Configuration(global).enable_default().install();
        UserContext user_context(global);
        std::string_view op = argc > 1 ? argv[1] : "";
        if (op == "issue" && argc == 5) {
            ref::Identity identity(number(argv[3]), number(argv[4]));
            std::cout << user_context.protect_object_reference(argv[2], identity) << '\n';
            return 0;
        }
        std::string input(std::istreambuf_iterator<char>(std::cin), {});
        if (op == "restore" && argc == 3) {
            const auto& identity = user_context.restore_object_reference(input, argv[2]);
            std::cout << identity.id() << ' ' << identity.version() << '\n';
            return 0;
        }
        using object_reference_test::OrderItem;
        object_reference_test::install(user_context);
        if (op == "write-json" && argc == 2) {
            auto row = get(user_context.decode_entity_json<OrderItem>(
                input, JsonFieldNamingProfile::CamelCase));
            std::cout << get(ref::write(user_context, row)) << '\n';
            return 0;
        }
        if (op == "read-json" && argc == 2) {
            auto row = get(ref::read<OrderItem>(user_context, input));
            std::cout << get(user_context.encode_entity_json(row,
                                                             JsonFieldNamingProfile::CamelCase))
                      << '\n';
            return 0;
        }
        return 1;
    } catch (const ObjectReferenceError& error) {
        std::cerr << error.what() << '\n';
        return std::string_view(error.what()) == "REFERENCE_INVALID" ? 2 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
