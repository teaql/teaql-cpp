#include <cstdint>
#include <map>
#include <memory_resource>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import teaql_runtime;

using namespace teaql;
static_assert(std::is_same_v<InMemoryQueryError, runtime::InMemoryQueryError>);
static_assert(
    std::is_same_v<InMemoryQueryErrorKind, runtime::inmemory_engine::InMemoryQueryErrorKind>);

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.sum("amount", "total");
    Vector<CompactRow> rows(memory);
    Record record(memory);
    record.emplace("amount", Value(memory, std::int64_t(9007199254740993)));
    rows.emplace_back(record);
    auto result = InMemoryQueryEngine::execute(memory, query, std::move(rows));
    if (!result || result.value().rows.front().get("total")->try_i64() != 9007199254740993) {
        return 1;
    }
    record.insert_or_assign(String("amount", memory), Value(memory, "sensitive canary"));
    rows.emplace_back(record);
    auto failure =
        runtime::inmemory_engine::InMemoryQueryEngine::execute(memory, query, std::move(rows));
    if (failure || failure.error().kind != InMemoryQueryErrorKind::NonNumericValue ||
        failure.error().code() !=
            runtime::inmemory_query_error_code(InMemoryQueryErrorKind::NonNumericValue) ||
        failure.error().to_string(memory) != "MEMORY_SUM_NON_NUMERIC: SUM(amount) AS total") {
        return 2;
    }
    return 0;
}
