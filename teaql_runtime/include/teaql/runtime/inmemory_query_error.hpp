#pragma once
#include <teaql/core/query.hpp>

namespace teaql {
enum class InMemoryQueryErrorKind {
    NonNumericValue,
    MixedFloatingAndExact,
    NonFiniteValue,
    NumericOverflow,
    DecimalPrecisionLoss
};

std::string_view inmemory_query_error_code(InMemoryQueryErrorKind) noexcept;

struct InMemoryQueryError {
    using allocator_type = Allocator;
    String field;
    String alias;
    InMemoryQueryErrorKind kind;

    InMemoryQueryError(std::allocator_arg_t,
                       Allocator a,
                       std::string_view field,
                       std::string_view alias,
                       InMemoryQueryErrorKind kind)
        : field(field, a.resource()), alias(alias, a.resource()), kind(kind) {}

    InMemoryQueryError(std::allocator_arg_t, Allocator a, const InMemoryQueryError& other)
        : InMemoryQueryError(std::allocator_arg, a, other.field, other.alias, other.kind) {}

    InMemoryQueryError(std::allocator_arg_t, Allocator a, InMemoryQueryError&& other)
        : InMemoryQueryError(detail::move_to(a.resource(), std::move(other))) {}

    InMemoryQueryError(const InMemoryQueryError&) = delete;
    InMemoryQueryError(InMemoryQueryError&&) noexcept = default;

    InMemoryQueryError& operator=(InMemoryQueryError&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const noexcept {
        return field.get_allocator().resource();
    }

    std::string_view code() const noexcept {
        return inmemory_query_error_code(kind);
    }

    String to_string(Memory) const;
    bool operator==(const InMemoryQueryError&) const = default;
};
}
