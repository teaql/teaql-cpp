#pragma once
#include <teaql/core/result.hpp>
#include <algorithm>
#include <array>
#include <compare>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace teaql {
struct EntityTypeId {
    std::uint32_t value;
    EntityTypeId() = delete;

    constexpr explicit EntityTypeId(std::uint32_t value) : value(value) {}

    auto operator<=>(const EntityTypeId&) const = default;
};

struct FieldSlot {
    std::uint32_t value;
    FieldSlot() = delete;

    constexpr explicit FieldSlot(std::uint32_t value) : value(value) {}

    auto operator<=>(const FieldSlot&) const = default;
};

struct RelationSlot {
    std::uint32_t value;
    RelationSlot() = delete;

    constexpr explicit RelationSlot(std::uint32_t value) : value(value) {}

    auto operator<=>(const RelationSlot&) const = default;
};

namespace detail {
template <std::size_t N>
struct SymbolLiteral {
    char text[N];

    constexpr SymbolLiteral(const char (&value)[N]) {
        std::copy_n(value, N, text);
    }

    constexpr std::string_view view() const noexcept {
        return {text, N - 1};
    }
};
}

// Literal template arguments own their characters for the program lifetime.
// This tag accepts no runtime string or caller-owned array storage.
template <detail::SymbolLiteral... Names>
struct SymbolNames {};

class ModelSymbols;
class EntitySymbols;

namespace detail {
template <class T>
inline constexpr bool is_symbol_names = false;

template <SymbolLiteral... Names>
inline constexpr bool is_symbol_names<SymbolNames<Names...>> = true;

template <class Names>
struct SymbolNameStorage;

template <SymbolLiteral... Names>
struct SymbolNameStorage<SymbolNames<Names...>> {
    inline static constexpr std::array<std::string_view, sizeof...(Names)> values{Names.view()...};
};

template <class Generation, SymbolLiteral... Names>
struct ModelSymbolStorage;

template <class Definition,
          const ModelSymbols& Model,
          EntityTypeId Entity,
          class Fields,
          class Relations>
struct EntitySymbolStorage;
}

// The generation type distinguishes independent dictionaries with identical text.
// Only literal-backed storage can construct an immortal model reference.
class ModelSymbols {
public:
    template <class Generation, detail::SymbolLiteral... Names>
    static constexpr const ModelSymbols& literal() noexcept;

    ModelSymbols(const ModelSymbols&) = delete;
    ModelSymbols& operator=(const ModelSymbols&) = delete;

    constexpr std::span<const std::string_view> entities() const noexcept {
        return entities_;
    }

private:
    template <class Generation, detail::SymbolLiteral... Names>
    friend struct detail::ModelSymbolStorage;

    constexpr explicit ModelSymbols(std::span<const std::string_view> entities)
        : entities_(entities) {}

    std::span<const std::string_view> entities_;
};

class EntitySymbols {
public:
    template <class Definition,
              const ModelSymbols& Model,
              EntityTypeId Entity,
              class Fields,
              class Relations = SymbolNames<>>
        requires(detail::is_symbol_names<Fields> && detail::is_symbol_names<Relations>)
    static constexpr const EntitySymbols& literal() noexcept;

    EntitySymbols(const EntitySymbols&) = delete;
    EntitySymbols& operator=(const EntitySymbols&) = delete;

    constexpr const ModelSymbols& model() const noexcept {
        return *model_;
    }

    constexpr EntityTypeId entity() const noexcept {
        return entity_;
    }

    constexpr std::span<const std::string_view> fields() const noexcept {
        return fields_;
    }

    constexpr std::span<const std::string_view> relations() const noexcept {
        return relations_;
    }

    constexpr std::optional<std::string_view> name() const noexcept {
        return entity_.value < model_->entities().size()
                   ? std::optional(model_->entities()[entity_.value])
                   : std::nullopt;
    }

    constexpr std::optional<std::string_view> field(FieldSlot slot) const noexcept {
        return slot.value < fields_.size() ? std::optional(fields_[slot.value]) : std::nullopt;
    }

    constexpr std::optional<FieldSlot> slot(std::string_view name) const noexcept {
        auto index = find(fields_, name);
        return index ? std::optional(FieldSlot{*index}) : std::nullopt;
    }

    constexpr std::optional<std::string_view> relation(RelationSlot slot) const noexcept {
        return slot.value < relations_.size() ? std::optional(relations_[slot.value])
                                              : std::nullopt;
    }

    constexpr std::optional<RelationSlot> relation_slot(std::string_view name) const noexcept {
        auto index = find(relations_, name);
        return index ? std::optional(RelationSlot{*index}) : std::nullopt;
    }

    // The result borrows only static error text; validation allocates no objects.
    Result<std::monostate, std::string_view> validate(Memory resource) const {
        if (auto error = validation_error()) {
            return Result<std::monostate, std::string_view>::err(resource, *error);
        }
        return Result<std::monostate, std::string_view>::ok(resource, {});
    }

    constexpr bool same_layout(const EntitySymbols& other) const noexcept {
        return this == &other;
    }

    constexpr bool operator==(const EntitySymbols& other) const noexcept {
        return same_layout(other);
    }

private:
    template <class Definition,
              const ModelSymbols& Model,
              EntityTypeId Entity,
              class Fields,
              class Relations>
    friend struct detail::EntitySymbolStorage;

    constexpr EntitySymbols(const ModelSymbols& model,
                            EntityTypeId entity,
                            std::span<const std::string_view> fields,
                            std::span<const std::string_view> relations)
        : model_(&model), entity_(entity), fields_(fields), relations_(relations) {}

    static constexpr std::optional<std::uint32_t> find(std::span<const std::string_view> names,
                                                       std::string_view name) noexcept {
        if (names.empty()) {
            return std::nullopt;
        }
        // Preserve the source's right-biased slice search, including diagnostics
        // on rejected duplicate/unsorted layouts. No sorted-range precondition.
        std::size_t index = 0;
        auto size = names.size();
        while (size > 1) {
            auto half = size / 2;
            auto middle = index + half;
            if (names[middle] <= name) {
                index = middle;
            }
            size -= half;
        }
        if (names[index] != name || index > std::numeric_limits<std::uint32_t>::max()) {
            return std::nullopt;
        }
        return static_cast<std::uint32_t>(index);
    }

    constexpr std::optional<std::string_view> validation_error() const noexcept {
        if (!name()) {
            return "entity ID outside generated model";
        }
        if (fields_.size() > std::numeric_limits<std::uint32_t>::max() ||
            relations_.size() > std::numeric_limits<std::uint32_t>::max()) {
            return "too many generated fields";
        }
        for (auto field : fields_) {
            if (field.empty() || field.starts_with('#') || field.starts_with('_')) {
                return "invalid fixed field name";
            }
        }
        if (std::adjacent_find(fields_.begin(), fields_.end(), std::greater_equal<>()) !=
            fields_.end()) {
            return "generated fields must be unique and sorted";
        }
        if (std::adjacent_find(relations_.begin(), relations_.end(), std::greater_equal<>()) !=
            relations_.end()) {
            return "generated relations must be unique and sorted";
        }
        return std::nullopt;
    }

    const ModelSymbols* model_;
    EntityTypeId entity_;
    std::span<const std::string_view> fields_;
    std::span<const std::string_view> relations_;
};

namespace detail {
template <class Generation, SymbolLiteral... Names>
struct ModelSymbolStorage {
    inline static constexpr ModelSymbols value{SymbolNameStorage<SymbolNames<Names...>>::values};
};

template <class Definition,
          const ModelSymbols& Model,
          EntityTypeId Entity,
          class Fields,
          class Relations>
struct EntitySymbolStorage {
    inline static constexpr EntitySymbols value{
        Model, Entity, SymbolNameStorage<Fields>::values, SymbolNameStorage<Relations>::values};
};
}

template <class Generation, detail::SymbolLiteral... Names>
constexpr const ModelSymbols& ModelSymbols::literal() noexcept {
    return detail::ModelSymbolStorage<Generation, Names...>::value;
}

template <class Definition,
          const ModelSymbols& Model,
          EntityTypeId Entity,
          class Fields,
          class Relations>
    requires(detail::is_symbol_names<Fields> && detail::is_symbol_names<Relations>)
constexpr const EntitySymbols& EntitySymbols::literal() noexcept {
    return detail::EntitySymbolStorage<Definition, Model, Entity, Fields, Relations>::value;
}
}

namespace std {
template <>
struct hash<teaql::EntityTypeId> {
    size_t operator()(teaql::EntityTypeId value) const noexcept {
        return hash<uint32_t>{}(value.value);
    }
};

template <>
struct hash<teaql::FieldSlot> {
    size_t operator()(teaql::FieldSlot value) const noexcept {
        return hash<uint32_t>{}(value.value);
    }
};

template <>
struct hash<teaql::RelationSlot> {
    size_t operator()(teaql::RelationSlot value) const noexcept {
        return hash<uint32_t>{}(value.value);
    }
};
}
