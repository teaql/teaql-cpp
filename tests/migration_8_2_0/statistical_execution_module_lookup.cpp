#include <array>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <span>
#include <stdexcept>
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

struct Schema final : SchemaProvider {
    const EntityDescriptor& descriptor;

    explicit Schema(const EntityDescriptor& descriptor) : descriptor(descriptor) {}

    const EntityDescriptor* get_entity(std::string_view name) const override {
        return name == descriptor.name ? &descriptor : nullptr;
    }
};

struct Transport final : SqlTransport<String> {
    struct Fetch {
        using allocator_type = Allocator;
        Memory memory;

        Fetch(std::allocator_arg_t, Allocator a) : memory(a.resource()) {}

        std::optional<Result<Rows, String>> poll(WakeSignal&) {
            Rows rows(memory);
            rows.emplace_back();
            rows.back().insert("__teaql_m0", Value(memory, 42));
            return Result<Rows, String>::ok(memory, std::move(rows));
        }

        void finish_and_wait() noexcept {}

        void cancel_and_wait() noexcept {}
    };

    DataServiceOperationResult<Rows, String>& fetch_all_compact_sql(Memory memory,
                                                                    const CompiledQuery&) override {
        return make_operation<Result<Rows, String>, Fetch>(memory);
    }

    DataServiceOperationResult<std::uint64_t, String>& execute_sql(Memory,
                                                                   const CompiledQuery&) override {
        throw std::logic_error("unused mutation SPI");
    }
};

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    Arena memory(4096, std::pmr::new_delete_resource());
    auto& descriptor = memory.make<EntityDescriptor>("Owner");
    descriptor.property("id", DataType::I64).id();
    descriptor.property("amount", DataType::I64);
    Schema schema(descriptor);
    Dialect dialect;
    Transport transport;
    auto& state = memory.make<SqlExecutorState>();
    auto& executor = memory.make<SqlDataServiceExecutor<String>>(dialect, transport, schema, state);
    SelectQuery query(std::allocator_arg, Allocator(&memory), "Owner");
    query.aggregate_expression(NamedExpr(std::allocator_arg,
                                         Allocator(&memory),
                                         "total",
                                         Expr::sum_expr(Expr::column(&memory, "amount"))));
    query.comment("Verify isolated SQL module execution")
        .purpose("Check statistical dispatch and logical result decoding");
    QueryRequest request(std::allocator_arg, Allocator(&memory), query, false, false);
    const auto& result = executor.query(&memory, std::move(request)).wait();
    if (!result || result.value().rows.size() != 1 || !result.value().rows[0].get("total") ||
        result.value().rows[0].get("total")->try_i64() != 42 ||
        result.value().rows[0].get("__teaql_m0")) {
        return 1;
    }
    return 0;
}
