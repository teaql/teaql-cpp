#include <teaql/runtime/context.hpp>
#include <teaql/runtime/entity_runtime_debug.hpp>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace teaql;

void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void install(EntityRuntimeState& state, Memory memory, std::string_view name) {
    Record row(memory);
    row.emplace(String("id", memory), Value(memory, std::uint64_t(7)));
    row.emplace(String("version", memory), Value(memory, std::int64_t(3)));
    row.emplace(String("name", memory), Value(memory, name));
    state.set_original_compact_row("Item", CompactRow(std::allocator_arg, Allocator(memory), row));
}

std::string_view name(const EntitySnapshot& snapshot) {
    return *snapshot.fields.at(String("name", snapshot.memory_resource())).try_text();
}

void lazy_read() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& state = user_context->make<EntityRuntimeState>();
    install(state, memory, "A sufficiently long immutable original business value");
    auto& arena = detail::resource_arena(memory);
    auto before = arena.stats().issued_objects;
    require(!detail::EntityRuntimeAccess::has_mutation_context(state),
            "Loading does not create a ledger");
    require(debug_string(memory, state).find("materialized: OnceLock(<uninit>)") != String::npos,
            "Diagnostics do not warm the cache");
    require(arena.stats().issued_objects == before,
            "Inspecting a cold cache creates no managed objects");
    auto original = state.original_snapshot();
    require(original && arena.stats().issued_objects == before + 1,
            "The first original-value read creates exactly one managed snapshot cache");
    original->fields.insert_or_assign(String("name", memory),
                                      Value(memory, "Private caller change"));
    for (int index = 0; index < 8; ++index) {
        auto next = state.original_snapshot();
        require(next && name(*next) == "A sufficiently long immutable original business value" &&
                    arena.stats().issued_objects == before + 1,
                "Repeated private reads reuse the immutable cache without extra managed snapshots");
    }
    require(!detail::EntityRuntimeAccess::has_mutation_context(state),
            "Reading originals remains ledger free");
}

void shared_row_and_ledger() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& state = user_context->make<EntityRuntimeState>();
    install(state, memory, "A sufficiently long immutable original business value");
    auto payload =
        detail::EntityRuntimeAccess::original_row(state)->get("name")->try_text()->data();
    auto& copy = user_context->make<EntityRuntimeState>(state);
    require(detail::EntityRuntimeAccess::original_row(state) ==
                    detail::EntityRuntimeAccess::original_row(copy) &&
                detail::EntityRuntimeAccess::original_row(copy)->get("name")->try_text()->data() ==
                    payload,
            "The first clone promotes one row without copying its text buffer");
    state.set_comment("Share original data with the real mutation ledger");
    auto before = detail::resource_arena(memory).stats().issued_objects;
    EntityKey key(std::allocator_arg, Allocator(memory), "Item", Value(memory, std::uint64_t(7)));
    auto original = detail::EntityRuntimeAccess::original_values_for(state, key);
    auto through_view = copy.original_snapshot();
    require(original && through_view && name(*original) == name(*through_view) &&
                detail::resource_arena(memory).stats().issued_objects == before + 1,
            "The ledger and cloned view share exactly one materialization cache");
    install(state, memory, "A replacement loaded row with an independent cache");
    require(name(*state.original_snapshot()) ==
                    "A replacement loaded row with an independent cache" &&
                name(*copy.original_snapshot()) ==
                    "A sufficiently long immutable original business value" &&
                name(*detail::EntityRuntimeAccess::original_values_for(state, key)) ==
                    "A sufficiently long immutable original business value",
            "Replacing the view preserves the ledger and other views' immutable baseline");
}

void destination_copy() {
    GlobalContext global;
    auto source_context = global.make_user_context();
    auto memory = source_context->memory_resource();
    auto& state = source_context->make<EntityRuntimeState>();
    install(state, memory, "A sufficiently long immutable original business value");
    state.set_comment("Copy the warmed ledger into an explicit destination");
    { auto original = state.original_snapshot(); }
    auto source_payload =
        detail::EntityRuntimeAccess::original_row(state)->get("name")->try_text()->data();
    auto& retained = global.make<EntityRuntimeState>(state);
    require(detail::EntityRuntimeAccess::original_row(retained)->get("name")->try_text()->data() !=
                source_payload,
            "Cross-Context copying owns a distinct row buffer");
    source_context.reset();
    auto original = retained.original_snapshot();
    EntityKey key(std::allocator_arg,
                  Allocator(global.memory_resource()),
                  "Item",
                  Value(global.memory_resource(), std::uint64_t(7)));
    auto ledger = detail::EntityRuntimeAccess::original_values_for(retained, key);
    require(original && ledger &&
                name(*original) == "A sufficiently long immutable original business value" &&
                name(*ledger) == name(*original) &&
                original->memory_resource() == global.memory_resource(),
            "The destination cache and ledger survive actual source Context deletion");
}

void expired_view() {
    GlobalContext global;
    std::optional<EntityRuntimeState> escaped;
    auto source_context = global.make_user_context();
    auto memory = source_context->memory_resource();
    auto& state = source_context->make<EntityRuntimeState>();
    install(state, memory, "A sufficiently long immutable original business value");
    escaped.emplace(std::allocator_arg, Allocator(memory), state);
    source_context.reset();
    unsigned rejections = 0;
    try {
        auto snapshot = escaped->original_snapshot();
    } catch (const ReferenceError&) {
        ++rejections;
    }
    try {
        auto debug = debug_string(global.memory_resource(), *escaped);
    } catch (const ReferenceError&) {
        ++rejections;
    }
    require(
        rejections == 2,
        "An expired shared view rejects reads and diagnostics before touching reclaimed storage");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        require(argc == 2, "Select a snapshot-cache contract");
        auto action = std::string_view(argv[1]);
        if (action == "lazy") {
            lazy_read();
        } else if (action == "sharing") {
            shared_row_and_ledger();
        } else if (action == "destination") {
            destination_copy();
        } else if (action == "expiry") {
            expired_view();
        } else {
            throw std::invalid_argument("Unknown snapshot-cache contract");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
