#include <teaql/runtime/context.hpp>
#include <teaql/runtime/event.hpp>
#include <stdexcept>

using namespace teaql;

static void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("Audit mapping contract failed");
    }
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto canonical = [memory](std::string_view field) {
        return String(field == "platform_id" ? "platform" : field, memory);
    };
    auto& event = user_context->make<RawAuditEvent>(RawAuditEventKind::Updated, "Academy");
    event.values.emplace(String("platform_id", memory), Value(memory, std::uint64_t(7)));
    event.old_values.emplace(memory);
    event.old_values->emplace(String("platform_id", memory), Value(memory));
    event.new_values.emplace(memory);
    event.new_values->emplace(String("platform_id", memory), Value(memory, std::uint64_t(7)));
    event.updated_fields.emplace_back("platform_id");
    event.changes.emplace_back("platform_id",
                               std::optional<Value>(std::in_place, memory),
                               std::optional<Value>(std::in_place, memory, std::uint64_t(7)));
    event.map_field_names(canonical);
    require(event.values.contains("platform") && !event.values.contains("platform_id"));
    require(event.old_values->contains("platform") && event.new_values->contains("platform"));
    require(event.updated_fields.front() == "platform" &&
            event.changes.front().field == "platform");
    require(event.changes.front().old_value.has_value() &&
            std::holds_alternative<std::monostate>(event.changes.front().old_value->data));
    require(event.changes.front().new_value->try_u64() == 7);
    const std::array<String, 1> masks{String("platform", memory)};
    auto safe = event.build_safe_event(memory, masks, {});
    require(safe.fields.size() == 1 && safe.fields.front().name == "platform" &&
            safe.fields.front().masked);

    auto& collision = user_context->make<RawAuditEvent>(RawAuditEventKind::Updated, "Academy");
    collision.values.emplace(String("platform_id", memory), Value(memory, std::uint64_t(7)));
    collision.values.emplace(String("platform", memory), Value(memory, std::uint64_t(8)));
    collision.old_values.emplace(memory);
    collision.old_values->emplace(String("platform_id", memory), Value(memory));
    collision.updated_fields.emplace_back("platform_id");
    collision.changes.emplace_back("platform_id");
    collision.map_field_names(canonical);
    require(collision.values.size() == 2 &&
            collision.values.at(String("platform_id", memory)).try_u64() == 7 &&
            collision.values.at(String("platform", memory)).try_u64() == 8);
    require(collision.old_values->contains("platform_id") &&
            collision.updated_fields.front() == "platform_id" &&
            collision.changes.front().field == "platform_id" &&
            !collision.changes.front().old_value && !collision.changes.front().new_value);
    collision.values.emplace(String("unknown", memory), Value(memory, "retained"));
    collision.map_field_names(canonical);
    require(collision.values.at(String("unknown", memory)).try_text() == "retained");

    auto& chain = user_context->make<RawAuditEvent>(RawAuditEventKind::Updated, "Academy");
    chain.values.emplace(String("first", memory), Value(memory, std::uint64_t(1)));
    chain.values.emplace(String("second", memory), Value(memory, std::uint64_t(2)));
    chain.values.emplace(String("third", memory), Value(memory, std::uint64_t(3)));
    chain.map_field_names([memory](std::string_view field) {
        return String(field == "first" ? "second" : field == "second" ? "third" : field, memory);
    });
    require(chain.values.size() == 3 && chain.values.at(String("first", memory)).try_u64() == 1 &&
            chain.values.at(String("second", memory)).try_u64() == 2 &&
            chain.values.at(String("third", memory)).try_u64() == 3);
}
