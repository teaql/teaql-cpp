#pragma once
#include <teaql/runtime/entity_json.hpp>
#include <set>

namespace teaql::entity_json::detail {
using NameIndex = std::pmr::map<String, std::size_t, std::less<>>;

struct Schema {
    using allocator_type = Allocator;
    String ksml_type;
    Vector<Field> fields;
    std::array<NameIndex, 3> names;
    std::pmr::set<String, std::less<>> keys;

    Schema(std::allocator_arg_t, Allocator a)
        : ksml_type(a.resource()), fields(a.resource()),
          names{NameIndex(a.resource()), NameIndex(a.resource()), NameIndex(a.resource())},
          keys(a.resource()) {}

    Schema(std::allocator_arg_t, Allocator a, const Schema& value)
        : ksml_type(value.ksml_type, a.resource()), fields(value.fields, a.resource()),
          names{NameIndex(value.names[0], a.resource()),
                NameIndex(value.names[1], a.resource()),
                NameIndex(value.names[2], a.resource())},
          keys(value.keys, a.resource()) {}

    Schema(std::allocator_arg_t, Allocator a, Schema&& value)
        : Schema(teaql::detail::move_to(a.resource(), std::move(value))) {}

    Schema(const Schema&) = delete;
    Schema(Schema&&) noexcept = default;

    Memory memory_resource() const {
        return fields.get_allocator().resource();
    }
};

struct ModelSchemas {
    using allocator_type = Allocator;
    std::pmr::map<String, Schema, std::less<>> values;

    ModelSchemas(std::allocator_arg_t, Allocator a) : values(a.resource()) {}

    ModelSchemas(std::allocator_arg_t, Allocator a, const ModelSchemas& value)
        : values(value.values, a.resource()) {}

    ModelSchemas(std::allocator_arg_t, Allocator a, ModelSchemas&& value)
        : ModelSchemas(teaql::detail::move_to(a.resource(), std::move(value))) {}

    ModelSchemas(const ModelSchemas&) = delete;
    ModelSchemas(ModelSchemas&&) noexcept = default;

    Memory memory_resource() const {
        return values.get_allocator().resource();
    }
};

struct ModelAccess {
    static const ModelSchemas& schemas(const Model& model) {
        return model.schemas_.get();
    }

    static Limits limits(const Model& model) {
        (void)model.schemas_.get();
        return model.limits_;
    }
};

String pointer(Memory, std::string_view path, std::string_view key);
bool reserved(std::string_view);
std::size_t profile_index(JsonFieldNamingProfile);
[[noreturn]] void fail(Memory,
                       std::string_view code,
                       const ObjectLocation&,
                       std::string_view path,
                       std::optional<std::string_view> expected = {});
const Schema& schema(const Model&,
                     std::string_view name,
                     Memory destination,
                     const ObjectLocation&,
                     std::string_view path);
}
