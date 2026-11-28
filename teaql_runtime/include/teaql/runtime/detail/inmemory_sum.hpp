#pragma once
#include <teaql/core/result.hpp>
#include <teaql/runtime/inmemory_query_error.hpp>

namespace teaql::detail {
Result<Value, InMemoryQueryError> exact_memory_sum(Memory,
                                                   const Aggregate&,
                                                   std::span<const CompactRow>,
                                                   std::span<const std::size_t>);
}
