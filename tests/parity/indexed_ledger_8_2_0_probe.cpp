#include "indexed_mutation_values_observer_std.hpp"
#ifdef TEAQL_INDEXED_LEDGER_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/entity_runtime_debug.hpp>
#endif
#include "indexed_ledger_observer.hpp"

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    std::string line;
    while (std::getline(std::cin, line)) {
        auto user_context = global.make_user_context();
        auto r = user_context->memory_resource();
        auto input = Json::parse(r, line);
        if (!input) {
            return 2;
        }
        auto output = indexed_ledger_fixture::text(
                          indexed_ledger_fixture::field(input.value(), "kind")) == "ledger"
                          ? indexed_ledger_fixture::ledger(r, input.value())
                          : indexed_ledger_fixture::registry(r, input.value());
        std::cout << output.dump(r) << '\n';
    }
}
