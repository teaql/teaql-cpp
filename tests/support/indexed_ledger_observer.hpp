#pragma once

namespace indexed_ledger_fixture {
using namespace teaql;
constexpr auto& model = ModelSymbols::literal<struct Generation, "Item", "Peer">();
constexpr auto& other = ModelSymbols::literal<struct OtherGeneration, "Item", "Peer">();
using Fields = SymbolNames<"customer", "customer_id", "id", "quantity", "version">;
using Relations = SymbolNames<"children">;
constexpr auto& a = EntitySymbols::literal<struct A, model, EntityTypeId{0}, Fields, Relations>();
constexpr auto& b = EntitySymbols::literal<struct B, other, EntityTypeId{0}, Fields, Relations>();
constexpr auto& c = EntitySymbols::literal<struct C, model, EntityTypeId{0}, Fields, Relations>();
constexpr auto& peer = EntitySymbols::literal<struct Peer, model, EntityTypeId{1}, Fields>();
constexpr auto& bad =
    EntitySymbols::literal<struct Bad, model, EntityTypeId{0}, SymbolNames<"#bad">>();
constexpr auto& invalid =
    EntitySymbols::literal<struct Invalid, model, EntityTypeId{99}, SymbolNames<>>();

struct TypeA {
    static constexpr auto ENTITY_NAME = "Item";

    static auto symbols() {
        return &a;
    }
};

struct TypeB {
    static constexpr auto ENTITY_NAME = "Item";

    static auto symbols() {
        return &b;
    }
};

struct TypeC {
    static constexpr auto ENTITY_NAME = "Item";

    static auto symbols() {
        return &c;
    }
};

struct TypePeer {
    static constexpr auto ENTITY_NAME = "Peer";

    static auto symbols() {
        return &peer;
    }
};

const Json& field(const Json& input, std::string_view name) {
    return std::get<Json::Object>(input.data).at(String(name, input.memory_resource()));
}

std::string_view text(const Json& input) {
    return std::get<String>(input.data);
}

std::uint64_t number(const Json& input) {
    return std::get<std::uint64_t>(input.data);
}

Json object(Memory r) {
    return Json(r, Json::Object(r));
}

template <class T>
void put(Json& output, std::string_view name, T&& value) {
    auto r = output.memory_resource();
    std::get<Json::Object>(output.data).emplace(String(name, r), Json(r, std::forward<T>(value)));
}

const EntitySymbols& symbols(std::string_view name) {
    if (name == "a") {
        return a;
    }
    if (name == "b") {
        return b;
    }
    if (name == "c") {
        return c;
    }
    if (name == "peer") {
        return peer;
    }
    if (name == "bad") {
        return bad;
    }
    if (name == "invalid") {
        return invalid;
    }
    throw std::invalid_argument("Unknown owner");
}

Json owner(Memory r, const EntitySymbols* value) {
    if (!value) {
        return Json(r);
    }
    return Json(r,
                value == &a      ? "a"
                : value == &b    ? "b"
                : value == &c    ? "c"
                : value == &peer ? "peer"
                : value == &bad  ? "bad"
                                 : "invalid");
}

EntityKey key(Memory r, const Json& input) {
    auto id = number(field(input, "id"));
    auto kind = text(field(input, "key"));
    if (kind == "a") {
        return EntityKey::for_type<TypeA>(r, id);
    }
    if (kind == "b") {
        return EntityKey::for_type<TypeB>(r, id);
    }
    if (kind == "c") {
        return EntityKey::for_type<TypeC>(r, id);
    }
    if (kind == "peer") {
        return EntityKey::for_type<TypePeer>(r, id);
    }
    if (kind == "named") {
        return EntityKey(std::allocator_arg, Allocator(r), "Item", Value(r, id));
    }
    throw std::invalid_argument("Unknown key");
}

Value value(Memory r, const Json& input) {
    if (std::holds_alternative<std::monostate>(input.data)) {
        return Value(r);
    }
    if (const auto* string = std::get_if<String>(&input.data)) {
        return Value(r, *string);
    }
    if (const auto* n = std::get_if<std::uint64_t>(&input.data)) {
        return Value(r, static_cast<std::int64_t>(*n));
    }
    if (const auto* n = std::get_if<std::int64_t>(&input.data)) {
        return Value(r, *n);
    }
    throw std::invalid_argument("Unknown value");
}

template <class Range>
Json keys(Memory r, const Range& range) {
    Json::Array output(r);
    for (const auto& item : range) {
        output.emplace_back(debug_string(r, item));
    }
    return Json(r, std::move(output));
}

Json state_json(Memory r, const EntityRuntimeState& state) {
    auto changes = state.current_change_set();
    Json::Array owners(r);
    for (const auto& [key, values] : changes.changes()) {
        Json::Array tuple(r);
        tuple.emplace_back(debug_string(r, key));
        tuple.emplace_back(owner(r, key.symbols()));
        tuple.emplace_back(owner(r, values.symbols()));
        owners.emplace_back(std::move(tuple));
    }
    auto output = object(r);
    put(output, "changes", debug_string(r, changes));
    put(output, "pretty", debug_string(r, changes, {.pretty = true}));
    put(output, "owners", std::move(owners));
    put(output, "new", keys(r, state.new_keys()));
    put(output, "deleted", keys(r, state.deleted_keys()));
    put(output, "recovered", keys(r, state.recovered_keys()));
    return output;
}

Json ledger(Memory r, const Json& input) {
    std::array<EntityRuntimeState, 2> states{EntityRuntimeState(std::allocator_arg, Allocator(r)),
                                             EntityRuntimeState(std::allocator_arg, Allocator(r))};
    Json::Array steps(r);
    for (const auto& action : std::get<Json::Array>(field(input, "actions").data)) {
        auto& state = states.at(number(field(action, "state")));
        Json result(r);
        try {
            auto op = text(field(action, "op"));
            if (op == "set") {
                state.set(
                    key(r, action), text(field(action, "field")), value(r, field(action, "value")));
            } else if (op == "slot") {
                state.set_slot(key(r, action),
                               symbols(text(field(action, "owner"))),
                               FieldSlot{static_cast<std::uint32_t>(number(field(action, "slot")))},
                               value(r, field(action, "value")));
            } else if (op == "get_slot") {
                auto found = state.get_slot(
                    key(r, action),
                    symbols(text(field(action, "owner"))),
                    FieldSlot{static_cast<std::uint32_t>(number(field(action, "slot")))});
                if (found) {
                    result = Json(r, debug_string(r, *found));
                }
            } else if (op == "push") {
                state.push_change_set();
            } else if (op == "pop") {
                auto popped = state.pop_change_set();
                if (popped) {
                    result = Json(r, debug_string(r, *popped));
                }
            } else if (op == "clear") {
                state.clear_current_change_set();
            } else if (op == "commit") {
                state.clear_committed();
            } else if (op == "new") {
                state.mark_as_new(key(r, action));
            } else if (op == "delete") {
                state.mark_as_delete(key(r, action));
            } else if (op == "recover") {
                state.mark_as_recover(key(r, action));
            } else if (op == "compose") {
                auto composed = detail::EntityRuntimeAccess::compose(states[0], states[1]);
                if (!composed) {
                    result = object(r);
                    put(result, "error", composed.error().to_string(r));
                    put(result, "debug", debug_string(r, composed.error()));
                }
            } else {
                throw std::invalid_argument("Unknown operation");
            }
        } catch (const std::exception& error) {
            result = object(r);
            put(result, "panic", std::string_view(error.what()));
        }
        Json::Array observed(r);
        for (const auto& current : states) {
            observed.emplace_back(state_json(r, current));
        }
        auto step = object(r);
        put(step, "result", std::move(result));
        put(step, "states", std::move(observed));
        steps.emplace_back(std::move(step));
    }
    auto output = object(r);
    put(output, "id", number(field(input, "id")));
    put(output, "steps", std::move(steps));
    return output;
}

Json descriptor(Memory r, const EntityDescriptor* value) {
    if (!value) {
        return Json(r);
    }
    auto output = object(r);
    put(output, "name", value->read().name);
    put(output, "table", value->read().table_name);
    put(output, "owner", owner(r, value->symbols));
    return output;
}

Json registry_state(Memory r, const InMemoryMetadataStore& store) {
    Json::Array named(r), indexed(r);
    for (const auto name : {"Item", "Peer", "Alias"}) {
        named.emplace_back(descriptor(r, store.entity(name)));
    }
    for (const auto name : {"a", "b", "c", "peer", "bad", "invalid"}) {
        indexed.emplace_back(descriptor(r, store.entity_by_symbols(symbols(name))));
    }
    auto output = object(r);
    put(output, "named", std::move(named));
    put(output, "indexed", std::move(indexed));
    return output;
}

Json registry(Memory r, const Json& input) {
    InMemoryMetadataStore store(std::allocator_arg, Allocator(r));
    Json::Array steps(r);
    for (const auto& action : std::get<Json::Array>(field(input, "actions").data)) {
        Json result(r);
        try {
            auto op = text(field(action, "op"));
            if (op == "register") {
                EntityDescriptor d(std::allocator_arg, Allocator(r), text(field(action, "name")));
                d.table(text(field(action, "table")));
                const auto& binding = field(action, "owner");
                if (!std::holds_alternative<std::monostate>(binding.data)) {
                    if (std::get<bool>(field(action, "checked").data)) {
                        d.with_symbols(symbols(text(binding)));
                    } else {
                        d.symbols = &symbols(text(binding));
                    }
                }
                store.register_entity(std::move(d));
            } else if (op == "unbind") {
                EntityDescriptor d(std::allocator_arg, Allocator(r), "Item");
                d.table("unbound");
                store.register_entity(std::move(d));
            } else if (op == "clone") {
                InMemoryMetadataStore copied(std::allocator_arg, Allocator(r), store);
                result = registry_state(r, copied);
            } else {
                throw std::invalid_argument("Unknown registry operation");
            }
        } catch (const std::exception& error) {
            result = object(r);
            put(result, "panic", std::string_view(error.what()));
        }
        auto step = object(r);
        put(step, "result", std::move(result));
        put(step, "registry", registry_state(r, store));
        steps.emplace_back(std::move(step));
    }
    auto output = object(r);
    put(output, "id", number(field(input, "id")));
    put(output, "steps", std::move(steps));
    return output;
}
}
