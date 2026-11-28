#include "indexed_mutation_values_observer_std.hpp"
#ifdef TEAQL_SHARED_DESCRIPTORS_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/core/meta_debug.hpp>
#endif
#include "shared_descriptors_observer.hpp"

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    std::string line;
    while (std::getline(std::cin, line)) {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        auto input = Json::parse(memory, line);
        if (!input) {
            return 2;
        }
        std::cout << shared_descriptors_fixture::evaluate(memory, input.value()).dump(memory)
                  << '\n';
    }
}
