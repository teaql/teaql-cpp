#pragma once
#include <teaql/sql/detail/inheritance.hpp>
#include <teaql/data_service/types.hpp>

namespace teaql::detail {
struct InheritedMutationPart {
    using allocator_type = Allocator;
    EntityDescriptor storage;
    MutationRequest request;

    InheritedMutationPart(std::allocator_arg_t,
                          Allocator a,
                          EntityDescriptor&& storage,
                          MutationRequest&& request)
        : storage(std::allocator_arg, a, std::move(storage)),
          request(std::allocator_arg, a, std::move(request)) {}

    InheritedMutationPart(std::allocator_arg_t, Allocator a, InheritedMutationPart&& other)
        : InheritedMutationPart(
              std::allocator_arg, a, std::move(other.storage), std::move(other.request)) {}

    InheritedMutationPart(const InheritedMutationPart&) = delete;
    InheritedMutationPart(InheritedMutationPart&&) noexcept = default;
};

std::optional<std::int64_t> inherited_mutation_version(const MutationRequest&);
Vector<InheritedMutationPart>
plan_inherited_mutation(Memory,
                        const EntityDescriptor& logical,
                        std::span<const EntityDescriptor* const> hierarchy,
                        const MutationRequest&);
Expr inherited_write_guard(Memory,
                           const EntityDescriptor& logical,
                           const EntityDescriptor& root,
                           const Expr& guard,
                           std::int64_t expected_version);
}
