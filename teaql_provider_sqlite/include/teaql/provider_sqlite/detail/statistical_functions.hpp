#pragma once

struct sqlite3;

namespace teaql::detail {
// Called while the owning provider holds the connection lease. Partial failure
// is retryable; the connection records success only after every registration.
int register_sqlite_statistical_functions(sqlite3&) noexcept;
}
