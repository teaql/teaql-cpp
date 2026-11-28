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
    auto event = teaql::RawAuditEvent::recovered_with_old_values(
        memory, "Order", teaql::Value(memory, std::uint64_t(7)), -2, {});
    if (!event || event.value().kind != teaql::RawAuditEventKind::Recovered ||
        !event.value().new_values) {
        return 1;
    }
    auto version = event.value().new_values->find("version");
    if (version == event.value().new_values->end() || version->second.try_i64() != 3) {
        return 2;
    }
    auto rejected = teaql::RawAuditEvent::recovered_with_old_values(
        memory, "Order", teaql::Value(memory, std::uint64_t(7)), 0, {});
    return !rejected &&
                   rejected.error().code == teaql::MutationVersionError::Code::InvalidRecovery &&
                   teaql::wire_id(teaql::CheckRule::VersionExhausted) == "version_exhausted"
               ? 0
               : 3;
}
