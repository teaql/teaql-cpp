#include "../support/sqlite_decimal_integration_8_2_0_fixture.hpp"
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/debug.hpp>
#include <iostream>
#include <filesystem>

using namespace decimal_integration;

namespace {
Json row_values(Memory memory, std::span<const CompactRow> rows) {
    Json::Array result(memory);
    for (const auto& row : rows) {
        auto value = detail::model_json(memory);
        for (const auto& [name, cell] : row.iter()) {
            detail::model_put(value, name, detail::debug_value(memory, cell));
        }
        result.emplace_back(std::move(value));
    }
    return Json(memory, result);
}

void bindings(Json& output, const SqlBindings& values) {
    const auto memory = output.memory_resource();
    Json::Array params(memory), policies(memory);
    for (const auto& value : values.values()) {
        params.emplace_back(detail::debug_value(memory, value));
    }
    constexpr std::string_view names[]{"Unknown", "Plain", "Masked", "Credential"};
    for (const auto policy : values.log_context(memory, DatabaseKind::Sqlite).parameter_policies) {
        policies.emplace_back(names[static_cast<unsigned>(policy)]);
    }
    detail::model_put(output, "params", std::move(params));
    detail::model_put(output, "policies", std::move(policies));
}

Json observe(Fixture& fixture, const Json& test_case) {
    const auto memory = fixture.memory;
    const auto& input = field(test_case, "input");
    const auto mode = option(input, "mode", "");
    auto output = detail::model_json(memory);
    SqlBindings params(memory);
    try {
        if (mode == "expression") {
            const auto expr = expression(memory, field(input, "expr"));
            detail::model_put(
                output, "sql", fixture.dialect.compile_expr(memory, fixture.entity, expr, params));
        } else if (mode == "aggregate") {
            Aggregate aggregate(std::allocator_arg,
                                Allocator(memory),
                                aggregate_function(text(field(input, "function"))),
                                "amount",
                                "answer");
            detail::model_put(output,
                              "sql",
                              fixture.dialect.aggregate_call_sql_for(
                                  memory,
                                  fixture.entity,
                                  aggregate,
                                  fixture.dialect.column_sql(memory, fixture.entity, "amount")));
        } else if (mode == "order") {
            const auto expr = expression(memory, field(input, "expr"));
            auto order = option(input, "direction", "Asc") == "Asc" ? OrderBy::asc_expr(expr)
                                                                    : OrderBy::desc_expr(expr);
            detail::model_put(
                output, "sql", fixture.dialect.order_by_sql(memory, fixture.entity, order, params));
        } else if (mode == "schema_type" || mode == "column" || mode == "create") {
            const auto& property = *fixture.entity.property_by_name("amount");
            auto sql = mode == "schema_type"
                           ? fixture.dialect.schema_type_sql(memory, property.data_type, property)
                       : mode == "column"
                           ? fixture.dialect.column_definition_sql(memory, property)
                           : fixture.dialect.compile_create_table(memory, fixture.entity);
            detail::model_put(output, "sql", std::move(sql));
        } else {
            if (const auto* setup = optional(input, "setup")) {
                for (const auto& sql : std::get<Json::Array>(setup->data)) {
                    fixture.execute(text(sql));
                }
            }
            if (mode == "ensure" || mode == "execute") {
                auto& result = fixture.user_context->ensure_schema().wait();
                if (!result) {
                    detail::model_put(output, "error", result.error().to_string(memory));
                } else if (mode == "ensure") {
                    if (const auto* repeat = optional(input, "repeat");
                        repeat && std::get<bool>(repeat->data)) {
                        auto& again = fixture.user_context->ensure_schema().wait();
                        if (!again) {
                            detail::model_put(output, "error", again.error().to_string(memory));
                        }
                    }
                }
            }
            if (mode == "ensure") {
                auto columns = fixture.provider.fetch_all_compact(
                    memory, fixture.raw("PRAGMA table_info(amounts)"));
                if (!columns) {
                    throw std::runtime_error("Cannot inspect schema outcome");
                }
                Json::Array names(memory);
                for (const auto& row : columns.value()) {
                    names.emplace_back(*row.get("name")->try_text());
                }
                detail::model_put(output, "schema", std::move(names));
                detail::model_put(output,
                                  "autocommit",
                                  sqlite3_get_autocommit(fixture.connection.native_handle()) != 0);
            } else if (mode == "raw") {
                auto result = fixture.provider.fetch_all_compact(
                    memory, fixture.raw(text(field(input, "sql"))));
                if (result) {
                    detail::model_put(output, "rows", row_values(memory, result.value()));
                } else {
                    detail::model_put(output, "error", result.error().to_string(memory));
                }
            } else if (mode == "execute" && !optional(output, "error")) {
                if (fixture.parent) {
                    fixture.execute("INSERT INTO bucket_roots VALUES(1,'joined'),(2,'joined')");
                }
                constexpr std::string_view amounts[]{"3.50", "10.25", "123456789012.3456789"};
                for (std::size_t index = 0; index < std::size(amounts); ++index) {
                    InsertCommand command(std::allocator_arg, Allocator(memory), "Amount");
                    command.value("id", static_cast<std::int64_t>(index + 1));
                    command.value("amount", *Decimal::parse(amounts[index]));
                    command.value("bucket", index < 2 ? "A" : "B");
                    command.value("other", static_cast<std::int64_t>(index < 2 ? 1 : 2));
                    auto compiled = fixture.dialect.compile_insert(memory, fixture.entity, command);
                    if (!fixture.provider.execute(memory, compiled)) {
                        throw std::runtime_error("Cannot insert typed Decimal fixture data");
                    }
                }
                auto& query = fixture.user_context->make<SelectQuery>("Amount");
                const auto form = option(input, "form", "list");
                if (form == "layered") {
                    auto& parent = fixture.user_context->make<SelectQuery>("Bucket");
                    parent.group_by("name").count("owners");
                    query.group_by("other")
                        .sum("amount", "total")
                        .object_group_by("owner", "other", parent);
                } else if (form == "group" || form == "having" || form == "order") {
                    query.group_by("bucket")
                        .sum("amount", "total")
                        .min("amount", "smallest")
                        .max("amount", "largest")
                        .count_field("amount", "items");
                    if (form == "having") {
                        query.having(Expr::gt(memory, "total", *Decimal::parse("10")));
                    }
                    query.order_asc(form == "order" ? "total" : "bucket");
                } else if (form == "expression") {
                    query.project_expr("total", Expr::sum_expr(Expr::column(memory, "amount")));
                } else {
                    query.project("id").project("amount").order_asc("amount");
                    if (form == "filter") {
                        query.filter(Expr::gt(memory, "amount", *Decimal::parse("3.50")));
                    } else if (form == "in") {
                        Value::List values(memory);
                        values.emplace_back(*Decimal::parse("3.5"));
                        values.emplace_back(*Decimal::parse("10.25"));
                        query.filter(Expr::binary(Expr::column(memory, "amount"),
                                                  BinaryOp::In,
                                                  Expr::value(memory, std::move(values))));
                    }
                }
                query.comment("Compare exact Decimal application query")
                    .purpose("Verify SQL, storage and typed rows");
                if (form != "layered") {
                    detail::model_put(
                        output,
                        "sql",
                        fixture.dialect.compile_select(memory, fixture.entity, query).sql);
                }
                QueryRequest request(std::allocator_arg, Allocator(memory), query, false, false);
                if (form == "stream" || form == "early") {
                    auto& stream = fixture.service->query_stream(memory, std::move(request), 1);
                    Vector<CompactRow> rows(memory);
                    Json::Array chunks(memory);
                    while (const auto* item = stream.wait_next()) {
                        if (!*item) {
                            detail::model_put(output, "error", item->error().to_string(memory));
                            break;
                        }
                        chunks.emplace_back(item->value().rows.size());
                        for (const auto& row : item->value().rows) {
                            rows.emplace_back(row);
                        }
                        if (form == "early") {
                            stream.cancel();
                            break;
                        }
                    }
                    detail::model_put(output, "chunks", std::move(chunks));
                    detail::model_put(output, "rows", row_values(memory, rows));
                } else {
                    const auto& result = fixture.service->query(memory, std::move(request)).wait();
                    if (result) {
                        detail::model_put(output, "rows", row_values(memory, result.value().rows));
                    } else {
                        detail::model_put(output, "error", result.error().to_string(memory));
                    }
                }
            }
        }
    } catch (const SqlCompileError& error) {
        detail::model_put(output, "error", error.to_string(memory));
    }
    if (mode == "expression" || mode == "aggregate" || mode == "order") {
        bindings(output, params);
    }
    auto result = detail::model_json(memory);
    detail::model_put(result, "name", text(field(test_case, "name")));
    detail::model_put(result, "output", std::move(output));
    return result;
}
}

int main() {
    constexpr std::string_view bootstrap = "decimal_integration_bootstrap.log";
    if (std::filesystem::exists(bootstrap)) {
        throw std::invalid_argument("The integration observer requires an empty owned directory");
    }
    for (std::string line; std::getline(std::cin, line);) {
        GlobalContext global;
        auto input = Json::parse(global.memory_resource(), line);
        if (!input) {
            throw std::invalid_argument("The integration observer requires canonical JSON");
        }
        Fixture fixture(global, field(*input, "input"), bootstrap);
        std::cout << observe(fixture, *input).dump(fixture.memory) << '\n';
    }
    if (std::filesystem::exists(bootstrap) && !std::filesystem::remove(bootstrap)) {
        throw std::runtime_error("Cannot remove the owned integration bootstrap log");
    }
}
