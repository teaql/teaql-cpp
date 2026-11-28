#include <teaql/runtime/context.hpp>
#include <teaql/runtime/inmemory_engine.hpp>
#include <teaql/provider_sqlite/dialect.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <sqlite3.h>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

Decimal decimal(std::string_view text) {
    auto parsed = Decimal::parse(text);
    check(parsed.has_value(), "valid exact test Decimal");
    return *parsed;
}

CompactRow row(Memory memory, const Value& value, std::int64_t group = 0) {
    Record record(memory);
    record.emplace("amount", value);
    record.emplace("group", Value(memory, group));
    return CompactRow(std::allocator_arg, Allocator(memory), record);
}

Vector<CompactRow> rows(Memory memory, std::initializer_list<Value> values) {
    Vector<CompactRow> result(memory);
    for (const auto& value : values) {
        result.emplace_back(row(memory, value));
    }
    return result;
}

auto sum(Memory memory, Vector<CompactRow> rows) {
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.sum("amount", "total");
    return InMemoryQueryEngine::execute(memory, query, std::move(rows));
}

const Value& total(const Result<QueryResult, InMemoryQueryError>& response) {
    check(response.is_ok() && response.value().rows.size() == 1,
          "a valid scalar aggregate returns exactly one row");
    auto* value = response.value().rows.front().get("total");
    check(value != nullptr, "aggregate alias is retained");
    return *value;
}

void error_is(const Result<QueryResult, InMemoryQueryError>& response,
              InMemoryQueryErrorKind expected) {
    check(response.is_err() && response.error().kind == expected &&
              response.error().field == "amount" && response.error().alias == "total",
          "SUM failure retains its kind and field/alias identities");
}

void exact_integers(Memory memory) {
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    auto large =
        sum(memory,
            rows(memory,
                 {Value(memory, std::int64_t(9007199254740992)), Value(memory, std::int64_t(1))}));
    check(total(large) == Value(memory, std::int64_t(9007199254740993)),
          "integer SUM never rounds through double");
    std::array<std::int64_t, 3> inputs{minimum, 1, maximum};
    do {
        auto result = sum(
            memory,
            rows(memory,
                 {Value(memory, inputs[0]), Value(memory, inputs[1]), Value(memory, inputs[2])}));
        check(total(result) == Value(memory, std::int64_t(0)),
              "signed cancellation remains exact in every encounter order");
    } while (std::next_permutation(inputs.begin(), inputs.end()));
    auto unsigned_result = sum(memory,
                               rows(memory,
                                    {Value(memory, std::numeric_limits<std::uint64_t>::max() - 1),
                                     Value(memory, std::uint64_t(1))}));
    check(total(unsigned_result) == Value(memory, std::numeric_limits<std::uint64_t>::max()),
          "unsigned SUM preserves all 64 bits and its unsigned domain");
    auto promoted = sum(
        memory,
        rows(memory,
             {Value(memory, minimum), Value(memory, std::numeric_limits<std::uint64_t>::max())}));
    check(total(promoted) == Value(memory, Decimal::from_i64(maximum)),
          "mixed signed/unsigned SUM explicitly promotes to Decimal");
    error_is(sum(memory, rows(memory, {Value(memory, maximum), Value(memory, std::int64_t(1))})),
             InMemoryQueryErrorKind::NumericOverflow);
    error_is(sum(memory, rows(memory, {Value(memory, minimum), Value(memory, std::int64_t(-1))})),
             InMemoryQueryErrorKind::NumericOverflow);
    error_is(sum(memory,
                 rows(memory,
                      {Value(memory, std::numeric_limits<std::uint64_t>::max()),
                       Value(memory, std::uint64_t(1))})),
             InMemoryQueryErrorKind::NumericOverflow);
}

void exact_decimals(Memory memory) {
    auto result = sum(memory,
                      rows(memory,
                           {Value(memory, Decimal::MAX),
                            Value(memory, decimal("0.1")),
                            Value(memory, Decimal::MIN)}));
    check(total(result) == Value(memory, decimal("0.1")) &&
              std::get<Decimal>(total(result).data).scale() == 1,
          "Decimal intermediate expansion and cancellation do not round");
    result =
        sum(memory, rows(memory, {Value(memory, Decimal::MAX), Value(memory, decimal("0.0"))}));
    check(total(result) == Value(memory, Decimal::MAX) &&
              std::get<Decimal>(total(result).data).scale() == 0,
          "only exact trailing-zero scale reduction admits an expanded coefficient");
    result =
        sum(memory, rows(memory, {Value(memory, decimal("1.20")), Value(memory, decimal("2.3"))}));
    check(std::get<Decimal>(total(result).data).to_string(memory) == "3.50",
          "a representable Decimal result retains its source scale");
    error_is(
        sum(memory, rows(memory, {Value(memory, Decimal::MAX), Value(memory, decimal("-0.1"))})),
        InMemoryQueryErrorKind::DecimalPrecisionLoss);
    error_is(sum(memory, rows(memory, {Value(memory, Decimal::MAX), Value(memory, Decimal::ONE)})),
             InMemoryQueryErrorKind::NumericOverflow);
    auto extended = decimal("0.1");
    extended.rescale(255);
    check(extended.scale() > Decimal::MAX_SCALE, "fixture reaches the explicit extended-scale API");
    error_is(sum(memory, rows(memory, {Value(memory, extended)})),
             InMemoryQueryErrorKind::DecimalPrecisionLoss);
}

void errors(Memory memory) {
    using Kind = InMemoryQueryErrorKind;
    error_is(sum(memory, rows(memory, {Value(memory, "secret operand canary")})),
             Kind::NonNumericValue);
    error_is(sum(memory, rows(memory, {Value(memory, TypedNull{DataType::Decimal})})),
             Kind::NonNumericValue);
    error_is(sum(memory, rows(memory, {Value(memory, true)})), Kind::NonNumericValue);
    error_is(sum(memory, rows(memory, {Value(memory, std::int64_t(1)), Value(memory, 2.0)})),
             Kind::MixedFloatingAndExact);
    error_is(sum(memory, rows(memory, {Value(memory, 2.0), Value(memory, Decimal::ONE)})),
             Kind::MixedFloatingAndExact);
    error_is(sum(memory,
                 rows(memory,
                      {Value(memory, std::int64_t(1)),
                       Value(memory, std::numeric_limits<double>::infinity())})),
             Kind::NonFiniteValue);
    error_is(sum(memory, rows(memory, {Value(memory, 2.0), Value(memory, "not a number")})),
             Kind::NonNumericValue);
    error_is(sum(memory, rows(memory, {Value(memory, std::numeric_limits<double>::quiet_NaN())})),
             Kind::NonFiniteValue);
    auto failure = sum(memory, rows(memory, {Value(memory, "secret operand canary")}));
    check(failure.error().to_string(memory) == "MEMORY_SUM_NON_NUMERIC: SUM(amount) AS total",
          "the public error display never includes the offending row or operand");
    auto maximum = std::numeric_limits<double>::max();
    error_is(sum(memory,
                 rows(memory,
                      {Value(memory, maximum), Value(memory, maximum), Value(memory, -maximum)})),
             Kind::NumericOverflow);
    auto floating = sum(memory, rows(memory, {Value(memory, 1.25), Value(memory, 2.5)}));
    check(total(floating) == Value(memory, 3.75), "floating input retains a floating result");
    check(total(sum(memory, Vector<CompactRow>(memory))).is_null() &&
              total(sum(memory, rows(memory, {Value(memory)}))).is_null(),
          "empty and entirely NULL populations produce one actual NULL");
}

void pipeline(Memory memory) {
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.filter(Expr::gte(memory, "amount", std::int64_t(10)))
        .group_by("group")
        .sum("amount", "total")
        .having(Expr::gte(memory, "total", std::int64_t(20)))
        .order_desc("total")
        .page(1, 1)
        .project("not_an_aggregate_alias");
    Vector<CompactRow> input(memory);
    input.emplace_back(row(memory, Value(memory, std::int64_t(10)), 1));
    input.emplace_back(row(memory, Value(memory, std::int64_t(20)), 2));
    input.emplace_back(row(memory, Value(memory, std::int64_t(30)), 3));
    input.emplace_back(row(memory, Value(memory, std::int64_t(2)), 3));
    auto result = InMemoryQueryEngine::execute(memory, query, std::move(input));
    check(total(result) == Value(memory, std::int64_t(20)) &&
              result.value().rows.front().get("group")->try_i64() == 2 &&
              result.value().metadata.result_count == 1,
          "filter, grouping, HAVING, alias sorting and pagination run in source order");
    check(result.value().metadata.backend == "memory" &&
              result.value().metadata.started_at <= result.value().metadata.ended_at,
          "aggregate metadata describes the final output");
}

void exact_comparisons(Memory memory) {
    auto high = Value(memory, decimal("9007199254740993"));
    auto low = Value(memory, std::int64_t(9007199254740992));
    auto data = row(memory, high);
    check(
        ExprEvaluator::eval(Expr::gt(memory, "amount", low), data) &&
            !ExprEvaluator::eval(Expr::eq(memory, "amount", std::int64_t(9007199254740993)), data),
        "exact ordering does not merge distinct Value identities");
    Vector<CompactRow> input(memory);
    input.emplace_back(row(memory, high, 1));
    input.emplace_back(row(memory, low, 2));
    input.emplace_back(row(memory, Value(memory, std::uint64_t(9007199254740994)), 3));
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.order_asc("amount");
    auto result = InMemoryQueryEngine::execute(memory, query, std::move(input));
    check(result && result.value().rows[0].get("group")->try_i64() == 2 &&
              result.value().rows[1].get("group")->try_i64() == 1 &&
              result.value().rows[2].get("group")->try_i64() == 3,
          "mixed Decimal and 64-bit integer order stays exact above 2^53");
    query.group_by("group").sum("amount", "total").having(Expr::gt(memory, "total", low));
    auto filtered = InMemoryQueryEngine::execute(
        memory, query, rows(memory, {Value(memory, high), Value(memory, low)}));
    check(total(filtered) == Value(memory, decimal("18014398509481985")),
          "Decimal aggregate HAVING uses exact comparison");
}

void distinct(Memory memory) {
    auto input = rows(memory,
                      {Value(memory, std::int64_t(1)),
                       Value(memory, std::uint64_t(1)),
                       Value(memory, decimal("1.00")),
                       Value(memory, decimal("1.0")),
                       Value(memory, std::int64_t(9007199254740992)),
                       Value(memory, std::int64_t(9007199254740993)),
                       Value(memory, 0.0),
                       Value(memory, -0.0),
                       Value(memory, 1.0),
                       Value(memory),
                       Value(memory, TypedNull{DataType::Decimal})});
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.count_distinct("amount", "total");
    auto result = InMemoryQueryEngine::execute(memory, query, std::move(input));
    check(total(result) == Value(memory, std::int64_t(5)),
          "COUNT DISTINCT normalizes exact numbers, excludes both NULLs and unifies floating zero");
    check(total(InMemoryQueryEngine::execute(memory, query, Vector<CompactRow>(memory))) ==
              Value(memory, std::int64_t(0)),
          "COUNT DISTINCT of an empty population is zero");
}

void failure_order(Memory memory) {
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.group_by("group").sum("amount", "total").having(Expr::value(memory, false)).page(0, 0);
    Vector<CompactRow> input(memory);
    input.emplace_back(row(memory, Value(memory, std::int64_t(1)), 1));
    input.emplace_back(row(memory, Value(memory, "sensitive canary"), 2));
    error_is(InMemoryQueryEngine::execute(memory, query, std::move(input)),
             InMemoryQueryErrorKind::NonNumericValue);
    query.predicate = Expr::eq(memory, "group", std::int64_t(1));
    input.emplace_back(row(memory, Value(memory, std::int64_t(1)), 1));
    input.emplace_back(row(memory, Value(memory, "sensitive canary"), 2));
    auto filtered = InMemoryQueryEngine::execute(memory, query, std::move(input));
    check(filtered && filtered.value().rows.empty(),
          "the input filter excludes noncontributing invalid values before aggregation");
}

void unsupported_and_identity(Memory memory) {
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.count_field("amount", "total");
    auto result = InMemoryQueryEngine::execute(
        memory, query, rows(memory, {Value(memory), Value(memory, TypedNull{DataType::Text})}));
    check(total(result) == Value(memory, std::int64_t(1)),
          "ordinary COUNT preserves the source's distinct typed-NULL boundary");
    query.aggregates.clear();
    query.stddev("amount", "total");
    check(total(InMemoryQueryEngine::execute(
                    memory, query, rows(memory, {Value(memory, std::int64_t(3))})))
              .is_null(),
          "unsupported row-engine statistics remain NULL as in the locked source");
    auto input = row(memory, Value(memory, std::int64_t(7)));
    auto identity = Expr::identity(Expr::identity(Expr::column(memory, "amount")));
    check(ExprEvaluator::resolve(identity, input) == Value(memory, std::int64_t(7)),
          "nested identity preserves the concrete Value");
    identity = Expr::identity(Expr::gt(memory, "amount", std::int64_t(5)));
    check(ExprEvaluator::eval(identity, input), "identity delegates Boolean evaluation");
}

void ownership() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    Ref<InMemoryQueryError> retained, local;
    Ref<QueryResult> retained_result;
    {
        auto response = sum(memory, rows(memory, {Value(memory, "sensitive canary")}));
        check(response.error().to_string(memory).find("sensitive canary") == String::npos,
              "aggregate errors never retain or render an input operand");
        retained = user_context->make_global<InMemoryQueryError>(response.error());
        local = user_context->make_ref<InMemoryQueryError>(response.error());
        SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
        query.sum("amount", "total");
        auto input = rows(memory, {Value(memory, decimal("1.25"))});
        auto copied = InMemoryQueryEngine::execute(
            global.memory_resource(), query, std::span<const CompactRow>(input));
        check(copied && copied.value().memory_resource() == global.memory_resource() &&
                  copied.value().rows.front().shared_columns()->memory_resource() ==
                      global.memory_resource(),
              "aggregate rows and layouts use the explicit destination");
        retained_result = user_context->make_global<QueryResult>(std::move(copied).value());
    }
    user_context->close();
    bool rejected = false;
    try {
        (void)user_context->get(local);
    } catch (const ReferenceError& failure) {
        rejected = failure.kind() == ReferenceError::Kind::Closed;
    }
    check(rejected, "closing the UserContext invalidates a managed aggregate error borrow");
    auto next_user_context = global.make_user_context();
    auto& error = next_user_context->get(next_user_context->rebind_global(retained));
    auto& result = next_user_context->get(next_user_context->rebind_global(retained_result));
    check(
        error.memory_resource() == global.memory_resource() && error.field == "amount" &&
            error.alias == "total" &&
            result.rows.front().get("total")->try_decimal() == decimal("1.25"),
        "explicit Global copies survive the source Context and retain nested allocation ownership");
}

struct SqliteConnection {
    sqlite3* database = nullptr;

    SqliteConnection() {
        if (sqlite3_open(":memory:", &database) != SQLITE_OK) {
            sqlite3_close(database);
            throw std::runtime_error("test SQLite connection failed");
        }
    }

    ~SqliteConnection() {
        sqlite3_close(database);
    }
};

void sql_bridges(UserContext& user_context) {
    auto memory = user_context.memory_resource();
    auto& dialect = user_context.make_resource<SqliteDialect>();
    auto& connection = user_context.make_resource<SqliteConnection>();
    auto database = connection.database;
    check(sqlite3_exec(database,
                       "CREATE TABLE items(amount INTEGER);"
                       "INSERT INTO items VALUES(1),(1),(2),(NULL)",
                       nullptr,
                       nullptr,
                       nullptr) == SQLITE_OK,
          "create real SQLite rows for the shared COUNT DISTINCT construction");
    EntityDescriptor entity(std::allocator_arg, Allocator(memory), "Item");
    entity.table_name = "items";
    entity.property("amount", DataType::I64);
    SelectQuery query(std::allocator_arg, Allocator(memory), "Item");
    query.count_distinct("amount", "total");
    auto compiled = dialect.compile_select(memory, entity, query);
    check(compiled.sql == "SELECT COUNT(DISTINCT amount) AS total FROM items",
          "aggregate COUNT DISTINCT retains its independent SQL spelling");
    sqlite3_stmt* statement = nullptr;
    check(sqlite3_prepare_v2(database, compiled.sql.c_str(), -1, &statement, nullptr) == SQLITE_OK,
          "new aggregate SQL prepares successfully");
    auto stepped = sqlite3_step(statement);
    auto count = sqlite3_column_int64(statement, 0);
    auto finished = sqlite3_finalize(statement);
    check(stepped == SQLITE_ROW && finished == SQLITE_OK && count == 2,
          "compiled COUNT DISTINCT executes against actual SQLite values");
    SqlBindings parameters(memory);
    auto identity = Expr::identity(Expr::value(memory, std::int64_t(7)));
    check(dialect.compile_expr(memory, entity, identity, parameters) == "?" &&
              parameters.values().size() == 1,
          "SQL identity delegates compilation and retains parameterization");
    auto distinct = Expr::count_distinct(Expr::column(memory, "amount"));
    check(dialect.compile_expr(memory, entity, distinct, parameters) == "COUNT(DISTINCT amount)",
          "expression COUNT DISTINCT delegates its argument through the SQL owner");
    for (auto function : {ExprFunction::Identity, ExprFunction::CountDistinct}) {
        for (unsigned arity : {0u, 2u}) {
            Vector<Expr> arguments(memory);
            for (unsigned i = 0; i != arity; ++i) {
                arguments.emplace_back(Expr::value(memory, std::int64_t(3)));
            }
            bool rejected = false;
            try {
                (void)dialect.compile_function(memory, entity, function, arguments, parameters);
            } catch (const SqlCompileError& failure) {
                rejected = failure.code == SqlCompileError::Code::InvalidFunctionArguments;
            }
            check(rejected, "SQL identity and COUNT DISTINCT reject invalid argument counts");
        }
    }
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "select one public in-memory contract");
        auto contract = std::string_view(argv[1]);
        if (contract == "ownership") {
            ownership();
        } else {
            GlobalContext global;
            auto user_context = global.make_user_context();
            auto memory = user_context->memory_resource();
            if (contract == "integers") {
                exact_integers(memory);
            } else if (contract == "decimals") {
                exact_decimals(memory);
            } else if (contract == "errors") {
                errors(memory);
            } else if (contract == "pipeline") {
                pipeline(memory);
            } else if (contract == "comparisons") {
                exact_comparisons(memory);
            } else if (contract == "distinct") {
                distinct(memory);
            } else if (contract == "failure_order") {
                failure_order(memory);
            } else if (contract == "boundaries") {
                unsupported_and_identity(memory);
            } else if (contract == "sql") {
                sql_bridges(*user_context);
            } else {
                throw std::runtime_error("unknown in-memory contract");
            }
        }
        std::cout << "Public in-memory 8.2.0 contract passed: " << argv[1] << '\n';
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
