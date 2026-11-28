#include <cstdint>
#include <map>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
import teaql_runtime;

int main() {
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& command =
        user_context->make<teaql::RecoverCommand>("Document", std::uint64_t(7), std::int64_t(-6));
    command.value("name", "Corrected");
    auto event = teaql::RawAuditEvent::recovered_with_changes(
        memory, command.entity, command.id, command.expected_version, {}, command.values.fields);
    if (!event || !event.value().new_values ||
        event.value().kind != teaql::RawAuditEventKind::Recovered ||
        event.value().changes.size() != 2) {
        return 1;
    }
    auto version = event.value().new_values->find("version");
    auto name = event.value().new_values->find("name");
    return version != event.value().new_values->end() && version->second.try_i64() == 7 &&
                   name != event.value().new_values->end() && name->second.try_text() == "Corrected"
               ? 0
               : 2;
}
