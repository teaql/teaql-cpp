#pragma once
using namespace teaql;

namespace {
constexpr auto& model = ModelSymbols::literal<struct MutationGeneration, "Item">();
constexpr auto& first = EntitySymbols::
    literal<struct ItemDefinition, model, EntityTypeId{0}, SymbolNames<"id", "name", "payload">>();
constexpr auto& second = EntitySymbols::
    literal<struct OtherDefinition, model, EntityTypeId{0}, SymbolNames<"id", "name", "payload">>();

const EntitySymbols& layout(const Json& index) {
    return std::get<std::uint64_t>(index.data) == 0 ? first : second;
}

const Json& field(const Json& input, std::string_view name) {
    return std::get<Json::Object>(input.data).find(name)->second;
}

std::string_view text(const Json& input) {
    return std::get<String>(input.data);
}

Json object_json(Memory memory) {
    return Json(memory, Json::Object(memory));
}

template <class T>
void put(Json& output, std::string_view name, T&& value) {
    auto memory = output.memory_resource();
    std::get<Json::Object>(output.data)
        .emplace(String(name, memory), Json(memory, std::forward<T>(value)));
}

Value fixture(Memory memory, const Json& input) {
    auto kind = text(field(input, "kind"));
    if (kind == "null") {
        return Value(memory);
    }
    if (kind == "typed_null") {
        return Value(memory, TypedNull{DataType::Text});
    }
    if (kind == "nan") {
        return Value(memory, std::numeric_limits<double>::quiet_NaN());
    }
    const auto& data = field(input, "value");
    if (kind == "text") {
        return Value(memory, text(data));
    }
    if (kind == "bool") {
        return Value(memory, std::get<bool>(data.data));
    }
    if (kind == "i64") {
        std::int64_t number;
        auto source = text(data);
        auto [end, error] = std::from_chars(source.data(), source.data() + source.size(), number);
        if (error != std::errc{} || end != source.data() + source.size()) {
            throw std::invalid_argument("Invalid fixture i64");
        }
        return Value(memory, number);
    }
    if (kind == "u64") {
        std::uint64_t number;
        auto source = text(data);
        auto [end, error] = std::from_chars(source.data(), source.data() + source.size(), number);
        if (error != std::errc{} || end != source.data() + source.size()) {
            throw std::invalid_argument("Invalid fixture u64");
        }
        return Value(memory, number);
    }
    if (kind == "list") {
        Value::List values(memory);
        for (const auto& item : std::get<Json::Array>(data.data)) {
            values.emplace_back(fixture(memory, item));
        }
        return Value(memory, std::move(values));
    }
    if (kind == "object") {
        Value::Object values(memory);
        for (const auto& [name, item] : std::get<Json::Object>(data.data)) {
            values.emplace(String(name, memory), fixture(memory, item));
        }
        return Value(memory, std::move(values));
    }
    throw std::invalid_argument("Invalid fixture kind");
}

template <class Range>
Json entries(Memory memory, Range&& values) {
    Json::Array output(memory);
    for (const auto& [name, item] : values) {
        Json::Array pair(memory);
        pair.emplace_back(name);
        pair.emplace_back(debug_string(memory, item));
        output.emplace_back(std::move(pair));
    }
    return Json(memory, std::move(output));
}

MutationValues construct(Memory memory, const Json& input) {
    const auto& index = field(input, "layout");
    auto values =
        std::holds_alternative<std::monostate>(index.data)
            ? MutationValues(memory)
            : MutationValues::indexed_with_capacity(
                  memory, layout(index), std::get<std::uint64_t>(field(input, "capacity").data));
    for (const auto& pair : std::get<Json::Array>(field(input, "entries").data)) {
        const auto& items = std::get<Json::Array>(pair.data);
        values.insert_named(text(items[0]), fixture(memory, items[1]));
    }
    return values;
}

Json action(Memory memory, MutationValues& values, const Json& input) {
    auto op = text(field(input, "op"));
    auto name = [&] {
        return text(field(input, "name"));
    };
    auto make_value = [&] {
        return fixture(memory, field(input, "value"));
    };
    auto get_slot = [&] {
        return FieldSlot{
            static_cast<std::uint32_t>(std::get<std::uint64_t>(field(input, "slot").data))};
    };
    auto result = [&](const Value* value) {
        return value ? Json(memory, debug_string(memory, *value)) : Json(memory);
    };
    auto replaced = [&](std::optional<Value> value) {
        return result(value ? &*value : nullptr);
    };
    if (op == "insert") {
        return replaced(values.insert_named(name(), make_value()));
    }
    if (op == "slot") {
        return replaced(
            values.insert_slot(layout(field(input, "layout")), get_slot(), make_value()));
    }
    if (op == "field") {
        auto identity = std::holds_alternative<std::monostate>(field(input, "layout").data)
                            ? MutationField(memory, name())
                            : MutationField(memory, layout(field(input, "layout")), get_slot());
        return replaced(values.insert_field(std::move(identity), make_value()));
    }
    if (op == "remove") {
        return replaced(values.remove(name()));
    }
    if (op == "get") {
        return result(values.get(name()));
    }
    if (op == "get_slot") {
        return result(values.get_slot(layout(field(input, "layout")), get_slot()));
    }
    if (op == "contains") {
        return Json(memory, values.contains_key(name()));
    }
    if (op == "bind") {
        values.bind_symbols(layout(field(input, "layout")));
        return Json(memory);
    }
    if (op == "legacy_read") {
        return entries(memory, static_cast<const Record&>(std::as_const(values).fields));
    }
    if (op == "legacy_write") {
        Record& map = values.fields;
        auto found = map.find(name());
        auto old = found == map.end() ? Json(memory) : result(&found->second);
        map.insert_or_assign(String(name(), memory), make_value());
        return old;
    }
    if (op == "clone") {
        auto copied =
            values.clone_with_capacity(memory, std::get<std::uint64_t>(field(input, "extra").data));
        auto output = object_json(memory);
        put(output, "debug", debug_string(memory, copied));
        put(output, "pretty", debug_string(memory, copied, DebugOptions{.pretty = true}));
        put(output, "equal", values == copied);
        return output;
    }
    if (op == "copy_map") {
        return entries(memory, values.copy_map(memory));
    }
    if (op == "into_map") {
        return entries(memory, std::move(values).into_map(memory));
    }
    if (op == "row") {
        return entries(memory, values.to_compact_row(memory).iter());
    }
    if (op == "into_fields") {
        Json::Array output(memory);
        for (const auto& [identity, item] : std::move(values).into_fields()) {
            Json::Array pair(memory);
            pair.emplace_back(debug_string(memory, identity));
            pair.emplace_back(debug_string(memory, item));
            output.emplace_back(std::move(pair));
        }
        return Json(memory, std::move(output));
    }
    if (op == "merge") {
        values.merge(construct(memory, field(input, "other")));
        return Json(memory);
    }
    if (op == "field_name") {
        return Json(memory,
                    MutationField(memory, layout(field(input, "layout")), get_slot()).name());
    }
    throw std::invalid_argument("Invalid fixture operation");
}

Json observe(Memory memory, const Json& input) {
    auto values = construct(memory, input);
    Json::Array steps(memory);
    for (const auto& item : std::get<Json::Array>(field(input, "actions").data)) {
        auto outcome = object_json(memory);
        try {
            put(outcome, "value", action(memory, values, item));
        } catch (const std::exception& error) {
            put(outcome, "error", std::string_view(error.what()));
        }
        auto output = object_json(memory);
        put(output, "outcome", std::move(outcome));
        put(output, "len", values.len());
        put(output, "empty", values.is_empty());
        put(output,
            "layout",
            values.symbols() ? Json(memory, std::uint64_t(values.symbols() == &first ? 0 : 1))
                             : Json(memory));
        put(output, "debug", debug_string(memory, values));
        put(output, "pretty", debug_string(memory, values, DebugOptions{.pretty = true}));
        put(output, "entries", entries(memory, values.named_entries()));
        Json::Array identities(memory);
        for (auto [identity, item] : values.fields()) {
            Json::Array pair(memory);
            pair.emplace_back(debug_string(memory, identity));
            pair.emplace_back(debug_string(memory, item));
            identities.emplace_back(std::move(pair));
        }
        put(output, "fields", std::move(identities));
        steps.emplace_back(std::move(output));
    }
    auto output = object_json(memory);
    put(output, "case", field(input, "case"));
    put(output, "steps", std::move(steps));
    return output;
}
}

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        Arena arena(16384, std::pmr::new_delete_resource());
        auto input = Json::parse(&arena, line);
        if (!input) {
            throw std::invalid_argument("Invalid shared input");
        }
        std::cout << observe(&arena, *input).dump(&arena) << '\n';
    }
}
