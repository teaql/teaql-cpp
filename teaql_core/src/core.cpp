#include <teaql/core/meta.hpp>
#include <teaql/core/query.hpp>
#include <teaql/core/debug.hpp>
#include <algorithm>
#include <limits>
#include <atomic>

namespace teaql {
namespace detail {
MetadataScope::MetadataScope(Memory memory) : memory_(memory) {
    if (!memory) {
        throw std::invalid_argument("Metadata allocation requires an explicit resource");
    }
    if (auto* arena = dynamic_cast<Arena*>(memory)) {
        state_ = arena->context_state();
        identity_ = arena->allocation_identity(0);
    }
    get();
}

Memory MetadataScope::get(std::source_location access) const {
    if (state_ && (state_->phase == ContextState::Phase::Closing ||
                   state_->phase == ContextState::Phase::Closed)) {
        throw ReferenceError(ReferenceError::Kind::Closed, identity_, access, state_->closed_at);
    }
    if (auto* arena = dynamic_cast<Arena*>(memory_)) {
        arena->check_thread();
        if (arena->closed() || arena->closing()) {
            throw ReferenceError(ReferenceError::Kind::Closed, identity_, access);
        }
    }
    return memory_;
}

bool MetadataScope::is_open() const noexcept {
    if (state_ && (state_->phase == ContextState::Phase::Closing ||
                   state_->phase == ContextState::Phase::Closed)) {
        return false;
    }
    if (auto* arena = dynamic_cast<Arena*>(memory_)) {
        return !arena->closed() && !arena->closing();
    }
    return true;
}

struct DescriptorCell {
    std::atomic<std::size_t> handles{1};
    bool mutable_aliases = false;
    bool arena_owned;
    EntityDescriptorData data;

    template <class Source>
    DescriptorCell(Memory memory, Source&& source)
        : arena_owned(dynamic_cast<Arena*>(memory) != nullptr),
          data(std::allocator_arg, Allocator(memory), std::forward<Source>(source)) {}
};
}

namespace {
template <class Source>
detail::DescriptorCell* descriptor_cell(Memory memory, Source&& source) {
    if (auto* arena = dynamic_cast<Arena*>(memory)) {
        return &arena->make_payload<detail::DescriptorCell>(memory, std::forward<Source>(source));
    }
    return std::pmr::polymorphic_allocator<detail::DescriptorCell>(memory)
        .new_object<detail::DescriptorCell>(memory, std::forward<Source>(source));
}
}

EntityDescriptorData::EntityDescriptorData(std::allocator_arg_t,
                                           Allocator a,
                                           std::string_view value)
    : name(value, a.resource()), table_name(default_table_name(a.resource(), value)),
      properties(a.resource()), relations(a.resource()), audit_mask_fields(a.resource()),
      joined_parent(a.resource()), inheritance_children(a.resource()) {}

EntityDescriptorData::EntityDescriptorData(std::allocator_arg_t,
                                           Allocator a,
                                           const EntityDescriptorData& other)
    : name(other.name, a.resource()), symbols(other.symbols),
      table_name(other.table_name, a.resource()),
      data_service(detail::clone_in(a.resource(), other.data_service)),
      properties(other.properties, a.resource()), relations(other.relations, a.resource()),
      audit_mask_fields(other.audit_mask_fields, a.resource()),
      audit_mask_fields_declared(other.audit_mask_fields_declared),
      audit_value_max_len(other.audit_value_max_len),
      joined_parent(std::allocator_arg, a, other.joined_parent),
      inheritance_children(other.inheritance_children, a.resource()) {}

EntityDescriptorData::~EntityDescriptorData() = default;

bool EntityDescriptorData::operator==(const EntityDescriptorData& other) const {
    return name == other.name && symbols == other.symbols && table_name == other.table_name &&
           data_service == other.data_service && properties == other.properties &&
           relations == other.relations && audit_mask_fields == other.audit_mask_fields &&
           audit_mask_fields_declared == other.audit_mask_fields_declared &&
           audit_value_max_len == other.audit_value_max_len &&
           inheritance_children == other.inheritance_children &&
           bool(joined_parent) == bool(other.joined_parent) &&
           (!joined_parent || *joined_parent == *other.joined_parent);
}

EntityDescriptor::EntityDescriptor(std::allocator_arg_t, Allocator a, std::string_view value)
    : scope_(a.resource()), cell_(descriptor_cell(a.resource(), value)) {}

EntityDescriptor::EntityDescriptor(std::allocator_arg_t, Allocator a, const EntityDescriptor& other)
    : scope_(a.resource()) {
    const auto& data = other.read();
    if (a.resource() == other.memory_resource() && !other.cell_->mutable_aliases) {
        cell_ = other.cell_;
        auto count = cell_->handles.load(std::memory_order_relaxed);
        do {
            if (count == std::numeric_limits<std::size_t>::max()) {
                cell_ = nullptr;
                throw std::length_error("Too many metadata handles");
            }
        } while (
            !cell_->handles.compare_exchange_weak(count, count + 1, std::memory_order_relaxed));
    } else {
        cell_ = descriptor_cell(a.resource(), data);
    }
}

EntityDescriptor::EntityDescriptor(std::allocator_arg_t, Allocator a, EntityDescriptor&& other)
    : EntityDescriptor(detail::move_to(a.resource(), std::move(other))) {}

EntityDescriptor::EntityDescriptor(EntityDescriptor&& other) noexcept
    : scope_(other.scope_), cell_(std::exchange(other.cell_, nullptr)) {}

EntityDescriptor::~EntityDescriptor() {
    release();
}

void EntityDescriptor::release() noexcept {
    if (!cell_ || !scope_.is_open()) {
        return;
    }
    if (cell_->handles.fetch_sub(1, std::memory_order_acq_rel) == 1 && !cell_->arena_owned) {
        std::pmr::polymorphic_allocator<detail::DescriptorCell>(scope_.get()).delete_object(cell_);
    }
    cell_ = nullptr;
}

const EntityDescriptorData& EntityDescriptor::read() const {
    scope_.get();
    if (!cell_) {
        throw std::logic_error("Moved-from metadata descriptor");
    }
    return cell_->data;
}

EntityDescriptorData& EntityDescriptor::writable(bool exposed) {
    read();
    if (cell_->handles.load(std::memory_order_acquire) > 1) {
        auto* replacement = descriptor_cell(memory_resource(), cell_->data);
        release();
        cell_ = replacement;
    }
    cell_->mutable_aliases |= exposed;
    return cell_->data;
}

EntityDescriptorData& EntityDescriptor::edit() {
    return writable(true);
}

EntityDescriptor& EntityDescriptor::freeze() {
    read();
    if (cell_->mutable_aliases) {
        auto* replacement = descriptor_cell(memory_resource(), cell_->data);
        release();
        cell_ = replacement;
    }
    return *this;
}

bool EntityDescriptor::operator==(const EntityDescriptor& other) const {
    return read() == other.read();
}

EntityDescriptor& EntityDescriptor::table(std::string_view value) {
    writable(false).table_name = value;
    return *this;
}

EntityDescriptor& EntityDescriptor::service(std::string_view value) {
    String copy(value, memory_resource());
    writable(false).data_service.emplace(std::move(copy));
    return *this;
}

PropertyDescriptor&
EntityDescriptor::property(std::string_view field, DataType type, std::string_view column) {
    auto& data = writable(false);
    data.properties.emplace_back(field, type, column);
    cell_->mutable_aliases = true;
    return data.properties.back();
}

EntityDescriptor& EntityDescriptor::property(const PropertyDescriptor& value) {
    writable(false).properties.emplace_back(value);
    return *this;
}

RelationDescriptor& EntityDescriptor::relation(std::string_view name, std::string_view target) {
    auto& data = writable(false);
    data.relations.emplace_back(name, target);
    cell_->mutable_aliases = true;
    return data.relations.back();
}

EntityDescriptor& EntityDescriptor::relation(const RelationDescriptor& value) {
    writable(false).relations.emplace_back(value);
    return *this;
}

EntityDescriptor& EntityDescriptor::audit_max_length(std::optional<std::size_t> value) {
    writable(false).audit_value_max_len = value;
    return *this;
}

EntityDescriptor& EntityDescriptor::with_symbols(const EntitySymbols& value) {
    auto checked = value.validate(memory_resource());
    if (!checked) {
        std::string message("invalid generated symbols: ");
        message += detail::debug_text(memory_resource(), checked.error());
        throw std::invalid_argument(message);
    }
    if (value.name() != std::optional<std::string_view>(read().name)) {
        std::string message(
            "assertion `left == right` failed: entity symbol dictionary mismatch\n  left: Some(");
        message += detail::debug_text(memory_resource(), *value.name());
        message += ")\n right: Some(";
        message += detail::debug_text(memory_resource(), read().name);
        message += ')';
        throw std::invalid_argument(message);
    }
    writable(false).symbols = &value;
    return *this;
}

EntityDescriptor& EntityDescriptor::inherits(const EntityDescriptor& parent) {
    auto snapshot = detail::make_box<EntityDescriptor>(memory_resource(), parent);
    const auto missing =
        std::ranges::count_if(snapshot->read().properties, [&](const auto& property) {
            return !property_by_name(property.name);
        });
    auto& data = writable(false);
    data.properties.reserve(data.properties.size() + static_cast<std::size_t>(missing));
    for (const auto& property : snapshot->read().properties) {
        if (!property_by_name(property.name)) {
            data.properties.emplace_back(property);
        }
    }
    data.joined_parent = std::move(snapshot);
    return *this;
}

EntityDescriptor& EntityDescriptor::inheritance_child(std::string_view name,
                                                      std::string_view table,
                                                      std::string_view id_column) {
    writable(false).inheritance_children.emplace_back(name, table, id_column);
    return *this;
}

const EntityDescriptor& EntityDescriptor::inheritance_root() const {
    const auto* root = this;
    while (root->read().joined_parent) {
        root = root->read().joined_parent.get();
    }
    return *root;
}

EntityDescriptor EntityDescriptor::storage_descriptor(Memory destination) const {
    EntityDescriptor storage(std::allocator_arg, Allocator(destination), *this);
    auto& data = storage.writable(false);
    if (const auto& parent = read().joined_parent) {
        std::erase_if(data.properties, [&](const auto& property) {
            return !property.is_id && parent->property_by_name(property.name);
        });
        std::erase_if(data.relations, [&](const auto& relation) {
            return parent->relation_by_name(relation.name) ||
                   !storage.property_by_name(relation.local_key);
        });
    }
    data.joined_parent.reset();
    data.inheritance_children.clear();
    return storage;
}

std::optional<std::int64_t> Value::try_i64() const {
    if (auto v = std::get_if<Decimal>(&data)) {
        return v->is_integer() ? v->to_i64() : std::nullopt;
    }
    if (auto v = std::get_if<std::int64_t>(&data)) {
        return *v;
    }
    if (auto v = std::get_if<std::uint64_t>(&data); v && *v <= std::uint64_t(INT64_MAX)) {
        return std::int64_t(*v);
    }
    return {};
}

std::optional<std::int32_t> Value::try_i32() const {
    auto value = try_i64();
    if (!value || *value < INT32_MIN || *value > INT32_MAX) {
        return {};
    }
    return static_cast<std::int32_t>(*value);
}

std::optional<std::uint64_t> Value::try_u64() const {
    if (auto v = std::get_if<Decimal>(&data)) {
        return v->is_integer() ? v->to_u64() : std::nullopt;
    }
    if (auto v = std::get_if<std::uint64_t>(&data)) {
        return *v;
    }
    if (auto v = std::get_if<std::int64_t>(&data); v && *v >= 0) {
        return std::uint64_t(*v);
    }
    return {};
}

String default_table_name(Memory r, std::string_view name) {
    String out(r);
    for (std::size_t i = 0; i < name.size(); ++i) {
        auto c = name[i];
        if (c >= 'A' && c <= 'Z') {
            if (i) {
                out += '_';
            }
            c = char(c - 'A' + 'a');
        }
        out += c;
    }
    out += "_data";
    return out;
}

Record clone_record(Memory r, const Record& source) {
    Record result(r);
    for (const auto& [key, value] : source) {
        result.emplace(String(key, r), Value(r, value));
    }
    return result;
}

const PropertyDescriptor* EntityDescriptor::find_property(std::string_view field) const {
    for (const auto& p : read().properties) {
        if (p.name == field) {
            return &p;
        }
    }
    return nullptr;
}

const RelationDescriptor* EntityDescriptor::find_relation(std::string_view name) const {
    for (const auto& relation : read().relations) {
        if (relation.name == name) {
            return &relation;
        }
    }
    return nullptr;
}

const PropertyDescriptor& EntityDescriptor::require_property(std::string_view field) const {
    if (const auto* p = find_property(field)) {
        return *p;
    }
    throw std::invalid_argument("UnknownField");
}

const RelationDescriptor& EntityDescriptor::require_relation(std::string_view name) const {
    if (const auto* relation = find_relation(name)) {
        return *relation;
    }
    throw std::invalid_argument("UnknownRelation");
}

const PropertyDescriptor* EntityDescriptor::id_property() const {
    for (const auto& p : read().properties) {
        if (p.is_id) {
            return &p;
        }
    }
    return nullptr;
}

const PropertyDescriptor* EntityDescriptor::version_property() const {
    for (const auto& p : read().properties) {
        if (p.is_version) {
            return &p;
        }
    }
    return nullptr;
}

const PropertyDescriptor& EntityDescriptor::require_id_property() const {
    if (const auto* p = id_property()) {
        return *p;
    }
    throw std::invalid_argument("MissingIdProperty");
}

const PropertyDescriptor& EntityDescriptor::require_version_property() const {
    if (const auto* p = version_property()) {
        return *p;
    }
    throw std::invalid_argument("MissingVersionProperty");
}
}
