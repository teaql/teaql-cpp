#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory_resource>
#include <new>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#ifdef TEAQL_SYMBOLS_MODULE
import teaql_core;
#else
#include <teaql/core/symbol.hpp>
#endif
#include "indexed_symbols_cases.hpp"

namespace {
bool forbid_allocations = false;
std::size_t allocation_attempts = 0;

void before_allocate() {
    if (forbid_allocations) {
        ++allocation_attempts;
        throw std::bad_alloc();
    }
}

void* allocate(std::size_t size) {
    before_allocate();
    if (void* result = std::malloc(size == 0 ? 1 : size)) {
        return result;
    }
    throw std::bad_alloc();
}

void* allocate_aligned(std::size_t size, std::align_val_t alignment_value) {
    before_allocate();
    auto alignment = static_cast<std::size_t>(alignment_value);
    if (size > std::numeric_limits<std::size_t>::max() - alignment) {
        throw std::bad_alloc();
    }
    auto rounded = ((size == 0 ? 1 : size) + alignment - 1) / alignment * alignment;
    if (void* result = std::aligned_alloc(alignment, rounded)) {
        return result;
    }
    throw std::bad_alloc();
}
}

void* operator new(std::size_t size) {
    return allocate(size);
}

void* operator new[](std::size_t size) {
    return allocate(size);
}

void* operator new(std::size_t size, std::align_val_t alignment) {
    return allocate_aligned(size, alignment);
}

void* operator new[](std::size_t size, std::align_val_t alignment) {
    return allocate_aligned(size, alignment);
}

void operator delete(void* value) noexcept {
    std::free(value);
}

void operator delete[](void* value) noexcept {
    std::free(value);
}

void operator delete(void* value, std::size_t) noexcept {
    std::free(value);
}

void operator delete[](void* value, std::size_t) noexcept {
    std::free(value);
}

void operator delete(void* value, std::align_val_t) noexcept {
    std::free(value);
}

void operator delete[](void* value, std::align_val_t) noexcept {
    std::free(value);
}

void operator delete(void* value, std::size_t, std::align_val_t) noexcept {
    std::free(value);
}

void operator delete[](void* value, std::size_t, std::align_val_t) noexcept {
    std::free(value);
}

static_assert(sizeof(teaql::EntityTypeId) == sizeof(std::uint32_t));
static_assert(sizeof(teaql::FieldSlot) == sizeof(std::uint32_t));
static_assert(sizeof(teaql::RelationSlot) == sizeof(std::uint32_t));
static_assert(std::is_trivially_copyable_v<teaql::EntityTypeId>);
static_assert(std::is_trivially_copyable_v<teaql::FieldSlot>);
static_assert(std::is_trivially_copyable_v<teaql::RelationSlot>);
static_assert(!std::is_convertible_v<teaql::FieldSlot, teaql::RelationSlot>);
static_assert(!std::is_copy_constructible_v<teaql::ModelSymbols>);
static_assert(!std::is_copy_constructible_v<teaql::EntitySymbols>);
static_assert(!std::is_move_constructible_v<teaql::ModelSymbols>);
static_assert(!std::is_move_constructible_v<teaql::EntitySymbols>);

namespace {
const teaql::EntitySymbols& copied_local_constant() {
    constexpr char field[] = "local_field";
    struct LocalGeneration;
    struct LocalDefinition;
    constexpr auto& model = teaql::ModelSymbols::literal<LocalGeneration, "Local">();
    return teaql::EntitySymbols::
        literal<LocalDefinition, model, teaql::EntityTypeId{0}, teaql::SymbolNames<field>>();
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    bool okay = true;
    try {
        forbid_allocations = true;
        const auto& local = copied_local_constant();
        okay &= local.field(teaql::FieldSlot{0}) == "local_field";
        for (const auto& item : symbol_cases::cases) {
            const auto& value = *item.symbols;
            auto validation = value.validate(std::pmr::null_memory_resource());
            if (validation.is_err()) {
                okay &= !validation.error().empty();
            }
            okay &= value.same_layout(*item.repeated);
            okay &= !value.same_layout(*item.duplicate);
            okay &= !value.same_layout(*item.foreign);
            for (auto query : item.queries) {
                if (auto field = value.slot(query)) {
                    okay &= value.field(*field) == query;
                    okay &= std::hash<teaql::FieldSlot>{}(*field) ==
                            std::hash<teaql::FieldSlot>{}(teaql::FieldSlot{field->value});
                }
                if (auto relation = value.relation_slot(query)) {
                    okay &= value.relation(*relation) == query;
                }
            }
            for (auto slot : symbol_cases::slots) {
                auto field = value.field(teaql::FieldSlot{slot});
                auto relation = value.relation(teaql::RelationSlot{slot});
                okay &= (slot < value.fields().size()) == field.has_value();
                okay &= (slot < value.relations().size()) == relation.has_value();
            }
        }
        forbid_allocations = false;
        // Prove the test interposition itself rejects both ordinary and aligned new.
        for (bool aligned : {false, true}) {
            bool rejected = false;
            forbid_allocations = true;
            try {
                void* value =
                    aligned ? ::operator new(64, std::align_val_t{64}) : ::operator new(64);
                forbid_allocations = false;
                if (aligned) {
                    ::operator delete(value, std::align_val_t{64});
                } else {
                    ::operator delete(value);
                }
            } catch (const std::bad_alloc&) {
                rejected = true;
            }
            forbid_allocations = false;
            okay &= rejected;
        }
    } catch (...) {
        forbid_allocations = false;
        okay = false;
    }
    std::pmr::set_default_resource(previous);
    okay &= allocation_attempts == 2;
    std::printf("Dictionary lookup/validation allocations: %zu; interposition controls: 2\n",
                allocation_attempts >= 2 ? allocation_attempts - 2 : allocation_attempts);
    return okay ? 0 : 1;
}

#include <array>
