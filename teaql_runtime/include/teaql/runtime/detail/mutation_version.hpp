#pragma once
#include <teaql/core/mutation_version.hpp>
#include <teaql/runtime/error.hpp>
#include <teaql/runtime/behavior.hpp>
#include <teaql/runtime/graph.hpp>

namespace teaql {
class UserContext;
}

namespace teaql::detail::mutation_version {
RuntimeError error(Memory, std::string_view, const MutationVersionError&);
Result<std::optional<std::int64_t>, RuntimeError>
    updated(Memory, std::string_view, std::optional<std::int64_t>);
Result<std::optional<std::int64_t>, RuntimeError>
    deleted(Memory, std::string_view, std::optional<std::int64_t>);
Result<std::int64_t, RuntimeError> recovered(Memory, std::string_view, std::int64_t);
RuntimeHookResult graph_input(const UserContext&, const GraphNode&);
}
