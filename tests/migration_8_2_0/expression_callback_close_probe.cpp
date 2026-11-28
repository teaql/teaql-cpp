#include <teaql/runtime/entity_expression.hpp>
#include <cstdlib>
#include <exception>
#include <string_view>

int main(int argc, char** argv) {
    using namespace teaql;
    if (argc != 2) {
        return 2;
    }
    std::set_terminate([] {
        std::_Exit(86);
    });
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto destination_user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto destination = destination_user_context->memory_resource();
    auto expression =
        RuntimeExpression<String>::value(r, String("Long Context-owned callback payload", r))
            .with_path(ExpressionPath::root(r, "E::node(<root>)"));
    try {
        if (std::string_view(argv[1]) == "map") {
            (void)expression.map([&](String) {
                user_context.reset();
                return 7;
            });
        } else if (std::string_view(argv[1]) == "and_then") {
            (void)expression.andThen("name", "getName", [&](String) {
                user_context.reset();
                return RuntimeExpression<int>::value(destination, 7);
            });
        } else if (std::string_view(argv[1]) == "fallback") {
            auto empty = RuntimeExpression<String>::null(r).with_path(
                ExpressionPath::root(r, "E::node(<root>)"));
            (void)empty.orElseIfNull([&] {
                String result("Long Context-owned fallback payload", r);
                user_context.reset();
                return result;
            });
        } else {
            return 3;
        }
    } catch (const std::exception&) {
        return 17;
    }
    return 18;
}
