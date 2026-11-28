#pragma once
#include <teaql/core/symbol.hpp>
#include <teaql/core/value.hpp>
#include <teaql/memory/arena.hpp>
#include <teaql/memory/scoped.hpp>
#include <compare>
#include <iterator>

namespace teaql {
class CompactRow;
class DebugWriter;
class MutationValues;
class FieldEntries;

namespace detail {
// The diagnostic state belongs to Global, so check it before touching a deleted
// User arena. Standalone resources retain their normal owner-lifetime contract.
class MutationScope {
public:
    MutationScope() noexcept = default;
    explicit MutationScope(Memory);
    Memory get(std::source_location = std::source_location::current()) const;

    bool bound() const noexcept {
        return memory_ != nullptr;
    }

private:
    Memory memory_ = nullptr;
    const ContextState* state_ = nullptr;
    std::uint64_t identity_ = 0;
};

struct NamedMutationValues {
    explicit NamedMutationValues(Memory memory) : values(memory) {}

    Record values;
};

struct IndexedMutationValues {
    IndexedMutationValues(Memory, const EntitySymbols&, std::size_t);
    const EntitySymbols* symbols;
    Vector<std::pair<FieldSlot, Value>> values;
    Record extras;
    mutable std::optional<Record> legacy;
};

struct NamedMutationField {
    NamedMutationField(Memory memory, std::string_view name) : name(name, memory) {}

    String name;
};
}

// An owned transport identity. Layout admission is separate from name ordering.
class MutationField {
public:
    using allocator_type = Allocator;
    MutationField(Memory, const EntitySymbols&, FieldSlot);
    MutationField(Memory, std::string_view);
    MutationField(Memory, const MutationField&);

    MutationField(std::allocator_arg_t, Allocator a, const EntitySymbols& symbols, FieldSlot slot)
        : MutationField(a.resource(), symbols, slot) {}

    MutationField(std::allocator_arg_t, Allocator a, std::string_view name)
        : MutationField(a.resource(), name) {}

    MutationField(std::allocator_arg_t, Allocator a, const MutationField& other)
        : MutationField(a.resource(), other) {}

    MutationField(std::allocator_arg_t, Allocator a, MutationField&& other)
        : MutationField(detail::move_to(a.resource(), std::move(other))) {}

    MutationField(const MutationField&) = delete;
    MutationField(MutationField&&) noexcept = default;

    MutationField& operator=(MutationField&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return scope_.get();
    }

    std::string_view name() const;
    const EntitySymbols* symbols() const;
    std::optional<FieldSlot> slot() const;

    bool operator==(const MutationField& other) const {
        return name() == other.name();
    }

    std::strong_ordering operator<=>(const MutationField& other) const {
        return name() <=> other.name();
    }

private:
    friend void write_debug(DebugWriter&, const MutationField&);
    detail::MutationScope scope_;
    const EntitySymbols* symbols_ = nullptr;
    FieldSlot slot_{0};
    detail::ScopedBox<detail::NamedMutationField> named_;
};

// Ordered borrowed entries, without materializing the compatibility map.
class NamedEntries {
public:
    class Iterator {
    public:
        using value_type = std::pair<std::string_view, const Value&>;
        using difference_type = std::ptrdiff_t;
        using iterator_category = std::input_iterator_tag;
        Iterator() = default;
        value_type operator*() const;
        Iterator& operator++();

        void operator++(int) {
            ++*this;
        }

        bool operator==(const Iterator&) const;

    private:
        friend class NamedEntries;
        friend class FieldEntries;
        Iterator(detail::MutationScope, const Record*, const detail::IndexedMutationValues*, bool);
        bool is_fixed() const;
        detail::MutationScope scope_;
        const Record* named_ = nullptr;
        const detail::IndexedMutationValues* indexed_ = nullptr;
        Record::const_iterator named_position_;
        std::size_t fixed_position_ = 0;
    };

    Iterator begin() const;
    Iterator end() const;

private:
    friend class MutationValues;
    friend class FieldEntries;

    NamedEntries(detail::MutationScope scope,
                 const Record* named,
                 const detail::IndexedMutationValues* indexed)
        : scope_(scope), named_(named), indexed_(indexed) {}

    detail::MutationScope scope_;
    const Record* named_;
    const detail::IndexedMutationValues* indexed_;
};

class FieldEntries {
public:
    class Iterator {
    public:
        using value_type = std::pair<MutationField, const Value&>;
        using difference_type = std::ptrdiff_t;
        using iterator_category = std::input_iterator_tag;
        Iterator() = default;
        value_type operator*() const;

        Iterator& operator++() {
            ++position_;
            return *this;
        }

        void operator++(int) {
            ++*this;
        }

        bool operator==(const Iterator& other) const {
            return position_ == other.position_;
        }

    private:
        friend class FieldEntries;

        explicit Iterator(NamedEntries::Iterator position) : position_(position) {}

        NamedEntries::Iterator position_;
    };

    Iterator begin() const {
        return Iterator(entries_.begin());
    }

    Iterator end() const {
        return Iterator(entries_.end());
    }

private:
    friend class MutationValues;

    explicit FieldEntries(NamedEntries entries) : entries_(entries) {}

    NamedEntries entries_;
};

class MutationValues {
public:
    using allocator_type = Allocator;

    // Existing C++ map syntax is an explicit legacy boundary. Writable map
    // access demotes to Named; const access caches one read-only named view.
    class LegacyFields {
    public:
        explicit LegacyFields(MutationValues& owner) noexcept : owner_(&owner) {}

        LegacyFields(const LegacyFields&) = delete;
        LegacyFields& operator=(const LegacyFields&) = delete;
        LegacyFields& operator=(LegacyFields&&);
        LegacyFields& operator=(Record&&);
        LegacyFields& operator=(const Record&);

        operator Record&() & {
            return writable();
        }

        // A const-volatile lvalue receiver excludes temporaries in C++20.
        // Rvalues then have one consuming conversion, including at const-map
        // call sites, without ambiguous Record assignment/Value overloads.
        operator const Record&() const volatile& {
            return owner_->legacy();
        }

        operator Record&&() && {
            return std::move(writable());
        }

        Record::allocator_type get_allocator() const {
            return Record::allocator_type(owner_->memory_resource());
        }

        FieldEntries operator()() const {
            return FieldEntries(owner_->named_entries());
        }

        bool empty() const {
            return owner_->is_empty();
        }

        std::size_t size() const {
            return owner_->len();
        }

        bool contains(std::string_view name) const {
            return owner_->contains_key(name);
        }

        auto begin() {
            return writable().begin();
        }

        auto end() {
            return writable().end();
        }

        auto begin() const {
            return readable().begin();
        }

        auto end() const {
            return readable().end();
        }

        auto cbegin() const {
            return readable().cbegin();
        }

        auto cend() const {
            return readable().cend();
        }

        auto find(std::string_view name) {
            return writable().find(name);
        }

        auto find(std::string_view name) const {
            return readable().find(name);
        }

        Value& at(const String& name) {
            return writable().at(name);
        }

        const Value& at(const String& name) const {
            return readable().at(name);
        }

        template <class... Args>
        auto emplace(Args&&... args) {
            return writable().emplace(std::forward<Args>(args)...);
        }

        template <class... Args>
        auto try_emplace(Args&&... args) {
            return writable().try_emplace(std::forward<Args>(args)...);
        }

        template <class... Args>
        auto insert_or_assign(Args&&... args) {
            return writable().insert_or_assign(std::forward<Args>(args)...);
        }

        template <class... Args>
        auto erase(Args&&... args) {
            return writable().erase(std::forward<Args>(args)...);
        }

        void clear() {
            writable().clear();
        }

        void swap(Record& other) {
            writable().swap(other);
        }

        void swap(LegacyFields& other) {
            writable().swap(other.writable());
        }

        bool operator==(const Record& other) const {
            return readable() == other;
        }

        bool operator==(const LegacyFields& other) const {
            return *owner_ == *other.owner_;
        }

    private:
        Record& writable() {
            return owner_->legacy_mut();
        }

        const Record& readable() const {
            return owner_->legacy();
        }

        MutationValues* owner_;
    };

    LegacyFields fields;
    explicit MutationValues(Memory);
    MutationValues(Memory, const Record&);
    MutationValues(Memory, Record&&);
    MutationValues(Memory, const MutationValues&);

    MutationValues(std::allocator_arg_t, Allocator a) : MutationValues(a.resource()) {}

    MutationValues(std::allocator_arg_t, Allocator a, const Record& values)
        : MutationValues(a.resource(), values) {}

    MutationValues(std::allocator_arg_t, Allocator a, Record&& values)
        : MutationValues(a.resource(), std::move(values)) {}

    MutationValues(std::allocator_arg_t, Allocator a, const MutationValues& other)
        : MutationValues(a.resource(), other) {}

    MutationValues(std::allocator_arg_t, Allocator a, MutationValues&& other)
        : MutationValues(detail::move_to(a.resource(), std::move(other))) {}

    MutationValues(const MutationValues&) = delete;
    MutationValues(MutationValues&&) noexcept;
    ~MutationValues() = default;

    MutationValues& operator=(MutationValues&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return scope_.get();
    }

    static MutationValues indexed(Memory, const EntitySymbols&);
    static MutationValues indexed_with_capacity(Memory, const EntitySymbols&, std::size_t);
    MutationValues clone_with_capacity(Memory destination, std::size_t extra) const;
    const EntitySymbols* symbols() const;
    void bind_symbols(const EntitySymbols&);
    std::size_t len() const;

    bool is_empty() const {
        return len() == 0;
    }

    // Retained map-style calls are explicit compatibility boundaries. Runtime
    // readers use get()/named_entries() to keep sparse indexed storage borrowed.
    bool empty() const {
        return is_empty();
    }

    std::size_t size() const {
        return len();
    }

    bool contains(std::string_view name) const {
        return contains_key(name);
    }

    auto find(std::string_view name) {
        return fields.find(name);
    }

    auto find(std::string_view name) const {
        return fields.find(name);
    }

    Value& at(const String& name) {
        return fields.at(name);
    }

    const Value& at(std::string_view name) const {
        if (const auto* value = get(name)) {
            return *value;
        }
        throw std::out_of_range("MutationValues field not found");
    }

    template <class... Args>
    auto emplace(Args&&... args) {
        return fields.emplace(std::forward<Args>(args)...);
    }

    template <class... Args>
    auto insert_or_assign(Args&&... args) {
        return fields.insert_or_assign(std::forward<Args>(args)...);
    }

    const Value* get(std::string_view) const;
    const Value* get_slot(const EntitySymbols&, FieldSlot) const;

    bool contains_key(std::string_view name) const {
        return get(name) != nullptr;
    }

    std::optional<Value> insert(std::string_view name, Value value) {
        return insert_named(name, std::move(value));
    }

    std::optional<Value> insert_named(std::string_view, Value);
    std::optional<Value> insert_slot(const EntitySymbols&, FieldSlot, Value);
    std::optional<Value> insert_field(MutationField, Value);
    std::optional<Value> remove(std::string_view);
    NamedEntries named_entries() const;
    Vector<std::pair<MutationField, Value>> into_fields() &&;
    Vector<std::pair<MutationField, Value>> into_fields(Memory destination) &&;
    CompactRow to_compact_row(Memory destination) const;
    void merge(MutationValues);
    bool operator==(const MutationValues&) const;

    auto begin() {
        return fields.begin();
    }

    auto end() {
        return fields.end();
    }

    auto begin() const {
        return fields.begin();
    }

    auto end() const {
        return fields.end();
    }

    Record copy_map(Memory destination) const;
    Record into_map(Memory destination) &&;

private:
    friend void write_debug(DebugWriter&, const MutationValues&);
    using NamedBox = detail::ScopedBox<detail::NamedMutationValues>;
    using IndexedBox = detail::ScopedBox<detail::IndexedMutationValues>;
    detail::MutationScope scope_;
    mutable std::variant<std::monostate, NamedBox, IndexedBox> storage_;
    detail::IndexedMutationValues* indexed_data() const;
    Record* named_data() const;
    const Record& legacy() const;
    Record& legacy_mut();
    void clear_storage();
};
}
