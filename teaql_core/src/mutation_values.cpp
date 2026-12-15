#include <teaql/core/mutation_values.hpp>
#include <teaql/core/row.hpp>
#include <algorithm>
#include <limits>

namespace teaql {
namespace detail {
MutationScope::MutationScope(Memory memory) : memory_(memory) {
    if (!memory) {
        throw std::invalid_argument("Mutation allocation requires an explicit resource");
    }
    if (auto* arena = dynamic_cast<Arena*>(memory)) {
        state_ = arena->context_state();
        identity_ = arena->allocation_identity(0);
    }
    get();
}

Memory MutationScope::get(std::source_location where) const {
    if (!memory_) {
        throw ReferenceError(ReferenceError::Kind::Invalid, 0, where);
    }
    if (state_ && (state_->phase == ContextState::Phase::Closing ||
                   state_->phase == ContextState::Phase::Closed)) {
        throw ReferenceError(ReferenceError::Kind::Closed, identity_, where, state_->closed_at);
    }
    if (auto* arena = dynamic_cast<Arena*>(memory_)) {
        arena->check_thread();
        if (arena->closed() || arena->closing()) {
            throw ReferenceError(ReferenceError::Kind::Closed, identity_, where);
        }
    }
    return memory_;
}

IndexedMutationValues::IndexedMutationValues(Memory memory,
                                             const EntitySymbols& layout,
                                             std::size_t capacity)
    : symbols(&layout), values(memory), extras(memory) {
    values.reserve(std::min(capacity, layout.fields().size()));
}
}

namespace {
template <class T, class... Args>
detail::ScopedBox<T> mutation_payload(Memory memory, Args&&... args) {
    if (auto* arena = dynamic_cast<Arena*>(memory)) {
        return detail::ScopedBox<T>(&arena->make_payload<T>(memory, std::forward<Args>(args)...),
                                    detail::ScopedDelete<T>{});
    }
    return detail::make_box<T>(memory, memory, std::forward<Args>(args)...);
}

auto slot_position(detail::IndexedMutationValues& data, FieldSlot slot) {
    return std::lower_bound(
        data.values.begin(), data.values.end(), slot, [](const auto& pair, FieldSlot key) {
            return pair.first < key;
        });
}

std::optional<Value>
insert_record(Memory memory, Record& values, std::string_view name, Value value) {
    auto found = values.find(name);
    if (found == values.end()) {
        values.emplace(String(name, memory), Value(memory, std::move(value)));
        return std::nullopt;
    }
    auto replacement = Value(memory, std::move(value));
    auto old = std::move(found->second);
    found->second = std::move(replacement);
    return old;
}

std::optional<Value> remove_record(Record& values, std::string_view name) {
    auto found = values.find(name);
    if (found == values.end()) {
        return std::nullopt;
    }
    auto result = std::move(found->second);
    values.erase(found);
    return result;
}
}

MutationField::MutationField(Memory memory, const EntitySymbols& symbols, FieldSlot slot)
    : scope_(memory), symbols_(&symbols), slot_(slot) {}

MutationField::MutationField(Memory memory, std::string_view name)
    : scope_(memory), named_(mutation_payload<detail::NamedMutationField>(memory, name)) {}

MutationField::MutationField(Memory memory, const MutationField& other)
    : scope_(memory), symbols_(other.symbols()), slot_(other.slot_) {
    if (!symbols_) {
        named_ = mutation_payload<detail::NamedMutationField>(memory, other.name());
    }
}

std::string_view MutationField::name() const {
    scope_.get();
    if (symbols_) {
        auto name = symbols_->field(slot_);
        if (!name) {
            throw std::out_of_range("validated field slot");
        }
        return *name;
    }
    if (!named_) {
        throw std::logic_error("Moved-from mutation field");
    }
    return named_->name;
}

const EntitySymbols* MutationField::symbols() const {
    scope_.get();
    return symbols_;
}

std::optional<FieldSlot> MutationField::slot() const {
    scope_.get();
    return symbols_ ? std::optional(slot_) : std::nullopt;
}

NamedEntries::Iterator::Iterator(detail::MutationScope scope,
                                 const Record* named,
                                 const detail::IndexedMutationValues* indexed,
                                 bool end)
    : scope_(scope), named_(named), indexed_(indexed) {
    scope_.get();
    if (named_) {
        named_position_ = end ? named_->end() : named_->begin();
    }
    if (indexed_ && end) {
        fixed_position_ = indexed_->values.size();
    }
}

bool NamedEntries::Iterator::is_fixed() const {
    scope_.get();
    if (!indexed_ || fixed_position_ == indexed_->values.size()) {
        return false;
    }
    const auto name = indexed_->symbols->field(indexed_->values[fixed_position_].first);
    if (!name) {
        throw std::out_of_range("validated field slot");
    }
    return !named_ || named_position_ == named_->end() || *name < named_position_->first;
}

NamedEntries::Iterator::value_type NamedEntries::Iterator::operator*() const {
    if (is_fixed()) {
        const auto& [slot, value] = indexed_->values[fixed_position_];
        return {*indexed_->symbols->field(slot), value};
    }
    if (!named_ || named_position_ == named_->end()) {
        throw std::out_of_range("Mutation entry iterator is exhausted");
    }
    return {named_position_->first, named_position_->second};
}

NamedEntries::Iterator& NamedEntries::Iterator::operator++() {
    if (is_fixed()) {
        ++fixed_position_;
        return *this;
    }
    if (named_ && named_position_ != named_->end()) {
        ++named_position_;
        return *this;
    }
    throw std::out_of_range("Mutation entry iterator is exhausted");
    return *this;
}

bool NamedEntries::Iterator::operator==(const Iterator& other) const {
    if (!scope_.bound() || !other.scope_.bound()) {
        return scope_.bound() == other.scope_.bound();
    }
    scope_.get();
    other.scope_.get();
    return named_ == other.named_ && indexed_ == other.indexed_ &&
           fixed_position_ == other.fixed_position_ &&
           (!named_ || named_position_ == other.named_position_);
}

NamedEntries::Iterator NamedEntries::begin() const {
    return Iterator(scope_, named_, indexed_, false);
}

NamedEntries::Iterator NamedEntries::end() const {
    return Iterator(scope_, named_, indexed_, true);
}

FieldEntries::Iterator::value_type FieldEntries::Iterator::operator*() const {
    auto memory = position_.scope_.get();
    if (position_.is_fixed()) {
        const auto& [slot, value] = position_.indexed_->values[position_.fixed_position_];
        return {MutationField(memory, *position_.indexed_->symbols, slot), value};
    }
    auto [name, value] = *position_;
    return {MutationField(memory, name), value};
}

MutationValues::MutationValues(Memory memory) : fields(*this), scope_(memory) {}

MutationValues::MutationValues(Memory memory, const Record& values) : MutationValues(memory) {
    auto named = mutation_payload<detail::NamedMutationValues>(memory);
    named->values = clone_record(memory, values);
    storage_ = std::move(named);
}

MutationValues::MutationValues(Memory memory, Record&& values) : MutationValues(memory) {
    auto named = mutation_payload<detail::NamedMutationValues>(memory);
    const auto adopt_values = [&]() {
        if (memory == values.get_allocator().resource()) {
            named->values.swap(values);
            return;
        }
        named->values = clone_record(memory, values);
        values.clear();
    };
    adopt_values();
    storage_ = std::move(named);
}

MutationValues::MutationValues(Memory memory, const MutationValues& other)
    : MutationValues(other.clone_with_capacity(memory, 0)) {}

MutationValues::MutationValues(MutationValues&& other) noexcept
    : fields(*this), scope_(other.scope_), storage_(std::move(other.storage_)) {
    other.storage_.emplace<std::monostate>();
}

MutationValues MutationValues::indexed(Memory memory, const EntitySymbols& symbols) {
    return indexed_with_capacity(memory, symbols, 0);
}

MutationValues MutationValues::indexed_with_capacity(Memory memory,
                                                     const EntitySymbols& symbols,
                                                     std::size_t capacity) {
    MutationValues result(memory);
    result.storage_ = mutation_payload<detail::IndexedMutationValues>(memory, symbols, capacity);
    return result;
}

detail::IndexedMutationValues* MutationValues::indexed_data() const {
    scope_.get();
    auto pointer = std::get_if<IndexedBox>(&storage_);
    return pointer ? pointer->get() : nullptr;
}

Record* MutationValues::named_data() const {
    scope_.get();
    auto pointer = std::get_if<NamedBox>(&storage_);
    return pointer ? &(*pointer)->values : nullptr;
}

const EntitySymbols* MutationValues::symbols() const {
    auto* data = indexed_data();
    return data ? data->symbols : nullptr;
}

MutationValues MutationValues::clone_with_capacity(Memory destination, std::size_t extra) const {
    auto* data = indexed_data();
    if (!data) {
        if (auto* values = named_data()) {
            return MutationValues(destination, *values);
        }
        return MutationValues(destination);
    }
    auto capacity = data->values.size();
    capacity += std::min(extra, std::numeric_limits<std::size_t>::max() - capacity);
    auto result = indexed_with_capacity(destination, *data->symbols, capacity);
    auto* target = result.indexed_data();
    for (const auto& [slot, value] : data->values) {
        target->values.emplace_back(slot, Value(destination, value));
    }
    target->extras = clone_record(destination, data->extras);
    return result;
}

void MutationValues::bind_symbols(const EntitySymbols& symbols) {
    auto memory = memory_resource();
    if (auto* current = this->symbols()) {
        if (!current->same_layout(symbols)) {
            throw std::invalid_argument("cannot mix generated symbol layouts");
        }
        return;
    }
    auto next = indexed_with_capacity(memory, symbols, len());
    auto* target = next.indexed_data();
    auto* old = named_data();
    // Reserve every fixed assignment before moving payloads. Unknown names can
    // transfer their existing map nodes; fixed names no longer need nodes.
    if (old) {
        for (const auto& [name, value] : *old) {
            if (auto slot = symbols.slot(name)) {
                target->values.emplace(slot_position(*target, *slot), *slot, Value(memory));
            }
        }
        for (auto position = old->begin(); position != old->end();) {
            auto current = position++;
            if (auto slot = symbols.slot(current->first)) {
                slot_position(*target, *slot)->second = std::move(current->second);
                old->erase(current);
                continue;
            }
            target->extras.insert(old->extract(current));
        }
    }
    clear_storage();
    storage_ = std::move(next.storage_);
}

std::size_t MutationValues::len() const {
    if (auto* indexed = indexed_data()) {
        return indexed->values.size() + indexed->extras.size();
    }
    auto* named = named_data();
    return named ? named->size() : 0;
}

const Value* MutationValues::get(std::string_view name) const {
    if (auto* indexed = indexed_data()) {
        if (auto slot = indexed->symbols->slot(name)) {
            auto found = slot_position(*indexed, *slot);
            return found != indexed->values.end() && found->first == *slot ? &found->second
                                                                           : nullptr;
        }
        auto found = indexed->extras.find(name);
        return found == indexed->extras.end() ? nullptr : &found->second;
    }
    auto* named = named_data();
    if (!named) {
        return nullptr;
    }
    auto found = named->find(name);
    return found == named->end() ? nullptr : &found->second;
}

const Value* MutationValues::get_slot(const EntitySymbols& symbols, FieldSlot slot) const {
    scope_.get();
    auto name = symbols.field(slot);
    if (!name) {
        return nullptr;
    }
    if (auto* indexed = indexed_data()) {
        if (!indexed->symbols->same_layout(symbols)) {
            return nullptr;
        }
        auto found = slot_position(*indexed, slot);
        return found != indexed->values.end() && found->first == slot ? &found->second : nullptr;
    }
    return get(*name);
}

std::optional<Value> MutationValues::insert_named(std::string_view name, Value value) {
    auto memory = memory_resource();
    if (auto* indexed = indexed_data()) {
        if (auto slot = indexed->symbols->slot(name)) {
            return insert_slot(*indexed->symbols, *slot, std::move(value));
        }
        indexed->legacy.reset();
        return insert_record(memory, indexed->extras, name, std::move(value));
    }
    return insert_record(memory, legacy_mut(), name, std::move(value));
}

std::optional<Value>
MutationValues::insert_slot(const EntitySymbols& symbols, FieldSlot slot, Value value) {
    auto memory = memory_resource();
    auto name = symbols.field(slot);
    if (!name) {
        throw std::out_of_range("field slot outside generated layout");
    }
    auto* indexed = indexed_data();
    if (!indexed) {
        return insert_named(*name, std::move(value));
    }
    if (!indexed->symbols->same_layout(symbols)) {
        throw std::invalid_argument("cannot mix generated symbol layouts");
    }
    indexed->legacy.reset();
    auto found = slot_position(*indexed, slot);
    auto replacement = Value(memory, std::move(value));
    if (found == indexed->values.end() || found->first != slot) {
        indexed->values.emplace(found, slot, std::move(replacement));
        return std::nullopt;
    }
    auto old = std::move(found->second);
    found->second = std::move(replacement);
    return old;
}

std::optional<Value> MutationValues::insert_field(MutationField field, Value value) {
    if (auto* symbols = field.symbols()) {
        return insert_slot(*symbols, *field.slot(), std::move(value));
    }
    return insert_named(field.name(), std::move(value));
}

std::optional<Value> MutationValues::remove(std::string_view name) {
    if (auto* indexed = indexed_data()) {
        indexed->legacy.reset();
        if (auto slot = indexed->symbols->slot(name)) {
            auto found = slot_position(*indexed, *slot);
            if (found == indexed->values.end() || found->first != *slot) {
                return std::nullopt;
            }
            auto old = std::move(found->second);
            indexed->values.erase(found);
            return old;
        }
        return remove_record(indexed->extras, name);
    }
    auto* named = named_data();
    return named ? remove_record(*named, name) : std::nullopt;
}

NamedEntries MutationValues::named_entries() const {
    auto* indexed = indexed_data();
    return NamedEntries(scope_, indexed ? &indexed->extras : named_data(), indexed);
}

const Record& MutationValues::legacy() const {
    auto memory = memory_resource();
    if (auto* indexed = indexed_data()) {
        if (!indexed->legacy) {
            indexed->legacy.emplace(copy_map(memory));
        }
        return *indexed->legacy;
    }
    if (!named_data()) {
        storage_ = mutation_payload<detail::NamedMutationValues>(memory);
    }
    return *named_data();
}

Record& MutationValues::legacy_mut() {
    auto memory = memory_resource();
    if (indexed_data()) {
        auto named = mutation_payload<detail::NamedMutationValues>(memory);
        named->values = std::move(*this).into_map(memory);
        storage_ = std::move(named);
        return *named_data();
    }
    if (!named_data()) {
        storage_ = mutation_payload<detail::NamedMutationValues>(memory);
    }
    return *named_data();
}

Record MutationValues::copy_map(Memory destination) const {
    Record result(destination);
    for (auto [name, value] : named_entries()) {
        result.insert_or_assign(String(name, destination), Value(destination, value));
    }
    return result;
}

void MutationValues::clear_storage() {
    const auto clear_storage = [&]() {
        if (auto* indexed = indexed_data()) {
            indexed->values.clear();
            indexed->extras.clear();
            indexed->legacy.reset();
            return;
        }
        if (auto* named = named_data()) {
            named->clear();
        }
    };
    clear_storage();
    storage_.emplace<std::monostate>();
}

Record MutationValues::into_map(Memory destination) && {
    auto memory = memory_resource();
    if (destination != memory) {
        auto result = copy_map(destination);
        clear_storage();
        return result;
    }
    if (auto* indexed = indexed_data()) {
        Record result(destination);
        // All throwing key/node allocation precedes moving any source Value.
        for (const auto& [slot, value] : indexed->values) {
            result.try_emplace(String(*indexed->symbols->field(slot), destination),
                               Value(destination));
        }
        result.merge(indexed->extras);
        for (auto& [slot, value] : indexed->values) {
            result.find(*indexed->symbols->field(slot))->second = std::move(value);
        }
        clear_storage();
        return result;
    }
    Record result(destination);
    if (auto* named = named_data()) {
        result.swap(*named);
    }
    clear_storage();
    return result;
}

Vector<std::pair<MutationField, Value>> MutationValues::into_fields() && {
    return std::move(*this).into_fields(memory_resource());
}

Vector<std::pair<MutationField, Value>> MutationValues::into_fields(Memory destination) && {
    auto memory = memory_resource();
    Vector<std::pair<MutationField, Value>> result(destination);
    result.reserve(len());
    auto* indexed = indexed_data();
    const auto* named = indexed ? &indexed->extras : named_data();
    // Copy all named identities before transferring payloads. Fixed fields keep
    // their program-lifetime dictionary and never allocate copied field names.
    if (indexed) {
        for (const auto& [slot, value] : indexed->values) {
            result.emplace_back(MutationField(destination, *indexed->symbols, slot),
                                Value(destination));
        }
    }
    if (named) {
        for (const auto& [name, value] : *named) {
            result.emplace_back(MutationField(destination, name), Value(destination));
        }
    }
    std::size_t position = 0;
    auto transfer = [&](Value& value) {
        if (destination == memory) {
            result[position++].second = std::move(value);
            return;
        }
        result[position++].second = Value(destination, value);
    };
    if (indexed) {
        for (auto& [slot, value] : indexed->values) {
            transfer(value);
        }
    }
    if (named) {
        auto* mutable_named = indexed ? &indexed->extras : named_data();
        for (auto& [name, value] : *mutable_named) {
            transfer(value);
        }
    }
    clear_storage();
    return result;
}

CompactRow MutationValues::to_compact_row(Memory destination) const {
    Vector<String> names(destination);
    Vector<Value> values(destination);
    names.reserve(len());
    values.reserve(len());
    for (auto [name, value] : named_entries()) {
        names.emplace_back(name);
        values.emplace_back(value);
    }
    auto& arena = dynamic_cast<Arena&>(*destination);
    auto& columns = arena.make_payload<ColumnLayout>(std::move(names));
    return CompactRow(std::allocator_arg, Allocator(destination), columns, std::move(values));
}

void MutationValues::merge(MutationValues values) {
    auto memory = memory_resource();
    if (is_empty() && !symbols()) {
        *this = std::move(values);
        return;
    }
    for (auto& [field, value] : std::move(values).into_fields(memory)) {
        insert_field(std::move(field), std::move(value));
    }
}

bool MutationValues::operator==(const MutationValues& other) const {
    auto left_entries = named_entries();
    auto right_entries = other.named_entries();
    auto left = left_entries.begin();
    auto right = right_entries.begin();
    const auto left_end = left_entries.end();
    const auto right_end = right_entries.end();
    while (left != left_end && right != right_end) {
        auto [left_name, left_value] = *left;
        auto [right_name, right_value] = *right;
        if (left_name != right_name || !(left_value == right_value)) {
            return false;
        }
        ++left;
        ++right;
    }
    return left == left_end && right == right_end;
}

MutationValues::LegacyFields& MutationValues::LegacyFields::operator=(LegacyFields&& other) {
    if (this != &other) {
        auto& target = writable();
        auto replacement = std::move(*other.owner_).into_map(owner_->memory_resource());
        target = std::move(replacement);
    }
    return *this;
}

MutationValues::LegacyFields& MutationValues::LegacyFields::operator=(Record&& other) {
    auto memory = owner_->memory_resource();
    if (memory == other.get_allocator().resource()) {
        writable() = std::move(other);
        other.clear();
        return *this;
    }
    auto replacement = clone_record(memory, other);
    writable() = std::move(replacement);
    other.clear();
    return *this;
}

MutationValues::LegacyFields& MutationValues::LegacyFields::operator=(const Record& other) {
    auto replacement = clone_record(owner_->memory_resource(), other);
    writable() = std::move(replacement);
    return *this;
}
}
