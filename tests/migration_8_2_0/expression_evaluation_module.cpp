#include <cstdint>
#include <iostream>
#include <memory_resource>
#include <optional>
#include <string_view>
#include <type_traits>
import teaql_runtime;

int main() {
    using namespace teaql;
    static_assert(std::is_trivially_destructible_v<ExpressionEvaluation<std::int64_t>>);
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    using Integer = RuntimeExpression<std::int64_t>;
    auto expression = Integer::value(r, 7).with_path(ExpressionPath::root(r, "E::node(<root>)"));
    auto result = expression.tryEval();
    if (!result.isOk() || !result.value() || *result.value() != 7) {
        return 1;
    }
    auto missing = Integer::not_loaded(r, "business_value", "discarded")
                       .with_path(ExpressionPath::root(r, "E::node(<root>)")
                                      .member_as("business_value", "getBusinessValue"));
    auto failure = missing.tryEval();
    if (!failure.isErr() || failure.error().to_wire(r).instance_path != "/businessValue") {
        return 2;
    }
    bool threw = false;
    try {
        (void)missing.unwrap();
    } catch (const ExpressionLogicError& error) {
        threw = error.diagnostic().break_point == "business_value" &&
                std::string_view(error.what()).find("getBusinessValue()<broken>.unwrap()") !=
                    std::string_view::npos;
    }
    if (!threw) {
        return 3;
    }
    user_context.reset();
    bool closed = false;
    try {
        (void)result.isOk();
    } catch (const ReferenceError&) {
        closed = true;
    }
    if (!closed) {
        return 4;
    }
    std::cout << "Imported runtime E results and diagnostics retain Context boundaries\n";
}
