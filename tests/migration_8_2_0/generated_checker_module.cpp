#include <array>
#include <iostream>
#include <memory_resource>
import teaql_runtime;

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    EntityValues values(std::allocator_arg, Allocator(r));
    values.insert_named("score", Value(r, std::int64_t(7)));
    CheckResults results(r);
    auto location = ObjectLocation::root(r);
    GeneratedFieldChecks::check_numeric_bounds<std::int64_t>(
        values, "score", 1, 4, location, results);
    if (results.size() != 1 || results[0].rule != CheckRule::Max) {
        throw std::runtime_error("Imported Checker helpers must retain their complete definitions");
    }
    std::cout << "Imported generated Checker helpers passed\n";
}
