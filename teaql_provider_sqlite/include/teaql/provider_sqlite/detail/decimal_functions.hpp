#pragma once

struct sqlite3;

namespace teaql::detail {
// Connection-lease protected, retryable registration. Aggregate scratch buffers
// use SQLite's allocator and are reclaimed before statement/Context destruction.
int register_sqlite_decimal_functions(sqlite3&) noexcept;
}
