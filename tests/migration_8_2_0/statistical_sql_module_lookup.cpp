#include <array>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import teaql_sql;

using namespace teaql;

class Dialect final : public SqlDialect {
public:
    DatabaseKind kind() const override {
        return DatabaseKind::Sqlite;
    }

    String quote_ident(Memory memory, std::string_view name) const override {
        return quote_identifier_if_needed(memory, name, '"');
    }

    String placeholder(Memory memory, std::size_t) const override {
        return String("?", memory);
    }
};

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    Arena memory(4096, std::pmr::new_delete_resource());
    EntityDescriptor descriptor(std::allocator_arg, Allocator(&memory), "Owner");
    descriptor.property("id", DataType::I64).id();
    descriptor.property("amount", DataType::I64);
    SelectQuery query(std::allocator_arg, Allocator(&memory), "Owner");
    query.sum("amount", "total");
    auto plan = StatisticalPlan::build(&memory, query, [&](std::string_view) {
        return &descriptor;
    });
    if (!plan) {
        return 1;
    }
    Dialect dialect;
    auto compiled = sql::statistical::compile_statistical_plan(&memory, dialect, plan.value());
    if (compiled.sql.find("__teaql_grain0") == String::npos) {
        return 2;
    }
    Vector<CompactRow> input(&memory);
    input.emplace_back();
    input.back().insert("__teaql_m0", Value(&memory, std::int64_t(42)));
    auto rows = sql::decode_statistical_rows(&memory, plan.value(), std::move(input));
    if (!rows || rows.value().size() != 1 || rows.value()[0].get("total")->try_i64() != 42) {
        return 3;
    }
    return 0;
}
