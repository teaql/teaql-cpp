#pragma once
#include <teaql/runtime/entity_save.hpp>
#include <array>

namespace runtime_subtype_fixture {
using namespace teaql;

inline auto identities() {
    return std::array{&RuntimeSubtypeIdentity::literal<"School", "School">(),
                      &RuntimeSubtypeIdentity::literal<"School", "Academy">(),
                      &RuntimeSubtypeIdentity::literal<"School", "College">()};
}

template <bool Runtime>
struct View : EntityDefaults<View<Runtime>> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = "School";
    CompactRow row;
    std::optional<EntityRuntimeState> runtime;

    View(std::allocator_arg_t, Allocator a, CompactRow input)
        : row(std::allocator_arg, a, std::move(input)) {
        if constexpr (Runtime) {
            runtime.emplace(std::allocator_arg, a);
        }
    }

    View(std::allocator_arg_t, Allocator a, const View& other)
        : row(std::allocator_arg, a, other.row),
          runtime(detail::clone_in(a.resource(), other.runtime)) {}

    View(std::allocator_arg_t, Allocator a, View&& other)
        : View(detail::move_to(a.resource(), std::move(other))) {}

    View(const View&) = delete;
    View(View&&) noexcept = default;

    Memory memory_resource() const {
        return row.memory_resource();
    }

    static EntityDescriptor entity_descriptor(Memory resource) {
        EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), ENTITY_NAME);
        descriptor.property("id", DataType::U64).id();
        descriptor.property("version", DataType::I64).version();
        descriptor.property("name", DataType::Text);
        descriptor.property("root", DataType::Text);
        descriptor.inheritance_child("Academy", "Legacy Academy", "Legacy ID");
        descriptor.inheritance_child("College", "college_data", "id");
        return descriptor;
    }

    static Result<View, EntityError> from_compact_row(Memory resource, CompactRow input) {
        using Output = Result<View, EntityError>;
        const auto known = identities();
        auto identity = decode_runtime_subtype(resource, input, ENTITY_NAME, known);
        if (!identity) {
            return Output::err(resource, std::move(identity).error());
        }
        View result(std::allocator_arg, Allocator(resource), std::move(input));
        if constexpr (Runtime) {
            if (identity.value()) {
                result.runtime->set_loaded_runtime_type(*identity.value());
            }
            auto values = result.row.into_map(resource);
            values.erase(String("_type_", resource));
            result.row = CompactRow(std::allocator_arg, Allocator(resource), std::move(values));
        }
        return Output::ok(resource, std::move(result));
    }

    const Value* dynamic_property(std::string_view name) const {
        if constexpr (Runtime) {
            return nullptr;
        }
        return name == "_type_" ? row.get(name) : nullptr;
    }

    std::string_view runtime_type() const {
        if constexpr (Runtime) {
            return runtime->loaded_runtime_type(ENTITY_NAME).value_or(ENTITY_NAME);
        }
        return EntityDefaults<View>::runtime_type();
    }

    std::string_view runtimeType() const {
        return runtime_type();
    }

    void on_loaded(AnyRef context) {
        if constexpr (Runtime) {
            if (const auto* root = context.get<EntityRuntimeState>()) {
                *runtime = runtime->with_shared_graph(*root);
            }
        }
    }

    bool is_field_loaded(std::string_view name) const {
        return row.contains_key(name);
    }

    MutationValues into_values() && {
        MutationValues result(memory_resource());
        result.fields = row.into_map(memory_resource());
        result.fields.erase(String("_type_", memory_resource()));
        return result;
    }

    Record into_json_values() && {
        auto values = row.into_map(memory_resource());
        if constexpr (Runtime) {
            if (const auto name = runtime->loaded_runtime_type(ENTITY_NAME)) {
                values.insert_or_assign(String("_type_", memory_resource()),
                                        Value(memory_resource(), *name));
            }
        }
        return values;
    }
};

using PlainView = View<false>;
using RuntimeView = View<true>;
static_assert(Entity<PlainView> && Entity<RuntimeView>);
static_assert(!std::is_copy_constructible_v<RuntimeSubtypeIdentity>);
static_assert(!std::is_default_constructible_v<RuntimeSubtypeIdentity>);

inline CompactRow row(Memory resource, const Value* subtype = nullptr) {
    Record values(resource);
    values.emplace("id", Value(resource, std::uint64_t(1)));
    values.emplace("version", Value(resource, std::int64_t(1)));
    values.emplace("name", Value(resource, "Parent view"));
    values.emplace("root", Value(resource, "A normal modeled field, not runtime state"));
    if (subtype) {
        values.emplace("_type_", Value(resource, *subtype));
    }
    return CompactRow(std::allocator_arg, Allocator(resource), std::move(values));
}
}
