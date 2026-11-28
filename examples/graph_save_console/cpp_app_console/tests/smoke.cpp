#include "business.hpp"
#include <iostream>

int main() {
    ::teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    ::cpp_graph_save::setup(*user_context);
    const auto& rows = teaql_application::loadEntities(*user_context);
    for (const auto& entity : rows.data) {
        const auto id = teaql_application::readIdentity(entity);
        const auto version = entity.version();
        const auto& unchanged = teaql_application::updateEntity(
            *user_context,
            id,
            "Verify the application Save path without a business field change",
            [](auto&) {});
        if (unchanged.id() != id || unchanged.version() != version) {
            throw std::runtime_error("A no-op Save changed the persisted identity or version");
        }
    }
    std::cout << "Console smoke passed\n";
}
