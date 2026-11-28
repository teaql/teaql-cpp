#include "../support/statistical_sql_8_2_0_fixture.hpp"
#include "../parity/fixture_value.hpp"
#include <teaql/core/detail/debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <iostream>

using namespace statistical_fixture;

namespace {
// Qualify the shared SQL owner independently of provider-specific Decimal/GBK
// overrides. Real primitive SQLite results are observed through its provider.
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

bool flag(const Json& input, std::string_view name) {
    const auto* value = optional(input, name);
    return value && std::get<bool>(value->data);
}

std::int64_t integer(const Json& value) {
    return detail::model_integer<std::int64_t>(value, "statistical input");
}

std::string_view option(const Json& input, std::string_view name, std::string_view fallback = {}) {
    const auto* value = optional(input, name);
    return value ? text(*value) : fallback;
}

AggregateFunction extra_function(std::string_view name) {
    if (name == "CountDistinct") {
        return AggregateFunction::CountDistinct;
    }
    if (name == "Stddev") {
        return AggregateFunction::Stddev;
    }
    if (name == "StddevPop") {
        return AggregateFunction::StddevPop;
    }
    if (name == "VarSamp") {
        return AggregateFunction::VarSamp;
    }
    if (name == "VarPop") {
        return AggregateFunction::VarPop;
    }
    if (name == "BitAnd") {
        return AggregateFunction::BitAnd;
    }
    if (name == "BitOr") {
        return AggregateFunction::BitOr;
    }
    if (name == "BitXor") {
        return AggregateFunction::BitXor;
    }
    throw std::invalid_argument("Unknown extra aggregate fixture");
}

Json observe(Fixture& fixture, const Json& input) {
    const auto memory = fixture.memory;
    const auto mode = option(input, "mode", "layered");
    if (flag(input, "extra")) {
        fixture.execute("INSERT INTO legacy_kind VALUES(1003,'other',4,1)");
        fixture.execute("INSERT INTO legacy_school VALUES(6,999,1003)");
    }
    if (flag(input, "null_label")) {
        fixture.execute("UPDATE legacy_kind SET \"Legacy Kind Label\"=NULL");
    }
    if (flag(input, "mask_source")) {
        fixture.descriptors[0].mask_fields({"capacity"});
    }
    if (flag(input, "mask_parent")) {
        fixture.descriptors[1].mask_fields({"ordinal"});
    }
    auto parent = query(memory, "Kind");
    parent.count("types").sum("ordinal", "ranks");
    if (mode == "multihop") {
        auto platform = query(memory, "Platform");
        platform.group_by("name").count("platforms");
        parent.group_by("platform_id").object_group_by("platform", "platform_id", platform);
    } else if (mode != "global") {
        parent.group_by("label");
    }
    if (const auto* value = optional(input, "parent_gt")) {
        parent.filter(Expr::gt(memory, "ordinal", integer(*value)));
    }
    if (const auto* value = optional(input, "parent_having")) {
        parent.having(Expr::gt(memory, "types", integer(*value)));
    }
    if (const auto* value = optional(input, "parent_order")) {
        parent.order_desc(text(*value));
    }
    if (const auto* value = optional(input, "parent_limit")) {
        parent.limit(std::uint64_t(integer(*value)));
    }
    if (const auto* value = optional(input, "literal_parent")) {
        parent.aggregate_expression(
            NamedExpr(std::allocator_arg,
                      Allocator(memory),
                      "literal",
                      Expr::sum_expr(Expr::value(memory, integer(*value)))));
    }
    auto source = mode == "ordinary" ? parent.clone(memory) : fixture.source(parent);
    if (mode == "global") {
        source.group_by_fields.clear();
    }
    if (const auto* value = optional(input, "source_gt")) {
        source.filter(Expr::gt(memory, "capacity", integer(*value)));
    }
    if (const auto* value = optional(input, "root_having")) {
        source.having(Expr::gt(memory, "schools", integer(*value)));
    }
    if (const auto* value = optional(input, "root_order")) {
        source.order_desc(text(*value));
    }
    if (const auto* value = optional(input, "root_limit")) {
        source.limit(std::uint64_t(integer(*value)));
    }
    if (const auto* value = optional(input, "root_offset")) {
        source.offset(std::uint64_t(integer(*value)));
    }
    if (const auto* value = optional(input, "literal_root")) {
        source.aggregate_expression(
            NamedExpr(std::allocator_arg,
                      Allocator(memory),
                      "literal",
                      Expr::sum_expr(Expr::value(memory, integer(*value)))));
    }
    if (flag(input, "bad_order")) {
        source.order_asc("capacity");
    }
    if (flag(input, "gbk")) {
        source.order_gbk_asc(mode == "ordinary" ? "label" : "kind.label");
    }
    if (flag(input, "ambiguous")) {
        source.sum("capacity", "duplicate")
            .order_expr_asc(Expr::sum_expr(Expr::column(memory, "capacity")));
    }
    if (flag(input, "named_dimension")) {
        source.group_by("capacity").project_expr("bucket", Expr::column(memory, "capacity"));
    }
    const auto shape = option(input, "shape");
    if (shape == "partition") {
        source.partition_by("id");
    }
    if (shape == "raw") {
        source.raw_sql("SELECT 1");
    }
    if (shape == "projection") {
        source.project_raw("raw", "1");
    }
    if (const auto* value = optional(input, "extra_function")) {
        source.aggregate(Aggregate(std::allocator_arg,
                                   Allocator(memory),
                                   extra_function(text(*value)),
                                   "capacity",
                                   "extra"));
    }
    if (const auto* value = optional(input, "nested")) {
        auto target = query(memory, "Kind");
        target.group_by("id");
        auto child = fixture.source(target);
        child.having(Expr::gt(memory, "schools", integer(*value)));
        EntityDescriptor descriptor(
            std::allocator_arg, Allocator(memory), *fixture.lookup("School"));
        if (flag(input, "tampered")) {
            descriptor.properties[1].column_name = "tampered";
        }
        auto predicate =
            flag(input, "negative")
                ? Expr::not_in_subquery(memory, "kind_id", descriptor, child, "kind.id")
                : Expr::in_subquery(memory, "kind_id", descriptor, child, "kind.id");
        source.and_filter(predicate);
    }
    auto output = detail::model_json(memory);
    auto before = source.clone(memory);
    StatisticalPlan plan(std::allocator_arg, Allocator(memory));
    Dialect dialect;
    CompiledQuery compiled(std::allocator_arg, Allocator(memory));
    try {
        if (mode == "ordinary") {
            compiled = dialect.compile_select(memory, *fixture.lookup("Kind"), source);
        } else {
            if (mode != "empty") {
                plan = fixture.plan(source);
            }
            compiled = compile_statistical_plan(memory, dialect, plan);
        }
    } catch (const SqlCompileError& error) {
        detail::model_put(output, "error", error.to_string(memory));
        return output;
    }
    detail::model_put(output, "sql", compiled.sql);
    detail::model_put(output, "unchanged", before == source);
    Json::Array parameters(memory), policies(memory);
    constexpr std::string_view names[]{"Unknown", "Plain", "Masked", "Credential"};
    for (const auto& value : compiled.params) {
        parameters.emplace_back(detail::debug_value(memory, value));
    }
    for (auto policy : compiled.log_context.parameter_policies) {
        policies.emplace_back(names[std::size_t(policy)]);
    }
    detail::model_put(output, "params", parameters);
    detail::model_put(output, "policies", policies);
    if (!optional(input, "execute") || flag(input, "execute")) {
        auto rows = fixture.rows(compiled);
        if (mode != "ordinary") {
            auto decoded = decode_statistical_rows(memory, plan, std::move(rows));
            check(decoded.is_ok(), "probe statistical decoding succeeds");
            rows = std::move(decoded).value();
        }
        Json::Array observed(memory);
        for (const auto& row : rows) {
            auto result = detail::model_json(memory);
            for (const auto& [name, value] : row.into_map(memory)) {
                detail::model_put(result, name, detail::debug_value(memory, value));
            }
            observed.emplace_back(std::move(result));
        }
        detail::model_put(output, "rows", observed);
    }
    return output;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        for (std::string line; std::getline(std::cin, line);) {
            auto user_context = global.make_user_context();
            auto parsed = Json::parse(user_context->memory_resource(), line);
            check(parsed.has_value(), "valid statistical SQL fixture JSON");
            Fixture fixture(*user_context);
            std::cout << observe(fixture, *parsed).dump(fixture.memory) << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
