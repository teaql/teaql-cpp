#include <teaql/core/aggregation_plan.hpp>
#include <teaql/runtime/context.hpp>
#include <array>
#include <iostream>
#include <limits>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

SelectQuery query(Memory memory, std::string_view entity = "School") {
    return SelectQuery(std::allocator_arg, Allocator(memory), entity);
}

struct Fixture {
    Memory memory;
    Vector<EntityDescriptor> descriptors;

    explicit Fixture(Memory memory) : memory(memory), descriptors(memory) {
        auto& school = descriptors.emplace_back("School");
        school.property("id", DataType::I64).id();
        school.property("capacity", DataType::I64, "Legacy Capacity");
        school.property("kind_id", DataType::I64, "Legacy Kind Key");
        school.relation("kind", "Kind").local("kind_id");
        auto& kind = descriptors.emplace_back("Kind");
        kind.property("id", DataType::I64).id();
        kind.property("name", DataType::Text, "Legacy Kind Label");
        kind.property("ordinal", DataType::I64);
        kind.property("platform_id", DataType::I64);
        kind.relation("platform", "Platform").local("platform_id");
        auto& platform = descriptors.emplace_back("Platform");
        platform.property("id", DataType::I64).id();
        platform.property("name", DataType::Text);
    }

    const EntityDescriptor* lookup(std::string_view name) const {
        for (const auto& descriptor : descriptors) {
            if (descriptor.name == name) {
                return &descriptor;
            }
        }
        return nullptr;
    }

    auto build(const SelectQuery& source) const {
        return StatisticalPlan::build(memory, source, [&](auto name) {
            return lookup(name);
        });
    }
};

void error_contains(const Result<StatisticalPlan, StatisticalPlanError>& result,
                    std::string_view expected) {
    check(result.is_err() && result.error().message.find(expected) != String::npos,
          "invalid plans retain their source failure boundary");
}

bool path_is(std::span<const String> path, std::initializer_list<std::string_view> expected) {
    return path.size() == expected.size() && std::equal(path.begin(), path.end(), expected.begin());
}

void classification(Memory memory) {
    auto source = query(memory);
    source.aggregate_expression(
        NamedExpr(std::allocator_arg, Allocator(memory), "n", Expr::count_all(memory)));
    auto before = source.clone(memory);
    source.aggregate_expression(NamedExpr(
        std::allocator_arg, Allocator(memory), "n", Expr::sum_expr(Expr::value(memory, 9))));
    check(source == before && source.requires_statistical_plan(),
          "aggregate aliases keep their first expression");
    auto field = query(memory);
    field.sum("capacity", "n");
    auto field_before = field.clone(memory);
    field.aggregate_expression(source.expr_projection.front());
    check(field == field_before, "field aggregates participate in aggregate alias suppression");
    for (auto& expression : std::array{Expr::column(memory, "id"),
                                       Expr::identity(Expr::column(memory, "id")),
                                       Expr::soundex(Expr::column(memory, "name"))}) {
        NamedExpr named(std::allocator_arg, Allocator(memory), "key", expression);
        check(!named.is_aggregate(), "scalar transforms do not become measures");
    }
    auto expression = Expr::identity(Expr::count_all(memory));
    NamedExpr aggregate(std::allocator_arg, Allocator(memory), "n", expression);
    check(aggregate.is_aggregate(), "Identity preserves aggregate classification");
    for (int index = 0; index < 66; ++index) {
        expression = Expr::identity(expression);
    }
    NamedExpr oversized(std::allocator_arg, Allocator(memory), "n", expression);
    check(oversized.is_aggregate(), "oversized Identity chains route to fallible planning");
    auto plain_parent = query(memory);
    plain_parent.object_group_by("kind", "kind_id", query(memory, "Kind"));
    check(!plain_parent.has_layered_statistics(),
          "ordinary parent detail keeps entity enhancement routing");
    auto parent = query(memory, "Kind");
    parent.aggregate_expression(aggregate);
    plain_parent.object_group_bys.clear();
    plain_parent.object_group_by("kind", "kind_id", parent);
    check(plain_parent.has_layered_statistics(),
          "parent expression measures require statistical planning");
    auto collision = query(memory);
    collision.group_by_expr("same", Expr::column(memory, "id"));
    collision.aggregate_expression(
        NamedExpr(std::allocator_arg, Allocator(memory), "same", Expr::count_all(memory)));
    check(collision.expr_projection.size() == 2,
          "dimension aliases do not suppress conflicting measures");
    error_contains(Fixture(memory).build(collision), "ambiguous grouping expression alias");
}

void graph(Memory memory) {
    auto ordinary = query(memory);
    ordinary.filter(Expr::gte(memory, "capacity", 10)).count("schools");
    auto nested = has_nested_statistics(memory, ordinary);
    auto ordinary_graph = statistical_query_graph(memory, ordinary);
    check(nested && !nested.value() && ordinary_graph && ordinary_graph.value().size() == 1 &&
              ordinary_graph.value()[0] == &ordinary,
          "ordinary scalar queries borrow one request without nested statistics");
    Fixture fixture(memory);
    auto grandparent = query(memory, "Platform");
    grandparent.group_by("name");
    auto parent = query(memory, "Kind");
    parent.object_group_by("platform", "platform_id", grandparent);
    auto child = query(memory);
    child.count("schools").object_group_by("kind", "kind_id", parent);
    auto independent = query(memory);
    independent.filter(Expr::in_subquery(
        memory, "kind_id", *fixture.lookup("School"), child, "kind.platform.name"));
    auto requests = statistical_query_graph(memory, independent);
    nested = has_nested_statistics(memory, independent);
    check(requests && nested && nested.value() && requests.value().size() == 4 &&
              requests.value()[2]->entity == "Kind" && requests.value()[3]->entity == "Platform",
          "independent membership requests include their complete roll-up graph");
    auto other = query(memory, "Kind");
    other.group_by("id");
    auto membership = Expr::in_subquery(memory, "kind_id", *fixture.lookup("Kind"), other, "id");
    auto ordered = query(memory);
    ordered.filter(membership)
        .having(membership)
        .project_expr("selected", membership)
        .order_expr_asc(membership);
    requests = statistical_query_graph(memory, ordered);
    check(requests && requests.value().size() == 5,
          "filter, HAVING, projection and ordering populations are independent");
    ordered.relation_query("ignored_enhancement", child);
    check(statistical_query_graph(memory, ordered).value().size() == 5,
          "relation enhancements execute outside one statement graph");
}

void budgets(Memory memory) {
    Fixture fixture(memory);
    auto parent = query(memory, "Kind");
    parent.group_by("id");
    Vector<Expr> parts(memory);
    for (int index = 0; index < 63; ++index) {
        parts.emplace_back(
            Expr::in_subquery(memory, "kind_id", *fixture.lookup("Kind"), parent, "id"));
    }
    auto source = query(memory);
    Expr conjunction(memory, Expr::Kind::And);
    for (const auto& part : parts) {
        conjunction.args.emplace_back(part);
    }
    source.filter(conjunction);
    check(statistical_query_graph(memory, source).value().size() == 64,
          "the exact graph query budget is accepted");
    parts.emplace_back(Expr::in_subquery(memory, "kind_id", *fixture.lookup("Kind"), parent, "id"));
    conjunction.args.emplace_back(parts.back());
    source.filter(conjunction);
    check(statistical_query_graph(memory, source).is_err() &&
              has_nested_statistics(memory, source).is_err(),
          "independent requests share the statement budget");
    auto expression = Expr::column(memory, "id");
    for (int index = 0; index < 65; ++index) {
        expression = Expr::negate(expression);
    }
    source.filter(expression);
    check(statistical_query_graph(memory, source).is_err() &&
              has_nested_statistics(memory, source).is_err(),
          "oversized expression trees fail before SQL");
    EntityDescriptor node(std::allocator_arg, Allocator(memory), "Node");
    node.property("id", DataType::I64).id();
    node.property("parent_id", DataType::I64);
    node.relation("parent", "Node").local("parent_id");
    auto tree = query(memory, "Node");
    tree.count("n");
    for (int index = 0; index < 63; ++index) {
        auto next = query(memory, "Node");
        next.count("n").object_group_by("parent", "parent_id", tree);
        tree = std::move(next);
    }
    auto lookup = [&](std::string_view) {
        return &node;
    };
    check(StatisticalPlan::build(memory, tree, lookup).value().layers.size() == 64,
          "the exact layer budget is accepted");
    auto too_many = query(memory, "Node");
    too_many.object_group_by("parent", "parent_id", tree);
    error_contains(StatisticalPlan::build(memory, too_many, lookup), "64 layers");
}

void dimensions(Memory memory) {
    Fixture fixture(memory);
    auto source = query(memory);
    auto parent = query(memory, "Kind");
    parent.group_by("name");
    source.group_by("kind_id")
        .count("n")
        .avg("capacity", "mean")
        .object_group_by("kind", "kind_id", parent);
    auto before = source.clone(memory);
    auto result = fixture.build(source);
    check(result && source == before, "plan construction leaves all source requests unchanged");
    const auto& plan = result.value();
    check(
        plan.layers.size() == 2 && plan.dimensions.size() == 1 && plan.measures.size() == 2 &&
            plan.dimensions.front().owner_layer == 1 &&
            path_is(plan.dimensions.front().output_path, {"kind", "name"}) &&
            plan.layers[1].incoming->source_layer == 0 &&
            plan.layers[1].incoming->source_field == "kind_id" &&
            plan.layers[0].descriptor.require_property("kind_id").column_name == "Legacy Kind Key",
        "parent grouping replaces intermediate logical FK dimensions without losing owner measures or physical metadata");
    auto named = query(memory);
    named.group_by("capacity")
        .project_expr("bucket", Expr::column(memory, "capacity"))
        .count("schools")
        .object_group_by("kind", "kind_id", parent);
    auto named_plan = fixture.build(named);
    check(named_plan && named_plan.value().dimensions.size() == 3 &&
              path_is(named_plan.value().dimensions[1].output_path, {"bucket"}),
          "named grouping views remain separate dimensions");
    named.expr_projection.clear();
    named.project_expr("not_a_dimension", Expr::column(memory, "id"));
    error_contains(fixture.build(named), "must refer to a final grouping key");
}

void transforms(Memory memory) {
    Fixture fixture(memory);
    for (auto type : {DataType::I64,
                      DataType::U64,
                      DataType::F64,
                      DataType::Decimal,
                      DataType::Bool,
                      DataType::Text,
                      DataType::LargeText,
                      DataType::Json,
                      DataType::Date,
                      DataType::Timestamp,
                      DataType::Binary}) {
        EntityDescriptor scalar(std::allocator_arg, Allocator(memory), "Scalar");
        scalar.property("value", type);
        auto bound = grouping_expression_source(
            memory, scalar, Expr::identity(Expr::column(memory, "value")));
        check(bound && bound.value().field == "value" && bound.value().result_type == type,
              "identity preserves every scalar metadata domain");
    }
    auto source = query(memory, "Kind");
    source.group_by_expr("phonetic", Expr::soundex(Expr::column(memory, "name"))).count("n");
    auto result = fixture.build(source);
    check(result && result.value().dimensions[0].expression.has_value() &&
              result.value().dimensions[0].result_type == DataType::Text,
          "computed dimensions retain their full expression and result domain");
    auto gbk = grouping_expression_source(
        memory, *fixture.lookup("Kind"), Expr::gbk(Expr::column(memory, "name")));
    check(gbk && gbk.value().result_type == DataType::Binary,
          "GBK planning retains its binary contract while execution remains deferred");
    for (auto& expression :
         std::array{Expr::count_all(memory),
                    Expr::soundex(Expr::column(memory, "ordinal")),
                    Expr::gbk(Expr::column(memory, "ordinal")),
                    Expr::identity(Expr::column(memory, "missing")),
                    Expr::function(memory, ExprFunction::Identity, std::span<const Expr>{})}) {
        check(
            grouping_expression_source(memory, *fixture.lookup("Kind"), expression).is_err(),
            "invalid grouping transforms reject aggregates, wrong types, unknown fields and arity");
    }
    auto deep = Expr::column(memory, "name");
    for (int index = 0; index < 70; ++index) {
        deep = Expr::soundex(deep);
    }
    check(grouping_expression_source(memory, *fixture.lookup("Kind"), deep).is_err(),
          "grouping recursion has a finite bound");
}

void multihop(Memory memory) {
    Fixture fixture(memory);
    auto last = query(memory, "Platform");
    last.group_by("name")
        .filter(Expr::eq(memory, "id", 9))
        .comment("platform")
        .purpose("scope")
        .order_desc("name")
        .page(1, 3);
    auto parent = query(memory, "Kind");
    parent.group_by("platform_id")
        .sum("ordinal", "total")
        .filter(Expr::eq(memory, "ordinal", 1))
        .having(Expr::gt(memory, "total", 0))
        .comment("kind")
        .purpose("scope")
        .object_group_by("platform", "platform_id", last);
    auto source = query(memory);
    source.group_by("kind_id")
        .sum("capacity", "total")
        .filter(Expr::gt(memory, "capacity", 0))
        .comment("school")
        .purpose("scope")
        .object_group_by("kind", "kind_id", parent);
    auto result = fixture.build(source);
    check(result && result.value().layers.size() == 3 && result.value().dimensions.size() == 1 &&
              result.value().measures.size() == 2,
          "multihop preserves independent populations and owner grains");
    auto& plan = result.value();
    check(plan.layers[0].request == source && plan.layers[1].request == parent &&
              plan.layers[2].request == last && plan.layers[2].incoming->source_layer == 1 &&
              path_is(plan.measures[1].output_path, {"kind", "total"}) &&
              path_is(plan.dimensions[0].output_path, {"kind", "platform", "name"}),
          "every layer retains its own complete request and nested output path");
}

void parent_grain(Memory memory) {
    Fixture fixture(memory);
    auto source = query(memory);
    source.object_group_by("kind", "kind_id", query(memory, "Kind"));
    auto plan = fixture.build(source);
    check(plan && plan.value().dimensions.size() == 4 && plan.value().dimensions[0].field == "id",
          "ordinary parent selection retains identity and all scalar fields");
    source.object_group_bys.clear();
    auto projected = query(memory, "Kind");
    projected.project("name");
    source.object_group_by("kind", "kind_id", projected);
    plan = fixture.build(source);
    check(plan && plan.value().dimensions.size() == 2 && plan.value().dimensions[0].field == "id" &&
              plan.value().dimensions[1].field == "name",
          "projected parent detail still includes its identity grain");
    source.object_group_bys.clear();
    projected = query(memory, "Kind");
    projected.count("n");
    source.count("n").object_group_by("kind", "kind_id", projected);
    plan = fixture.build(source);
    check(plan && plan.value().dimensions.empty() && plan.value().measures.size() == 2 &&
              path_is(plan.value().measures[1].output_path, {"kind", "n"}),
          "aggregate-only parent has global dimension grain and independent measures");
}

void metadata_errors(Memory memory) {
    Fixture fixture(memory);
    error_contains(fixture.build(query(memory, "Missing")), "missing statistics metadata");
    auto source = query(memory);
    source.group_by("Legacy Kind Key");
    error_contains(fixture.build(source), "unknown logical statistics field");
    source = query(memory);
    source.sum("Legacy Capacity", "n");
    error_contains(fixture.build(source), "unknown logical statistics field");
    auto parent = query(memory, "Kind");
    parent.group_by("name");
    source = query(memory);
    source.object_group_by("missing", "kind_id", parent);
    error_contains(fixture.build(source), "unknown roll-up relation");
    source.object_group_bys.clear();
    source.object_group_by("kind", "id", parent);
    error_contains(fixture.build(source), "matching to-one");
    source.object_group_bys.clear();
    source.object_group_by("kind", "kind_id", query(memory, "Platform"));
    error_contains(fixture.build(source), "matching to-one");
    source.object_group_bys.clear();
    source.object_group_by("kind", "kind_id", parent);
    fixture.descriptors[0].relations[0].many = true;
    error_contains(fixture.build(source), "matching to-one");
    fixture.descriptors[0].relations[0].many = false;
    fixture.descriptors[0].relations[0].foreign_key = "name";
    error_contains(fixture.build(source), "target identity");
    fixture.descriptors[0].relations[0].foreign_key = "id";
    fixture.descriptors[1].service("external");
    error_contains(fixture.build(source), "same data service");
    fixture.descriptors[1].data_service.reset();
    fixture.descriptors[1].properties.front().is_id = false;
    error_contains(fixture.build(query(memory, "Kind")), "no identity grain");
}

void aliases(Memory memory) {
    Fixture fixture(memory);
    auto parent = query(memory, "Kind");
    parent.group_by("name");
    auto source = query(memory);
    source.group_by("id").count("id");
    error_contains(fixture.build(source), "duplicate statistical result path");
    source = query(memory);
    source.count("kind").object_group_by("kind", "kind_id", parent);
    error_contains(fixture.build(source), "duplicate statistical result path");
    source = query(memory);
    source.group_by("capacity")
        .project_expr("kind.name", Expr::column(memory, "capacity"))
        .object_group_by("kind", "kind_id", parent);
    error_contains(fixture.build(source), "duplicate statistical result path");
    source = query(memory);
    source.object_group_by("kind", "kind_id", parent).object_group_by("kind", "kind_id", parent);
    error_contains(fixture.build(source), "duplicate roll-up relation");
    source = query(memory);
    source.count("\xe3\x80\x80");
    error_contains(fixture.build(source), "alias must not be empty");
    source = query(memory);
    source.aggregate(Aggregate::sum(memory, "*", "n"));
    error_contains(fixture.build(source), "only COUNT accepts");
    source = query(memory);
    source.group_by_expr("kind_id", Expr::column(memory, "id"))
        .object_group_by("kind", "kind_id", parent);
    error_contains(fixture.build(source), "cannot replace an intermediate");
}

auto expression_plan(const Fixture& fixture,
                     const Expr& expression,
                     std::string_view alias = "result") {
    auto source = query(fixture.memory);
    source.aggregate_expression(
        NamedExpr(std::allocator_arg, Allocator(fixture.memory), alias, expression));
    return fixture.build(source);
}

void measures(Memory memory) {
    Fixture fixture(memory);
    for (auto function : {ExprFunction::Count,
                          ExprFunction::CountDistinct,
                          ExprFunction::Sum,
                          ExprFunction::Avg,
                          ExprFunction::Min,
                          ExprFunction::Max,
                          ExprFunction::Stddev,
                          ExprFunction::StddevPop,
                          ExprFunction::VarSamp,
                          ExprFunction::VarPop,
                          ExprFunction::BitAnd,
                          ExprFunction::BitOr,
                          ExprFunction::BitXor}) {
        auto operand = Expr::identity(Expr::column(memory, "id"));
        auto expression = Expr::function(memory, function, std::span<const Expr>(&operand, 1));
        auto original = expression.clone(memory);
        auto result = expression_plan(fixture, expression);
        check(result && result.value().measures.size() == 1,
              "every aggregate binds an owner-grain scalar operand");
        const auto& measure = result.value().measures.front();
        check(measure.owner_layer == 0 && measure.input_field == "id" &&
                  measure.operand == operand && measure.input_type == DataType::I64 &&
                  !measure.all_rows() && expression == original,
              "measure binding retains operand, source identity, type and source immutability");
    }
    check(expression_plan(fixture, Expr::count_all(memory)).value().measures[0].all_rows(),
          "COUNT(*) retains the all-rows representation");
    const auto& kind = *fixture.lookup("Kind");
    auto source = query(memory, "Kind");
    source.aggregate_expression(NamedExpr(
        std::allocator_arg,
        Allocator(memory),
        "n",
        Expr::count_distinct(Expr::soundex(Expr::identity(Expr::column(memory, "name"))))));
    auto result = fixture.build(source);
    check(result && result.value().measures[0].input_type == DataType::Text &&
              result.value().measures[0].input_field == "name" && kind.name == "Kind",
          "transformed text preserves its source field and type");
}

void parameters(Memory memory) {
    Fixture fixture(memory);
    auto exact = Decimal::parse("1.000000001");
    check(exact.has_value(), "exact Decimal fixture");
    for (const auto& value : std::array{Value(memory, std::numeric_limits<std::int64_t>::min()),
                                        Value(memory, std::numeric_limits<std::int64_t>::max()),
                                        Value(memory, 1.25),
                                        Value(memory),
                                        Value(memory, TypedNull{DataType::Decimal}),
                                        Value(memory, "private literal"),
                                        Value(memory, true)}) {
        auto operand = Expr::identity(Expr::value(memory, value));
        auto result = expression_plan(fixture, Expr::count_expr(operand));
        check(result && result.value().measures[0].operand == operand &&
                  !result.value().measures[0].input_field && !result.value().measures[0].all_rows(),
              "scalar parameters retain actual NULL and values without becoming COUNT(*)");
    }
    auto result = expression_plan(fixture, Expr::sum_expr(Expr::value(memory, *exact)));
    check(result && result.value().measures[0].input_type == DataType::Decimal &&
              std::get<Decimal>(result.value().measures[0].operand->literal.data) == *exact,
          "exact Decimal parameters never round through double");
    result = expression_plan(fixture,
                             Expr::sum_expr(Expr::value(
                                 memory, std::uint64_t(std::numeric_limits<std::int64_t>::max()))));
    check(result && result.value().measures[0].input_type == DataType::U64,
          "unsigned parameters at the provider limit retain their type");
}

void measure_errors(Memory memory) {
    Fixture fixture(memory);
    Vector<Value> list(memory);
    list.emplace_back(1);
    for (auto& expression : std::array{
             Expr::sum_expr(Expr::count_all(memory)),
             Expr::sum_expr(Expr::value(memory, "SECRET-CANARY")),
             Expr::avg_expr(Expr::value(memory, true)),
             Expr::min_expr(Expr::value(memory, false)),
             Expr::bit_xor_expr(Expr::value(memory, 1.0)),
             Expr::sum_expr(Expr::gbk(Expr::column(memory, "capacity"))),
             Expr::count_expr(Expr::value(memory, list)),
             Expr::count_expr(Expr::value(memory, std::numeric_limits<std::uint64_t>::max())),
             Expr::sum_expr(Expr::value(memory, std::numeric_limits<double>::quiet_NaN())),
             Expr::function(memory, ExprFunction::Avg, std::span<const Expr>{})}) {
        auto result = expression_plan(fixture, expression);
        check(result.is_err() && result.error().message.find("CANARY") == String::npos,
              "invalid aggregate inputs fail without rendering private literals");
    }
    auto deep = Expr::column(memory, "id");
    for (int index = 0; index < 66; ++index) {
        deep = Expr::identity(deep);
    }
    error_contains(expression_plan(fixture, Expr::sum_expr(deep)), "64 levels");
    error_contains(expression_plan(fixture, Expr::count_all(memory), " "),
                   "alias must not be empty");
    error_contains(
        expression_plan(fixture, Expr::sum_expr(Expr::column(memory, "Legacy Capacity"))),
        "unknown logical statistical operand field");
}

void ownership() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    Ref<StatisticalPlan> local, retained;
    Ref<StatisticalPlanError> retained_error;
    {
        Fixture fixture(memory);
        auto parent = query(memory, "Kind");
        parent.group_by_expr("phonetic", Expr::soundex(Expr::column(memory, "name")))
            .count("owners");
        auto source = query(memory);
        source.comment("a deliberately long intent owned by the source Context")
            .purpose("snapshot lifetime")
            .group_by("kind_id")
            .object_group_by("kind", "kind_id", parent)
            .aggregate_expression(
                NamedExpr(std::allocator_arg,
                          Allocator(memory),
                          "amount",
                          Expr::sum_expr(Expr::value(memory, Decimal::from_i64(42)))));
        auto result = fixture.build(source);
        check(result.is_ok(), "valid source for explicit retention");
        local = user_context->make_ref<StatisticalPlan>(result.value());
        retained = user_context->make_global<StatisticalPlan>(result.value());
        auto error = expression_plan(fixture, Expr::sum_expr(Expr::value(memory, "SECRET-CANARY")));
        retained_error = user_context->make_global<StatisticalPlanError>(error.error());
        check(result.value().layers[0].request.memory_resource() == memory &&
                  result.value().layers[1].incoming->memory_resource() == memory &&
                  result.value().dimensions[0].expression->memory_resource() == memory &&
                  result.value().measures[0].operand->memory_resource() == memory,
              "requests, metadata, edges, paths and operands allocate in the bound destination");
    }
    user_context->close();
    check(global.live_user_bytes() == 0, "closing source Context returns all plan allocations");
    bool rejected = false;
    try {
        (void)user_context->get(local);
    } catch (const ReferenceError& error) {
        rejected = error.kind() == ReferenceError::Kind::Closed;
    }
    check(rejected, "a plan wrapper never prolongs a closed UserContext");
    auto next_user_context = global.make_user_context();
    const auto& plan = next_user_context->get(next_user_context->rebind_global(retained));
    const auto& error = next_user_context->get(next_user_context->rebind_global(retained_error));
    const auto destination = global.memory_resource();
    check(plan.memory_resource() == destination &&
              plan.layers[0].request.memory_resource() == destination &&
              plan.layers[1].descriptor.memory_resource() == destination &&
              plan.layers[1].incoming->memory_resource() == destination &&
              plan.dimensions[0].output_path[0].get_allocator().resource() == destination &&
              plan.dimensions[0].expression->memory_resource() == destination &&
              plan.measures[0].operand->memory_resource() == destination &&
              error.memory_resource() == destination,
          "explicit Global copies retain no source allocator or source pointers");
    check(plan.layers[0].request.comment_text ==
                  "a deliberately long intent owned by the source Context" &&
              plan.measures[0].input_type == DataType::Decimal &&
              error.message.find("CANARY") == String::npos,
          "retained plans and safe errors survive complete source reclamation");
    auto copy = plan.clone(next_user_context->memory_resource());
    check(copy == plan && copy.memory_resource() == next_user_context->memory_resource(),
          "explicit destination cloning preserves every plan field");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify one statistical plan contract");
        }
        const auto contract = std::string_view(argv[1]);
        if (contract == "ownership") {
            ownership();
        } else {
            GlobalContext global;
            auto user_context = global.make_user_context();
            const auto memory = user_context->memory_resource();
            if (contract == "classification") {
                classification(memory);
            } else if (contract == "graph") {
                graph(memory);
            } else if (contract == "budgets") {
                budgets(memory);
            } else if (contract == "dimensions") {
                dimensions(memory);
            } else if (contract == "transforms") {
                transforms(memory);
            } else if (contract == "multihop") {
                multihop(memory);
            } else if (contract == "parent_grain") {
                parent_grain(memory);
            } else if (contract == "metadata_errors") {
                metadata_errors(memory);
            } else if (contract == "aliases") {
                aliases(memory);
            } else if (contract == "measures") {
                measures(memory);
            } else if (contract == "parameters") {
                parameters(memory);
            } else if (contract == "measure_errors") {
                measure_errors(memory);
            } else {
                throw std::invalid_argument("Unknown statistical plan contract");
            }
        }
        std::cout << "Rust 8.2.0 statistical plan contract passed: " << argv[1] << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
