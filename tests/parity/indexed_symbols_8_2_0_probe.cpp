#include <cstdint>
#include <cstdio>
#include <iostream>
#include <memory_resource>
#include <span>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#ifdef TEAQL_SYMBOLS_MODULE
import teaql_core;
#else
#include <teaql/core.hpp>
#include <teaql/memory/arena.hpp>
#endif
#include "indexed_symbols_cases.hpp"

static_assert(std::is_same_v<teaql::EntityTypeId, teaql::core::EntityTypeId>);
static_assert(std::is_same_v<teaql::FieldSlot, teaql::core::FieldSlot>);
static_assert(std::is_same_v<teaql::RelationSlot, teaql::core::RelationSlot>);
static_assert(std::is_same_v<teaql::ModelSymbols, teaql::core::ModelSymbols>);
static_assert(std::is_same_v<teaql::EntitySymbols, teaql::core::EntitySymbols>);

namespace {
using namespace teaql;

Json names(Memory memory, std::span<const std::string_view> values) {
    Json::Array result(memory);
    for (auto value : values) {
        result.emplace_back(value);
    }
    return Json(memory, std::move(result));
}

template <class T>
Json diagnostic(Memory memory, const T& value) {
    Json::Array result(memory);
    result.emplace_back(debug_string(memory, value));
    result.emplace_back(debug_string(memory, value, DebugOptions{.pretty = true}));
    return Json(memory, std::move(result));
}

template <class Id>
Json id_properties(Memory memory) {
    const auto first = Id{0};
    const auto copy = first;
    const auto last = Id{UINT32_MAX};
    std::pmr::unordered_set<Id> identities(memory);
    identities.insert(first);
    identities.insert(copy);
    identities.insert(last);
    Json::Array result(memory);
    result.emplace_back(first == copy);
    result.emplace_back(first < last);
    result.emplace_back(std::hash<Id>{}(first) == std::hash<Id>{}(copy));
    result.emplace_back(identities.size());
    return Json(memory, std::move(result));
}

void observe(const symbol_cases::Case& item) {
    Arena arena(4096, std::pmr::new_delete_resource());
    Memory memory = &arena;
    const auto& value = *item.symbols;
    Json::Object input(memory);
    input.emplace(String("entities", memory), names(memory, value.model().entities()));
    input.emplace(String("entity", memory), Json(memory, value.entity().value));
    input.emplace(String("fields", memory), names(memory, value.fields()));
    input.emplace(String("relations", memory), names(memory, value.relations()));
    input.emplace(String("queries", memory), names(memory, item.queries));
    Json::Object record(memory);
    record.emplace(String("case", memory), Json(memory, item.label));
    record.emplace(String("input", memory), Json(memory, std::move(input)));
    auto name = value.name();
    record.emplace(String("name", memory), name ? Json(memory, *name) : Json(memory));
    auto validation = value.validate(std::pmr::null_memory_resource());
    record.emplace(String("validation", memory),
                   validation ? Json(memory) : Json(memory, validation.error()));
    Json::Array field_access(memory), relation_access(memory);
    for (auto slot : symbol_cases::slots) {
        auto field = value.field(FieldSlot{slot});
        field_access.emplace_back(field ? Json(memory, *field) : Json(memory));
        auto relation = value.relation(RelationSlot{slot});
        relation_access.emplace_back(relation ? Json(memory, *relation) : Json(memory));
    }
    record.emplace(String("field_access", memory), Json(memory, std::move(field_access)));
    record.emplace(String("relation_access", memory), Json(memory, std::move(relation_access)));
    Json::Array field_lookup(memory), relation_lookup(memory);
    for (auto query : item.queries) {
        auto field = value.slot(query);
        field_lookup.emplace_back(field ? Json(memory, field->value) : Json(memory));
        auto relation = value.relation_slot(query);
        relation_lookup.emplace_back(relation ? Json(memory, relation->value) : Json(memory));
    }
    record.emplace(String("field_lookup", memory), Json(memory, std::move(field_lookup)));
    record.emplace(String("relation_lookup", memory), Json(memory, std::move(relation_lookup)));
    record.emplace(String("model_debug", memory), diagnostic(memory, value.model()));
    record.emplace(String("entity_debug", memory), diagnostic(memory, value));
    Json::Array integer_debug(memory);
    for (auto number : symbol_cases::integers) {
        Json::Array types(memory);
        types.emplace_back(diagnostic(memory, EntityTypeId{number}));
        types.emplace_back(diagnostic(memory, FieldSlot{number}));
        types.emplace_back(diagnostic(memory, RelationSlot{number}));
        integer_debug.emplace_back(std::move(types));
    }
    record.emplace(String("integer_debug", memory), Json(memory, std::move(integer_debug)));
    record.emplace(String("same_layout_self", memory), Json(memory, value.same_layout(value)));
    record.emplace(String("same_layout_duplicate", memory),
                   Json(memory, value.same_layout(*item.duplicate)));
    record.emplace(String("same_layout_foreign", memory),
                   Json(memory, value.same_layout(*item.foreign)));
    record.emplace(String("same_layout_repeated", memory),
                   Json(memory, value.same_layout(*item.repeated)));
    record.emplace(String("equals_self", memory), Json(memory, value == value));
    record.emplace(String("equals_duplicate", memory), Json(memory, value == *item.duplicate));
    Json::Array properties(memory);
    properties.emplace_back(id_properties<EntityTypeId>(memory));
    properties.emplace_back(id_properties<FieldSlot>(memory));
    properties.emplace_back(id_properties<RelationSlot>(memory));
    record.emplace(String("id_properties", memory), Json(memory, std::move(properties)));
    std::cout << Json(memory, std::move(record)).dump(memory) << '\n';
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        for (const auto& item : symbol_cases::cases) {
            observe(item);
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        std::pmr::set_default_resource(previous);
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
