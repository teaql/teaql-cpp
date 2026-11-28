#include <teaql/runtime/entity_expression.hpp>
#include <iostream>

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    using Integer = RuntimeExpression<std::int64_t>;
    auto unbound = Integer::not_loaded(r, "fallback_member", "discarded")
                       .with_default_path(JsonFieldNamingProfile::SnakeCase);
    auto result = unbound.tryEval();
    {
        auto wire = result.error().to_wire(r);
        if (wire.break_point != "fallback_member" || !wire.location.empty() ||
            wire.expression_with_broken_point != "E::entity(<root>).tryEval()") {
            return 1;
        }
    }
    auto bound =
        Integer::not_loaded(r, "unit_price", "discarded")
            .with_path(
                ExpressionPath::root(r, "E::item(<root>)").member_as("unit_price", "getUnitPrice"),
                JsonFieldNamingProfile::SnakeCase)
            .with_default_path(JsonFieldNamingProfile::PascalCase);
    {
        auto kept = bound.tryEval().error().to_wire(r);
        if (kept.instance_path != "/unit_price" ||
            kept.expression_with_broken_point !=
                "E::item(<root>).getUnitPrice()<broken>.tryEval()") {
            return 2;
        }
    }
    user_context.reset();
    bool rejected = false;
    try {
        (void)bound.with_default_path(JsonFieldNamingProfile::CamelCase);
    } catch (const ReferenceError&) {
        rejected = true;
    }
    if (!rejected) {
        return 3;
    }
    std::cout << "Default E construction retains bound paths, profiles and Context lifetime\n";
}
