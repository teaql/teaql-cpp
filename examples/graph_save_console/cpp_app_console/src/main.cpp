#include "business.hpp"
#include <iostream>

int main() {
    ::teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    ::cpp_graph_save::setup(*user_context);
    const auto& rows = teaql_application::loadEntities(*user_context);
    for (const auto& entity : rows.data) {
        std::cout << teaql_application::readIdentity(entity) << '\n';
    }
    std::cout << "Loaded " << rows.data.size() << " entities\n";
}
