#include "../../tests/support/sqlite_decimal_integration_8_2_0_fixture.hpp"
#include <teaql/runtime/event.hpp>
#include <iostream>

using namespace decimal_integration;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class Spy final : public SqlDialect {
public:
    using allocator_type = Allocator;
    mutable Vector<Expr::Kind> calls;
    std::optional<Expr::Kind> reject;

    Spy(std::allocator_arg_t, Allocator allocator) : calls(allocator.resource()) {}

    DatabaseKind kind() const override {
        return DatabaseKind::Sqlite;
    }

    String quote_ident(Memory memory, std::string_view name) const override {
        return quote_identifier_if_needed(memory, name, '"');
    }

    String placeholder(Memory memory, std::size_t) const override {
        return String("?", memory);
    }

    String comparison_operand_sql(Memory memory,
                                  const EntityDescriptor& entity,
                                  const Expr& operand,
                                  std::span<const Expr* const> peers,
                                  String sql) const override {
        calls.push_back(operand.kind);
        if (reject && operand.kind == *reject) {
            throw SqlCompileError(std::allocator_arg,
                                  Allocator(memory),
                                  SqlCompileError::Code::InvalidFunctionArguments,
                                  "controlled comparison rejection");
        }
        return SqlDialect::comparison_operand_sql(memory, entity, operand, peers, std::move(sql));
    }
};

void comparison_spi() {
    GlobalContext global;
    auto options = Json::parse(global.memory_resource(), "{}");
    Fixture fixture(global, *options);
    String retained(global.memory_resource());
    {
        auto& dialect = fixture.user_context->make<Spy>();
        auto expr = Expr::eq(fixture.memory, "amount", *Decimal::parse("3.50"));
        SqlBindings params(fixture.memory);
        const auto sql = dialect.compile_expr(fixture.memory, fixture.entity, expr, params);
        check(sql == "(amount = ?)" && dialect.calls.size() == 2 && params.size() == 1,
              "The default comparison SPI preserves generic SQL and operand dispatch");
        dialect.reject = Expr::Kind::Column;
        params = SqlBindings(fixture.memory);
        try {
            (void)dialect.compile_expr(fixture.memory, fixture.entity, expr, params);
            throw std::runtime_error("The controlled left rejection was not observed");
        } catch (const SqlCompileError&) {
            check(params.size() == 0, "Left comparison rejection precedes right binding");
        }
        dialect.reject = Expr::Kind::Value;
        try {
            (void)dialect.compile_expr(fixture.memory, fixture.entity, expr, params);
            throw std::runtime_error("The controlled right rejection was not observed");
        } catch (const SqlCompileError&) {
            check(params.size() == 1,
                  "Right comparison rejection preserves its already bound parameter");
        }
        params.push(Value(fixture.memory, 1));
        check(params.log_context(fixture.memory, DatabaseKind::Sqlite).parameter_policies.back() ==
                  SqlParameterLogPolicy::Unknown,
              "A rejected comparison restores the previous binding provenance scope");
        String source(1000, 'x', fixture.memory);
        retained = dialect.SqlDialect::comparison_operand_sql(
            global.memory_resource(), fixture.entity, expr, {}, std::move(source));
        check(retained.get_allocator().resource() == global.memory_resource(),
              "The default SPI deep-copies a foreign allocation into its explicit destination");
    }
    fixture.user_context->close();
    check(retained.size() == 1000 && retained.back() == 'x',
          "A destination-owned SQL copy survives source Context close");
}

struct Sink final : RawAuditEventSink {
    using allocator_type = Allocator;
    sqlite3* connection;
    mutable Vector<RawAuditEvent> events;
    mutable bool before_commit = true;

    Sink(std::allocator_arg_t, Allocator allocator, sqlite3* connection)
        : connection(connection), events(allocator.resource()) {}

    Result<std::monostate, RuntimeError>
    on_event(Memory memory, const UserContext&, const RawAuditEvent& event) const override {
        before_commit &= sqlite3_get_autocommit(connection) == 0;
        events.emplace_back(event);
        return Result<std::monostate, RuntimeError>::ok(memory, {});
    }
};

void schema_rollback() {
    GlobalContext global;
    auto options = Json::parse(global.memory_resource(), "{}");
    Fixture fixture(global, *options);
    fixture.execute(
        "CREATE TABLE amounts(id INTEGER PRIMARY KEY NOT NULL, amount DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL, other INTEGER)");
    auto& sink = global.make<Sink>(fixture.connection.native_handle());
    fixture.user_context->set_event_sink(global, sink);
    const auto& result = fixture.user_context->ensure_schema().wait();
    check(!result && result.error().to_string(fixture.memory).find("required Decimal validation") !=
                         String::npos,
          "An existing Decimal column must have its own canonical CHECK");
    auto columns = fixture.provider.table_columns(fixture.memory, "amounts");
    check(columns && columns.value().size() == 3 &&
              sqlite3_get_autocommit(fixture.connection.native_handle()) != 0,
          "Failed storage validation rolls back newly added columns and the schema transaction");
    check(
        sink.events.size() == 4 && sink.before_commit,
        "Source field-added events precede validation/commit and survive external delivery after rollback");
}

void lifetime() {
    const auto before = sqlite3_memory_used();
    {
        GlobalContext global;
        auto options = Json::parse(global.memory_resource(), R"({"column":"Legacy Amount"})");
        Fixture fixture(global, *options);
        check(bool(fixture.user_context->ensure_schema().wait()),
              "Create exact quoted-column storage through Context");
        {
            InsertCommand insert(std::allocator_arg, Allocator(fixture.memory), "Amount");
            insert.value("id", 1).value("amount", *Decimal::parse("-123456789012.3456789"));
            check(bool(fixture.provider.execute(
                      fixture.memory,
                      fixture.dialect.compile_insert(fixture.memory, fixture.entity, insert))),
                  "Bind an exact signed Decimal as TEXT");
            auto& query = fixture.user_context->make<SelectQuery>("Amount");
            query.project("id")
                .project("amount")
                .order_asc("amount")
                .comment("Read exact stored values")
                .purpose("Verify typed stream ownership");
            QueryRequest request(
                std::allocator_arg, Allocator(fixture.memory), query, false, false);
            auto& stream = fixture.service->query_stream(fixture.memory, std::move(request), 1);
            const auto* first = stream.wait_next();
            check(first && *first &&
                      first->value().rows[0].get("amount")->try_decimal() ==
                          Decimal::parse("-123456789012.3456789"),
                  "Declared DECIMAL_TEXT hydrates as an exact typed Decimal");
        }
        fixture.user_context->close();
        check(global.live_user_bytes() == 0,
              "Closing Context cancels the typed stream and reclaims compiler/decoder state");
    }
    check(sqlite3_memory_used() == before,
          "Schema inspection and typed stream cleanup return all native resources");
}

void decoding() {
    GlobalContext global;
    auto& logger = Fixture::make_logger(global, "off");
    auto owned_user_context = global.make_user_context(logger);
    auto& user_context = *owned_user_context;
    const auto memory = user_context.memory_resource();
    auto& entity = user_context.make<EntityDescriptor>("Amount");
    entity.property("amount", DataType::Decimal);
    auto& query = user_context.make<SelectQuery>("Amount");
    query.sum("amount", "total");
    const auto normalize = [&](CompactRow row) {
        Vector<CompactRow> rows(memory);
        rows.push_back(std::move(row));
        auto error = detail::normalize_exact_decimal_aggregates(memory, entity, query, rows);
        return std::pair(std::move(rows), std::move(error));
    };
    for (const auto& value : std::array{Value(memory, "-3.50"),
                                        Value(memory, INT64_MIN),
                                        Value(memory, UINT64_MAX),
                                        Value(memory, nullptr),
                                        Value(memory, TypedNull{DataType::Decimal}),
                                        Value(memory, *Decimal::parse("3.500"))}) {
        CompactRow row(std::allocator_arg, Allocator(memory));
        row.insert("total", value);
        auto [rows, error] = normalize(std::move(row));
        check(!error, "Exact aggregate storage classes must decode without loss");
        const auto* decoded = rows.front().get("total");
        check(value.is_null() ? *decoded == value
                              : std::holds_alternative<Decimal>(decoded->data) &&
                                    decoded->try_decimal() == value.try_decimal(),
              "NULL and exact values retain the source's typed aggregate boundary");
    }
    for (const auto& value :
         std::array{Value(memory, "invalid"), Value(memory, 3.5), Value(memory, true)}) {
        CompactRow row(std::allocator_arg, Allocator(memory));
        row.insert("total", value);
        auto [rows, error] = normalize(std::move(row));
        const auto expected = value.try_text() ? "exact Decimal aggregate value is invalid"
                                               : "exact Decimal aggregate returned an inexact type";
        check(error && *error == expected && error->get_allocator().resource() == memory,
              "Malformed and inexact provider values are rejected with Context-owned errors");
    }
    auto [rows, error] = normalize(CompactRow(std::allocator_arg, Allocator(memory)));
    check(error && *error == "exact Decimal aggregate alias is missing",
          "A provider cannot silently omit a declared Decimal aggregate");
    Vector<CompactRow> empty(memory);
    check(!detail::normalize_exact_decimal_aggregates(memory, entity, query, empty),
          "An empty result population has no missing-alias error");
    auto& ordinary = user_context.make<SelectQuery>("Amount");
    ordinary.count("total");
    rows.front().insert("total", Value(memory, 3.5));
    check(!detail::normalize_exact_decimal_aggregates(memory, entity, ordinary, rows) &&
              std::holds_alternative<double>(rows.front().get("total")->data),
          "An unrelated projection is not reinterpreted from its alias");
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "Select an exact Decimal integration contract");
        const std::string_view name(argv[1]);
        if (name == "comparison_spi") {
            comparison_spi();
        } else if (name == "schema_rollback") {
            schema_rollback();
        } else if (name == "lifetime") {
            lifetime();
        } else if (name == "decoding") {
            decoding();
        } else {
            throw std::invalid_argument("Unknown integration contract");
        }
        std::cout << name << " passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
