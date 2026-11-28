#include "../../tests/support/statistical_sql_8_2_0_fixture.hpp"
#include <teaql/sql/detail/statistical.hpp>
#include <teaql/sql/detail/having.hpp>
#include <teaql/sql/detail/query_plan.hpp>
#include <teaql/provider_sqlite/schema.hpp>
#include <array>
#include <iostream>
#include <limits>

using namespace teaql;
using namespace statistical_fixture;

namespace {
template <class Run>
void rejected(Run&& run, std::string_view expected) {
    try {
        run();
    } catch (const SqlCompileError& error) {
        if (error.name.find(expected) == String::npos) {
            std::cerr << "Expected: " << expected << "; observed: " << error.name << '\n';
        }
        check(error.name.find(expected) != String::npos,
              "SQL rejection retains its source error boundary");
        return;
    }
    throw std::runtime_error("expected SQL compilation rejection");
}

void owner_grain(Fixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label").count("types").sum("ordinal", "ranks");
    auto source = fixture.source(parent);
    auto before = source.clone(fixture.memory);
    auto rows = fixture.statistics(source);
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 5 &&
              close(field(rows[0], "mean"), 660) && field(rows[0], "total").try_i64() == 3300 &&
              nested(rows[0], "kind", "types").try_i64() == 2 &&
              nested(rows[0], "kind", "ranks").try_i64() == 3 && source == before,
          "AVG uses source observations and parent measures deduplicate owner identities");
    check(!rows[0].get("id") && !rows[0].get("kind_id"),
          "statistical cells have dimension identity and never invented entity IDs");
}

void independent_populations(Fixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label").count("types").filter(Expr::gt(fixture.memory, "ordinal", 1));
    auto rows = fixture.statistics(fixture.source(parent));
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 1 &&
              close(field(rows[0], "mean"), 100),
          "parent request filters its own population before eligibility joins");
    auto source = fixture.source(parent);
    source.filter(Expr::gt(fixture.memory, "capacity", 200));
    check(fixture.statistics(source).empty(),
          "contradictory independent filters produce no grouped cell");
    fixture.execute("INSERT INTO legacy_school VALUES(6,999,NULL),(7,888,9999)");
    parent.predicate.reset();
    rows = fixture.statistics(fixture.source(parent));
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 5,
          "orphan source rows do not become false joined populations");
}

void parent_bounds(Fixture& fixture) {
    fixture.execute("INSERT INTO legacy_kind VALUES(1003,'other',4,1)");
    fixture.execute("INSERT INTO legacy_school VALUES(6,999,1003)");
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label")
        .count("types")
        .sum("ordinal", "ranks")
        .having(Expr::gt(fixture.memory, "types", 1))
        .order_desc("label")
        .limit(1);
    auto rows = fixture.statistics(fixture.source(parent));
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 5 &&
              nested(rows[0], "kind", "types").try_i64() == 2,
          "parent bounds select completed dimensions and retain every parent ID in the cell");
    parent.having_predicate.reset();
    parent.order_by.clear();
    parent.order_desc("ranks");
    rows = fixture.statistics(fixture.source(parent));
    check(
        rows.size() == 1 && field(rows[0], "schools").try_i64() == 1 &&
            nested(rows[0], "kind", "ranks").try_i64() == 4,
        "parent measure ordering deduplicates before paging instead of multiplying by child fanout");
    parent.order_by.clear();
    parent.order_asc("label");
    auto source = fixture.source(parent);
    source.filter(Expr::gt(fixture.memory, "capacity", 500));
    rows = fixture.statistics(source);
    check(rows.size() == 1 && nested(rows[0], "kind", "label").try_text() == "other",
          "parent paging is evaluated after source population filters");
}

void root_bounds(Fixture& fixture) {
    fixture.execute("INSERT INTO legacy_kind VALUES(1003,'other',4,1)");
    fixture.execute("INSERT INTO legacy_school VALUES(6,999,1003)");
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label");
    auto source = fixture.source(parent);
    source.having(Expr::gt(fixture.memory, "schools", 1))
        .order_expr_desc(Expr::avg_expr(Expr::column(fixture.memory, "capacity")))
        .limit(1);
    auto rows = fixture.statistics(source);
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 5,
          "root HAVING filters completed cells before final ordering and limit");
    source.having_predicate.reset();
    source.order_by.clear();
    source.order_desc("mean");
    rows = fixture.statistics(source);
    check(rows.size() == 1 && close(field(rows[0], "mean"), 999),
          "root order resolves selected measure aliases");
    source.offset(1);
    rows = fixture.statistics(source);
    check(rows.size() == 1 && close(field(rows[0], "mean"), 660),
          "root offset operates on final statistical cells");
    source.order_by.clear();
    source.order_expr_desc(Expr::sum_expr(Expr::column(fixture.memory, "id")));
    rejected(
        [&] {
            (void)fixture.statistics(source);
        },
        "not a selected statistical result");
}

void empty_null(Fixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.count("types");
    auto source = query(fixture.memory, "School");
    source.count("schools")
        .sum("capacity", "total")
        .avg("capacity", "mean")
        .filter(Expr::gt(fixture.memory, "capacity", 1000))
        .object_group_by("kind", "kind_id", parent);
    auto rows = fixture.statistics(source);
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 0 &&
              field(rows[0], "total").is_null() && field(rows[0], "mean").is_null() &&
              nested(rows[0], "kind", "types").try_i64() == 0,
          "empty global populations retain one count-zero/NULL cell");
    fixture.execute("UPDATE legacy_kind SET \"Legacy Kind Label\"=NULL");
    parent.aggregates.clear();
    parent.group_by("label").count("types");
    rows = fixture.statistics(fixture.source(parent));
    check(rows.size() == 1 && nested(rows[0], "kind", "label").is_null() &&
              field(rows[0], "schools").try_i64() == 5,
          "NULL dimensions join to their measure cells through explicit null-safe equality");
}

void expression_parameters(Fixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label");
    parent.aggregate_expression(NamedExpr(std::allocator_arg,
                                          Allocator(fixture.memory),
                                          "constant",
                                          Expr::sum_expr(Expr::value(fixture.memory, 7))));
    auto source = fixture.source(parent);
    source.aggregate_expression(NamedExpr(std::allocator_arg,
                                          Allocator(fixture.memory),
                                          "constant",
                                          Expr::sum_expr(Expr::value(fixture.memory, 3))));
    auto rows = fixture.statistics(source);
    check(rows.size() == 1 && field(rows[0], "constant").try_i64() == 15 &&
              nested(rows[0], "kind", "constant").try_i64() == 14,
          "scalar inputs are evaluated and deduplicated at their own owner grains");
    parent.expr_projection.clear();
    parent.aggregate_expression(
        NamedExpr(std::allocator_arg,
                  Allocator(fixture.memory),
                  "missing",
                  Expr::count_expr(Expr::value(fixture.memory, TypedNull{DataType::I64}))));
    rows = fixture.statistics(fixture.source(parent));
    check(nested(rows[0], "kind", "missing").try_i64() == 0,
          "typed NULL scalar operands never become COUNT(*)");
}

void multihop(Fixture& fixture) {
    auto platform = query(fixture.memory, "Platform");
    platform.group_by("name").count("platforms");
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("platform_id")
        .sum("ordinal", "ranks")
        .object_group_by("platform", "platform_id", platform);
    auto rows = fixture.statistics(fixture.source(parent));
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 5 &&
              nested(rows[0], "kind", "ranks").try_i64() == 3,
          "multihop joins retain source and intermediate owner grain");
    const auto* object = nested(rows[0], "kind", "platform").as_object();
    check(object && object->find("name")->second.try_text() == "Campus" &&
              object->find("platforms")->second.try_i64() == 1,
          "nested paths restore complete parent output without duplicating the final owner");
}

void grouping(Fixture& fixture) {
    auto source = query(fixture.memory, "Kind");
    source
        .group_by_expr("phonetic",
                       Expr::soundex(Expr::identity(Expr::column(fixture.memory, "label"))))
        .count("types")
        .order_asc("phonetic");
    auto compiled = fixture.dialect.compile_select(fixture.memory, *fixture.lookup("Kind"), source);
    auto rows = fixture.rows(compiled);
    check(rows.size() == 1 && field(rows[0], "types").try_i64() == 2 &&
              field(rows[0], "phonetic").try_text() == "S630",
          "ordinary computed grouping uses the shared validated expression");
    source = query(fixture.memory, "School");
    source.group_by("kind_id").count("schools");
    rows = fixture.rows(
        fixture.dialect.compile_select(fixture.memory, *fixture.lookup("School"), source));
    check(rows.size() == 2 && rows[0].get("kind_id") != nullptr &&
              rows[0].get("Legacy Kind Key") == nullptr,
          "ordinary grouping preserves logical labels for legacy physical columns");
    source = query(fixture.memory, "Kind");
    source.group_by("label").count("types").order_gbk_asc("label");
    rejected(
        [&] {
            (void)fixture.dialect.compile_select(fixture.memory, *fixture.lookup("Kind"), source);
        },
        "GBK is unsupported");
}

void cache_privacy(Fixture& fixture) {
    detail::SqlExecutorState state(std::allocator_arg, Allocator(fixture.memory));
    auto source = query(fixture.memory, "School");
    source.project_expr("total", Expr::sum_expr(Expr::value(fixture.memory, 7)))
        .count("schools")
        .having(Expr::gt(fixture.memory, "total", 2))
        .order_desc("total");
    auto first = state.compile_select_cached(
        fixture.memory, fixture.dialect, *fixture.lookup("School"), source);
    source.expr_projection.clear();
    source.project_expr("total", Expr::sum_expr(Expr::value(fixture.memory, 9)));
    auto second = state.compile_select_cached(
        fixture.memory, fixture.dialect, *fixture.lookup("School"), source);
    check(first.params.size() == 4 && second.params.size() == 4 && first.params[0].try_i64() == 7 &&
              first.params[1].try_i64() == 7 && second.params[0].try_i64() == 9 &&
              second.params[1].try_i64() == 9 && second.params[3].try_i64() == 9 &&
              state.cached_plans() == 0,
          "alias-expanded repeated operands compile fresh without stale cached bindings");
    source = query(fixture.memory, "School");
    source.sum("capacity", "total").having(Expr::gt(fixture.memory, "total", "SECRET-CANARY"));
    EntityDescriptor descriptor(
        std::allocator_arg, Allocator(fixture.memory), *fixture.lookup("School"));
    descriptor.mask_fields({"capacity"});
    auto private_query = fixture.dialect.compile_select(fixture.memory, descriptor, source);
    check(private_query.params.size() == 1 &&
              private_query.log_context.parameter_policies[0] == SqlParameterLogPolicy::Masked &&
              private_query.sql.find("CANARY") == String::npos,
          "bound HAVING aliases preserve source field privacy without interpolating operands");
}

void decoder(Fixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label").sum("ordinal", "literal.dot");
    auto source = fixture.source(parent);
    auto rows = fixture.statistics(source);
    check(nested(rows[0], "kind", "literal.dot").try_i64() == 3,
          "decoder treats each declared path segment literally");
    auto plan = fixture.plan(source);
    Vector<CompactRow> missing(fixture.memory);
    missing.emplace_back();
    auto failed = decode_statistical_rows(fixture.memory, plan, std::move(missing));
    check(!failed && failed.error().find("missing statistical result column") != String::npos,
          "missing neutral labels fail before returning partial DTOs");
    auto& scalar = fixture.descriptors.emplace_back("Decimal");
    scalar.property("id", DataType::I64).id();
    scalar.property("amount", DataType::Decimal);
    auto q = query(fixture.memory, "Decimal");
    q.sum("amount", "total");
    auto exact_plan = fixture.plan(q);
    for (const auto& value : std::array{Value(fixture.memory, "1.250"),
                                        Value(fixture.memory, std::int64_t(7)),
                                        Value(fixture.memory),
                                        Value(fixture.memory, 1.25)}) {
        Vector<CompactRow> input(fixture.memory);
        input.emplace_back();
        input.back().insert("__teaql_m0", value);
        auto decoded = decode_statistical_rows(fixture.memory, exact_plan, std::move(input));
        if (std::holds_alternative<double>(value.data)) {
            check(!decoded && decoded.error().find("floating point") != String::npos,
                  "exact Decimal decoder rejects rounded REAL storage");
        } else {
            check(decoded.is_ok() &&
                      (value.is_null() ||
                       std::holds_alternative<Decimal>(field(decoded.value()[0], "total").data)),
                  "exact Decimal decoding preserves NULL or exact numeric carriers");
        }
    }
}

void invalid_plans(Fixture& fixture) {
    StatisticalPlan empty(std::allocator_arg, Allocator(fixture.memory));
    rejected(
        [&] {
            (void)compile_statistical_plan(fixture.memory, fixture.dialect, empty);
        },
        "empty statistical plan");
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label");
    auto source = fixture.source(parent);
    source.order_asc("capacity");
    rejected(
        [&] {
            (void)fixture.statistics(source);
        },
        "not a selected statistical result");
    source.order_by.clear();
    source.sum("capacity", "duplicate")
        .order_expr_asc(Expr::sum_expr(Expr::column(fixture.memory, "capacity")));
    rejected(
        [&] {
            (void)fixture.statistics(source);
        },
        "ambiguous statistical order");
    source.order_by.clear();
    source.partition_by("id");
    rejected(
        [&] {
            (void)fixture.statistics(source);
        },
        "require further lowering");
    source.partition_field.reset();
    auto plan = fixture.plan(source);
    plan.layers[1].incoming->source_layer = 1;
    plan.layers[1].incoming->source_field = "id";
    rejected(
        [&] {
            (void)compile_statistical_plan(fixture.memory, fixture.dialect, plan);
        },
        "must be acyclic");
}
}

namespace {
CompiledQuery compile_with_metadata(Fixture& fixture,
                                    const EntityDescriptor& descriptor,
                                    const SelectQuery& query) {
    detail::CompilationMetadata metadata(std::allocator_arg, Allocator(fixture.memory));
    for (const auto& entity : fixture.descriptors) {
        metadata.descriptors.emplace_back(entity);
    }
    SqlBindings bindings(fixture.memory);
    detail::SqlCompilationMetadataScope scope(bindings, metadata);
    CompiledQuery compiled(std::allocator_arg, Allocator(fixture.memory));
    compiled.sql = fixture.dialect.compile_select_sql(fixture.memory, descriptor, query, bindings);
    compiled.log_context = bindings.log_context(fixture.memory, DatabaseKind::Sqlite);
    compiled.params = std::move(bindings).into_values();
    return compiled;
}

void membership(Fixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label").count("types").having(Expr::gt(fixture.memory, "types", 1)).limit(1);
    auto outer = query(fixture.memory, "Kind");
    outer.project("id").filter(
        Expr::in_subquery(fixture.memory, "label", *fixture.lookup("Kind"), parent, "label"));
    auto compiled = fixture.dialect.compile_select(fixture.memory, *fixture.lookup("Kind"), outer);
    check(fixture.rows(compiled).size() == 2 && compiled.sql.find("IS NOT NULL") != String::npos,
          "ordinary statistics membership selects one key after HAVING/page and then removes NULL");
    fixture.execute("INSERT INTO legacy_kind VALUES(1003,NULL,1,1),(1004,'other',3,1)");
    parent = query(fixture.memory, "Kind");
    parent.group_by("label").count("types").filter(Expr::lt(fixture.memory, "ordinal", 3));
    outer.predicate.reset();
    outer.filter(
        Expr::not_in_subquery(fixture.memory, "label", *fixture.lookup("Kind"), parent, "label"));
    auto rows = fixture.rows(
        fixture.dialect.compile_select(fixture.memory, *fixture.lookup("Kind"), outer));
    check(
        rows.size() == 1 && field(rows[0], "id").try_i64() == 1004,
        "statistical NOT IN removes completed NULL cells without filtering a result alias as a source field");
    parent = query(fixture.memory, "Kind");
    parent.group_by("label");
    auto child = fixture.source(parent);
    outer.predicate.reset();
    outer.filter(
        Expr::in_subquery(fixture.memory, "label", *fixture.lookup("School"), child, "kind.label"));
    rejected(
        [&] {
            (void)fixture.dialect.compile_select(fixture.memory, *fixture.lookup("Kind"), outer);
        },
        "requires registered metadata");
    rows = fixture.rows(compile_with_metadata(fixture, *fixture.lookup("Kind"), outer));
    check(rows.size() == 2,
          "layered membership uses a complete registered compilation metadata domain");
    EntityDescriptor tampered(
        std::allocator_arg, Allocator(fixture.memory), *fixture.lookup("School"));
    tampered.properties[1].column_name = "tampered";
    outer.predicate.reset();
    outer.filter(Expr::in_subquery(fixture.memory, "label", tampered, child, "kind.label"));
    rejected(
        [&] {
            (void)compile_with_metadata(fixture, *fixture.lookup("Kind"), outer);
        },
        "does not match registered metadata");
}

void metadata_scope(Fixture& fixture) {
    SqlBindings bindings(fixture.memory);
    detail::CompilationMetadata original(std::allocator_arg, Allocator(fixture.memory));
    original.descriptors.emplace_back(*fixture.lookup("School"));
    {
        detail::SqlCompilationMetadataScope scope(bindings, original);
        check(detail::compilation_metadata(bindings)->find("School") != fixture.lookup("School"),
              "compilation metadata owns a destination snapshot");
        detail::CompilationMetadata inner(std::allocator_arg, Allocator(fixture.memory));
        inner.descriptors.emplace_back(*fixture.lookup("Kind"));
        try {
            detail::SqlCompilationMetadataScope nested(bindings, inner);
            check(detail::compilation_metadata(bindings)->find("Kind") &&
                      !detail::compilation_metadata(bindings)->find("School"),
                  "nested metadata scopes are isolated");
            throw std::runtime_error("scoped exception");
        } catch (const std::runtime_error&) {
            check(detail::compilation_metadata(bindings)->find("School") &&
                      !detail::compilation_metadata(bindings)->find("Kind"),
                  "metadata scope restores on exception");
        }
        SqlBindings copy(std::allocator_arg, Allocator(fixture.memory), bindings);
        check(detail::compilation_metadata(copy)->find("School") !=
                  detail::compilation_metadata(bindings)->find("School"),
              "explicit binding copies own their metadata snapshot");
    }
    check(detail::compilation_metadata(bindings) == nullptr,
          "outer metadata restoration releases the temporary compilation domain");
    fixture.descriptors[0].mask_fields({});
    fixture.descriptors[1].mask_fields({"label"});
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("label");
    auto child = fixture.source(parent);
    child.filter(Expr::gt(fixture.memory, "capacity", 700));
    auto outer = query(fixture.memory, "Kind");
    outer.project("id").filter(
        Expr::in_subquery(fixture.memory, "label", *fixture.lookup("School"), child, "kind.label"));
    outer.and_filter(Expr::eq(fixture.memory, "label", "SECRET-CANARY"));
    auto compiled = compile_with_metadata(fixture, *fixture.lookup("Kind"), outer);
    check(
        compiled.params.size() == 2 &&
            compiled.log_context.parameter_policies[0] == SqlParameterLogPolicy::Plain &&
            compiled.log_context.parameter_policies[1] == SqlParameterLogPolicy::Masked &&
            compiled.sql.find("CANARY") == String::npos,
        "nested population bindings keep independent field privacy and restore the outer policy scope");
}

void ownership(GlobalContext& global) {
    const auto baseline = global.live_user_bytes();
    auto user_context = global.make_user_context();
    Ref<CompiledQuery> retained, local;
    Ref<CompactRow> retained_row;
    {
        Fixture fixture(*user_context);
        auto parent = query(fixture.memory, "Kind");
        parent.group_by("label").sum("ordinal", "ranks");
        auto source = fixture.source(parent);
        source.comment("Statistical request text retained through an explicit Global allocation")
            .purpose("verify scope");
        auto plan = fixture.plan(source);
        auto compiled = compile_statistical_plan(fixture.memory, fixture.dialect, plan);
        retained = user_context->make_global<CompiledQuery>(compiled);
        local = user_context->make_ref<CompiledQuery>(compiled);
        auto decoded =
            decode_statistical_rows(global.memory_resource(), plan, fixture.rows(compiled));
        check(decoded && decoded.value()[0].memory_resource() == global.memory_resource(),
              "statistical DTOs use the explicitly selected destination");
        retained_row = user_context->make_global<CompactRow>(decoded.value()[0]);
    }
    user_context->close();
    check(global.live_user_bytes() == baseline,
          "closing the source reclaims the complete plan/compiler/driver allocation domain");
    bool expired = false;
    try {
        (void)user_context->get(local);
    } catch (const ReferenceError& error) {
        expired = error.kind() == ReferenceError::Kind::Closed;
    }
    check(expired, "compiled query borrows do not prolong their source UserContext");
    auto next_user_context = global.make_user_context();
    const auto& compiled = next_user_context->get(next_user_context->rebind_global(retained));
    const auto& row = next_user_context->get(next_user_context->rebind_global(retained_row));
    check(
        compiled.memory_resource() == global.memory_resource() &&
            compiled.sql.find("__teaql_grain0") != String::npos &&
            compiled.comment ==
                "Statistical request text retained through an explicit Global allocation" &&
            nested(row, "kind", "ranks").try_i64() == 3,
        "explicit Global copies retain complete SQL, intent and nested DTOs after source reclamation");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify one statistical SQL contract");
        }
        const auto contract = std::string_view(argv[1]);
        if (contract == "ownership") {
            ownership(global);
            return 0;
        }
        Fixture fixture(*user_context);
        use_sqlite_provider(*user_context, *user_context, fixture.executor);
        check(user_context->ensure_schema().wait().is_ok(),
              "statistical SQL contracts initialize the provider functions");
        if (contract == "owner") {
            owner_grain(fixture);
        } else if (contract == "populations") {
            independent_populations(fixture);
        } else if (contract == "parent_bounds") {
            parent_bounds(fixture);
        } else if (contract == "root_bounds") {
            root_bounds(fixture);
        } else if (contract == "empty_null") {
            empty_null(fixture);
        } else if (contract == "parameters") {
            expression_parameters(fixture);
        } else if (contract == "multihop") {
            multihop(fixture);
        } else if (contract == "grouping") {
            grouping(fixture);
        } else if (contract == "cache_privacy") {
            cache_privacy(fixture);
        } else if (contract == "decoder") {
            decoder(fixture);
        } else if (contract == "invalid") {
            invalid_plans(fixture);
        } else if (contract == "membership") {
            membership(fixture);
        } else if (contract == "metadata") {
            metadata_scope(fixture);
        } else {
            throw std::invalid_argument("Unknown statistical SQL contract");
        }
        std::cout << "Rust 8.2.0 statistical SQL contract passed: " << contract << '\n';
        return 0;
    } catch (const SqlCompileError& error) {
        std::cerr << error.to_string(user_context->memory_resource()) << '\n';
        return 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
