#pragma once
#include <teaql/core/query.hpp>

namespace teaql::detail {
// Process-local capabilities, never writable through request JSON.
struct QueryProvenanceAccess {
    static bool has_provenance(const SelectQuery&);
    static void mark_navigation_origin(SelectQuery&, std::string_view relation);
    static std::optional<std::string_view> navigation_origin(const SelectQuery&);
};
}
