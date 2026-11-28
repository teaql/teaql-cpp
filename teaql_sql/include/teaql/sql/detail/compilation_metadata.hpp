#pragma once
#include <teaql/core/meta.hpp>

namespace teaql::detail {
// One synchronous compilation owns its metadata snapshot. Copies name their
// destination; no shared ownership or ambient registry extends a Context.
struct CompilationMetadata {
    using allocator_type = Allocator;
    Vector<EntityDescriptor> descriptors;

    CompilationMetadata(std::allocator_arg_t, Allocator a) : descriptors(a.resource()) {}

    CompilationMetadata(std::allocator_arg_t, Allocator a, const CompilationMetadata& other)
        : CompilationMetadata(std::allocator_arg, a) {
        for (const auto& descriptor : other.descriptors) {
            descriptors.emplace_back(descriptor);
        }
    }

    CompilationMetadata(std::allocator_arg_t, Allocator a, CompilationMetadata&& other)
        : CompilationMetadata(move_to(a.resource(), std::move(other))) {}

    CompilationMetadata(CompilationMetadata&&) noexcept = default;

    CompilationMetadata& operator=(CompilationMetadata&& other) {
        return assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return descriptors.get_allocator().resource();
    }

    const EntityDescriptor* find(std::string_view name) const {
        // Collecting duplicate names has the same last-value semantics as the
        // source map; population metadata itself remains immutable to SQL.
        for (auto iterator = descriptors.rbegin(); iterator != descriptors.rend(); ++iterator) {
            if (iterator->name == name) {
                return &*iterator;
            }
        }
        return nullptr;
    }
};
}
