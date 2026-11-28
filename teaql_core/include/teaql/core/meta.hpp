#pragma once
#include <teaql/core/symbol.hpp>
#include <teaql/core/value.hpp>
#include <teaql/core/detail/text.hpp>
#include <teaql/core/detail/metadata_fields.hpp>
#include <teaql/memory/arena.hpp>
#include <teaql/memory/scoped.hpp>
#include <stdexcept>
#include <ranges>
#include <span>
#include <concepts>

namespace teaql {
String default_table_name(Memory, std::string_view);

struct PropertyDescriptor {
    using allocator_type = Allocator;
    String name;
    DataType data_type;
    String column_name;
    // Authentic presentation input alias when SQL uses a different spelling.
    std::optional<String> json_column_name;
    std::optional<String> context_root_entity;
    bool nullable = true, is_id = false, is_version = false;
    bool is_int32 = false;
    std::optional<std::uint32_t> max_length, numeric_precision, numeric_scale;

    PropertyDescriptor(Memory r, std::string_view name, DataType type, std::string_view column = {})
        : name(name, r), data_type(type), column_name(column.empty() ? name : column, r) {}

    PropertyDescriptor(std::allocator_arg_t,
                       Allocator a,
                       std::string_view name,
                       DataType type,
                       std::string_view column = {})
        : PropertyDescriptor(a.resource(), name, type, column) {}

    PropertyDescriptor(std::allocator_arg_t, Allocator a, const PropertyDescriptor& other)
        : PropertyDescriptor(a.resource(), other.name, other.data_type, other.column_name) {
        column_name = other.column_name; // Preserve an explicitly empty mapping when cloning.
        nullable = other.nullable;
        is_id = other.is_id;
        is_version = other.is_version;
        is_int32 = other.is_int32;
        max_length = other.max_length;
        numeric_precision = other.numeric_precision;
        numeric_scale = other.numeric_scale;
        json_column_name = detail::clone_in(a.resource(), other.json_column_name);
        context_root_entity = detail::clone_in(a.resource(), other.context_root_entity);
    }

    PropertyDescriptor(const PropertyDescriptor&) = delete;
    PropertyDescriptor(PropertyDescriptor&&) noexcept = default;

    PropertyDescriptor& operator=(PropertyDescriptor&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }

    bool operator==(const PropertyDescriptor&) const = default;

    PropertyDescriptor& not_null() {
        nullable = false;
        return *this;
    }

    PropertyDescriptor& id() {
        if (is_int32) {
            throw std::invalid_argument("identity must not use modeled Integer metadata");
        }
        is_id = true;
        return *this;
    }

    PropertyDescriptor& version() {
        if (is_int32) {
            throw std::invalid_argument("version must not use modeled Integer metadata");
        }
        is_version = true;
        return *this;
    }

    PropertyDescriptor& integer32() {
        if (data_type != DataType::I64 || is_id || is_version) {
            throw std::invalid_argument(
                "Integer metadata requires a non-identity signed integral property");
        }
        is_int32 = true;
        return *this;
    }

    PropertyDescriptor& context_root(std::string_view entity) {
        auto trimmed = entity;
        detail::trim(trimmed);
        if (trimmed.empty()) {
            throw std::invalid_argument("context root type must not be empty");
        }
        if (is_id || is_version) {
            throw std::invalid_argument("identity/version cannot be a context root");
        }
        context_root_entity.emplace(entity, name.get_allocator().resource());
        return *this;
    }

    PropertyDescriptor& column(std::string_view value) {
        column_name = value;
        return *this;
    }

    PropertyDescriptor& with_max_length(std::uint32_t value) {
        max_length = value;
        return *this;
    }

    PropertyDescriptor& with_numeric_precision(std::uint32_t value) {
        numeric_precision = value;
        return *this;
    }

    PropertyDescriptor& with_numeric_scale(std::uint32_t value) {
        numeric_scale = value;
        return *this;
    }
};

struct RelationDescriptor {
    using allocator_type = Allocator;
    String name, target_entity, local_key, foreign_key;
    bool many = false, attach = true, delete_missing = true;

    RelationDescriptor(std::allocator_arg_t,
                       Allocator a,
                       std::string_view name,
                       std::string_view target)
        : name(name, a.resource()), target_entity(target, a.resource()),
          local_key("id", a.resource()), foreign_key("id", a.resource()) {}

    RelationDescriptor(std::allocator_arg_t, Allocator a, const RelationDescriptor& other)
        : RelationDescriptor(std::allocator_arg, a, other.name, other.target_entity) {
        local_key = other.local_key;
        foreign_key = other.foreign_key;
        many = other.many;
        attach = other.attach;
        delete_missing = other.delete_missing;
    }

    RelationDescriptor(const RelationDescriptor&) = delete;
    RelationDescriptor(RelationDescriptor&&) noexcept = default;

    RelationDescriptor& operator=(RelationDescriptor&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }

    bool operator==(const RelationDescriptor&) const = default;

    RelationDescriptor& local(std::string_view key) {
        local_key = key;
        return *this;
    }

    RelationDescriptor& foreign(std::string_view key) {
        foreign_key = key;
        return *this;
    }

    RelationDescriptor& to_many() {
        many = true;
        return *this;
    }

    RelationDescriptor& attached() {
        attach = true;
        return *this;
    }

    RelationDescriptor& detached() {
        attach = false;
        return *this;
    }

    RelationDescriptor& remove_missing() {
        delete_missing = true;
        return *this;
    }

    RelationDescriptor& keep_missing() {
        delete_missing = false;
        return *this;
    }
};

struct InheritanceChild {
    using allocator_type = Allocator;
    String name, table_name, id_column;

    InheritanceChild(std::allocator_arg_t,
                     Allocator a,
                     std::string_view name,
                     std::string_view table,
                     std::string_view id_column)
        : name(name, a.resource()), table_name(table, a.resource()),
          id_column(id_column, a.resource()) {}

    InheritanceChild(std::allocator_arg_t, Allocator a, const InheritanceChild& other)
        : InheritanceChild(std::allocator_arg, a, other.name, other.table_name, other.id_column) {}

    InheritanceChild(const InheritanceChild&) = delete;
    InheritanceChild(InheritanceChild&&) noexcept = default;

    InheritanceChild& operator=(InheritanceChild&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }

    bool operator==(const InheritanceChild&) const = default;
};

struct EntityDescriptor;

struct EntityDescriptorData {
    using allocator_type = Allocator;
    String name;
    const EntitySymbols* symbols = nullptr;
    String table_name;
    std::optional<String> data_service;
    Vector<PropertyDescriptor> properties;
    Vector<RelationDescriptor> relations;
    Vector<String> audit_mask_fields;
    bool audit_mask_fields_declared = false;
    std::optional<std::size_t> audit_value_max_len;
    detail::MetadataParent<EntityDescriptor> joined_parent;
    Vector<InheritanceChild> inheritance_children;
    EntityDescriptorData(std::allocator_arg_t, Allocator, std::string_view);
    EntityDescriptorData(std::allocator_arg_t, Allocator, const EntityDescriptorData&);
    EntityDescriptorData(const EntityDescriptorData&) = delete;
    EntityDescriptorData(EntityDescriptorData&&) noexcept = default;
    ~EntityDescriptorData();

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }

    bool operator==(const EntityDescriptorData&) const;
};

namespace detail {
struct DescriptorCell;

class MetadataScope {
public:
    explicit MetadataScope(Memory);
    Memory get(std::source_location = std::source_location::current()) const;
    bool is_open() const noexcept;

private:
    Memory memory_;
    const ContextState* state_ = nullptr;
    std::uint64_t identity_ = 0;
};
}

struct EntityDescriptor {
public:
    using allocator_type = Allocator;
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::name> name{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::symbols> symbols{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::table_name> table_name{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::data_service> data_service{
        *this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::properties> properties{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::relations> relations{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::audit_mask_fields>
        audit_mask_fields{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::audit_mask_fields_declared>
        audit_mask_fields_declared{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::audit_value_max_len>
        audit_value_max_len{*this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::joined_parent> joined_parent{
        *this};
    detail::MetadataField<EntityDescriptor, &EntityDescriptorData::inheritance_children>
        inheritance_children{*this};

    EntityDescriptor(std::allocator_arg_t, Allocator, std::string_view);
    EntityDescriptor(std::allocator_arg_t, Allocator, const EntityDescriptor&);
    EntityDescriptor(std::allocator_arg_t, Allocator, EntityDescriptor&&);
    EntityDescriptor(const EntityDescriptor&) = delete;
    EntityDescriptor(EntityDescriptor&&) noexcept;
    ~EntityDescriptor();
    EntityDescriptor& operator=(const EntityDescriptor&) = delete;

    EntityDescriptor& operator=(EntityDescriptor&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    const EntityDescriptorData& read() const;
    EntityDescriptorData& edit();
    EntityDescriptor& freeze();

    Memory memory_resource() const {
        return scope_.get();
    }

    bool operator==(const EntityDescriptor&) const;
    EntityDescriptor& inherits(const EntityDescriptor&);
    EntityDescriptor& with_symbols(const EntitySymbols&);
    EntityDescriptor& inheritance_child(std::string_view, std::string_view, std::string_view);
    const EntityDescriptor& inheritance_root() const;
    EntityDescriptor storage_descriptor(Memory destination) const;
    EntityDescriptor& table(std::string_view);
    EntityDescriptor& service(std::string_view);
    PropertyDescriptor& property(std::string_view, DataType, std::string_view column = {});
    EntityDescriptor& property(const PropertyDescriptor&);
    RelationDescriptor& relation(std::string_view, std::string_view);
    EntityDescriptor& relation(const RelationDescriptor&);

    EntityDescriptor& mask_fields(std::initializer_list<std::string_view> names) {
        return mask_fields(std::span<const std::string_view>(names.begin(), names.size()));
    }

    template <std::ranges::input_range Names>
        requires std::convertible_to<std::ranges::range_reference_t<Names>, std::string_view>
    EntityDescriptor& mask_fields(Names&& names) {
        Vector<String> copy(memory_resource());
        if constexpr (std::ranges::sized_range<Names>) {
            copy.reserve(std::ranges::size(names));
        }
        for (auto&& name : names) {
            copy.emplace_back(std::string_view(name));
        }
        auto& data = writable(false);
        data.audit_mask_fields.swap(copy);
        data.audit_mask_fields_declared = true;
        return *this;
    }

    EntityDescriptor& audit_max_length(std::optional<std::size_t>);
    const PropertyDescriptor* find_property(std::string_view) const;
    const RelationDescriptor* find_relation(std::string_view) const;

    const PropertyDescriptor* property_by_name(std::string_view field) const {
        return find_property(field);
    }

    const RelationDescriptor* relation_by_name(std::string_view field) const {
        return find_relation(field);
    }

    const PropertyDescriptor* id_property() const;
    const PropertyDescriptor* version_property() const;

    auto writable_properties() const {
        return read().properties | std::views::filter([](const auto& property) {
                   return !property.is_id;
               });
    }

    const PropertyDescriptor& require_property(std::string_view) const;
    const RelationDescriptor& require_relation(std::string_view) const;
    const PropertyDescriptor& require_id_property() const;
    const PropertyDescriptor& require_version_property() const;

private:
    template <class, auto>
    friend class detail::MetadataField;
    detail::MetadataScope scope_;
    detail::DescriptorCell* cell_ = nullptr;
    EntityDescriptorData& writable(bool exposed);
    void release() noexcept;
};
}
