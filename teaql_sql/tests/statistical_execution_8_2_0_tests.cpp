#include "../../tests/support/statistical_execution_8_2_0_fixture.hpp"
#include "../../tests/support/statistical_execution_faults.hpp"
#include <iostream>

using namespace teaql;
using namespace statistical_fixture;

namespace {
SelectQuery grouped(ExecutionFixture& fixture, bool separate = false) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by(separate ? "ordinal" : "label").count("types").sum("ordinal", "ranks");
    auto source = fixture.source(parent);
    source.order_desc("schools");
    return source;
}

void logical_row(const CompactRow& row, std::int64_t count) {
    check(field(row, "schools").try_i64() == count, "logical count is decoded");
    check(row.get("kind") && !row.get("__teaql_d0") && !row.get("__teaql_m0"),
          "internal SQL labels never leak into statistical results");
}

void list(ExecutionFixture& fixture) {
    auto source = grouped(fixture);
    auto rows = fixture.list(source);
    check(rows.size() == 1, "list dispatches one final cell");
    logical_row(rows[0], 5);
    check(close(field(rows[0], "mean"), 660) && field(rows[0], "total").try_i64() == 3300 &&
              nested(rows[0], "kind", "types").try_i64() == 2 &&
              nested(rows[0], "kind", "ranks").try_i64() == 3,
          "executor preserves independent source and parent owner grains");
    source.having(Expr::gt(fixture.memory, "schools", 5));
    check(fixture.list(source).empty(), "final HAVING runs before result decoding");
    auto scalar_parent = query(fixture.memory, "Kind");
    scalar_parent.count("types").sum("ordinal", "ranks");
    auto scalar = fixture.source(scalar_parent);
    scalar.group_by_fields.clear();
    scalar.filter(Expr::gt(fixture.memory, "capacity", 900));
    auto empty = fixture.list(scalar);
    check(empty.size() == 1 && field(empty[0], "schools").try_i64() == 0 &&
              field(empty[0], "mean").is_null(),
          "empty scalar populations retain count zero and NULL measures");
}

void native_stream(ExecutionFixture& fixture) {
    auto source = grouped(fixture, true);
    auto& stream = fixture.sql_executor.query_stream(fixture.memory, fixture.request(source), 1);
    std::size_t index = 0;
    while (const auto* next = stream.wait_next()) {
        check(next->is_ok(), "native stream execution succeeds");
        const auto& chunk = next->value();
        check(chunk.rows.size() == 1 && chunk.chunk_index == index,
              "statistical decoding retains native chunk indices and boundaries");
        logical_row(chunk.rows[0], index == 0 ? 4 : 1);
        check(nested(chunk.rows[0], "kind", "ranks").try_i64() == std::int64_t(index + 1),
              "every native chunk decodes the correct parent cell");
        ++index;
    }
    check(index == 2, "native cursor returns exactly two final cells");
    check(fixture.list(source).size() == 2,
          "completed native stream releases its connection lease");
}

void observed(ExecutionFixture& fixture) {
    Vector<ExecutionMetadata> events(fixture.memory);
    ExecutionObserver observer(
        std::allocator_arg, Allocator(fixture.memory), [&](const auto& metadata) {
            events.emplace_back(metadata);
        });
    auto source = grouped(fixture, true);
    auto& list_result =
        fixture.sql_executor.query_observed(fixture.memory, fixture.request(source, true), observer)
            .wait();
    check(list_result && events.empty() && list_result.value().metadata.result_count == 2,
          "list returns success metadata without duplicate observer delivery");
    check(list_result.value().metadata.parameterized_query &&
              list_result.value().metadata.parameterized_query->find("__teaql_grain0") !=
                  String::npos,
          "diagnostics retain the actual statistical SQL");
    auto& stream = fixture.sql_executor.query_stream_observed(
        fixture.memory, fixture.request(source, true), 1, observer);
    auto* first = stream.wait_next();
    check(first && *first, "observed native cursor delivers its first logical row");
    logical_row(first->value().rows[0], 4);
    stream.cancel();
    check(events.size() == 1 && events[0].result_count == 1 &&
              events[0].sql_log.execution_outcome == SqlExecutionOutcome::Cancelled,
          "early close counts only delivered logical rows and records cancellation");
    check(fixture.list(source).size() == 2, "early close releases the native SQLite lease");
}

void transaction(ExecutionFixture& fixture) {
    auto source = grouped(fixture, true);
    auto& transaction = fixture.sql_executor.begin(fixture.memory).wait().value().get();
    const auto& result = transaction.query(fixture.memory, fixture.request(source)).wait();
    check(result && result.value().rows.size() == 2, "transaction list dispatches statistical SQL");
    logical_row(result.value().rows[0], 4);
    auto& streaming =
        dynamic_cast<StreamQueryExecutor<SqlExecutorError<MutationExecutorError>>&>(transaction);
    auto& stream = streaming.query_stream(fixture.memory, fixture.request(source), 1);
    std::size_t count = 0;
    while (const auto* item = stream.wait_next()) {
        check(item->is_ok() && item->value().rows.size() == 1,
              "buffered transaction stream delivers decoded cells");
        logical_row(item->value().rows[0], count == 0 ? 4 : 1);
        ++count;
    }
    check(count == 2 && transaction.rollback(fixture.memory).wait().is_ok(),
          "transaction stream completion releases the transaction borrow");
}

void membership(ExecutionFixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("id");
    auto population = fixture.source(parent);
    population.having(Expr::gt(fixture.memory, "schools", 2));
    auto outer = query(fixture.memory, "Kind");
    outer.project("id").filter(
        Expr::in_subquery(fixture.memory, "id", *fixture.lookup("School"), population, "kind.id"));
    auto rows = fixture.list(outer);
    check(
        rows.size() == 1 && field(rows[0], "id").try_i64() == 1001,
        "ordinary outer query compiles a complete statistical membership using registered metadata");
    auto& stream = fixture.sql_executor.query_stream(fixture.memory, fixture.request(outer), 1);
    auto* item = stream.wait_next();
    check(item && *item && field(item->value().rows[0], "id").try_i64() == 1001 &&
              !stream.wait_next(),
          "nested statistical membership retains ordinary stream result labels");
}

void cache_privacy(ExecutionFixture& fixture) {
    fixture.descriptors[0].mask_fields({"capacity"});
    fixture.descriptors[1].mask_fields({"ordinal"});
    auto first = grouped(fixture);
    first.object_group_bys[0].query.filter(Expr::gt(fixture.memory, "ordinal", 1));
    auto rows = fixture.list(first);
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 1,
          "first request uses its own parent predicate");
    auto second = grouped(fixture);
    second.object_group_bys[0].query.filter(Expr::gt(fixture.memory, "ordinal", 0));
    second.filter(Expr::gt(fixture.memory, "capacity", 700));
    rows = fixture.list(second);
    check(rows.size() == 1 && field(rows[0], "schools").try_i64() == 4 &&
              fixture.state.cached_plans() == 0,
          "statistical requests bypass the ordinary normalized-binding cache");
    auto intent = fixture.sql_executor.query_log_intent(fixture.memory, second);
    Vector<String> secrets(fixture.memory);
    intent.extend_secrets(false, secrets);
    check(!secrets.empty(),
          "pre-execution diagnostic intent includes sensitive nested population bindings");
}

void routes(ExecutionFixture& fixture) {
    auto source = grouped(fixture);
    fixture.descriptors[1].data_service.emplace("other", fixture.memory);
    auto& rejected = fixture.sql_executor.query(fixture.memory, fixture.request(source)).wait();
    check(!rejected &&
              rejected.error().kind() == SqlExecutorError<MutationExecutorError>::Kind::Compile &&
              rejected.error().compile_error().name ==
                  "statistical SQL populations must use the same data service",
          "different routes fail as typed compile errors");
    auto& stream = fixture.sql_executor.query_stream(fixture.memory, fixture.request(source), 1);
    auto* error = stream.wait_next();
    check(error && !*error &&
              error->error().kind() == SqlExecutorError<MutationExecutorError>::Kind::Compile &&
              !stream.wait_next(),
          "invalid statistical stream emits one compile error");
    fixture.descriptors[1].data_service.emplace("", fixture.memory);
    const auto& raw_route =
        fixture.sql_executor.query(fixture.memory, fixture.request(source)).wait();
    check(!raw_route &&
              raw_route.error().kind() == SqlExecutorError<MutationExecutorError>::Kind::Compile,
          "the Core plan additionally retains exact descriptor route identity");
    fixture.descriptors[1].data_service.reset();
    check(fixture.list(source).size() == 1,
          "restored matching population routes execute successfully");
    auto unknown = query(fixture.memory, "Missing");
    unknown.group_by("id");
    source.object_group_bys[0].query = std::move(unknown);
    const auto& result = fixture.sql_executor.query(fixture.memory, fixture.request(source)).wait();
    check(!result &&
              result.error().kind() == SqlExecutorError<MutationExecutorError>::Kind::Compile &&
              result.error().compile_error().code == SqlCompileError::Code::UnknownEntity,
          "every statistical query branch must have registered metadata");
}

void failures(ExecutionFixture& fixture, UserContext& user_context) {
    auto& transport = user_context.make<FaultTransport>();
    auto& executor = user_context.make<SqlDataServiceExecutor<String, FaultTransport>>(
        fixture.dialect, transport, fixture.schema, fixture.state);
    auto source = grouped(fixture);
    Vector<ExecutionMetadata> events(fixture.memory);
    ExecutionObserver observer(
        std::allocator_arg, Allocator(fixture.memory), [&](ExecutionMetadata metadata) {
            check(transport.active == 0, "native work closes before the failure observer runs");
            events.emplace_back(std::move(metadata));
        });
    for (const bool transport_failure : {false, true}) {
        transport.transport_failure = transport_failure;
        const auto& result =
            executor.query_observed(fixture.memory, fixture.request(source, true), observer).wait();
        const auto expected = transport_failure ? SqlExecutorError<String>::Kind::Transport
                                                : SqlExecutorError<String>::Kind::PersistedRecord;
        check(!result && result.error().kind() == expected &&
                  events.back().sql_log.execution_outcome == SqlExecutionOutcome::Failure,
              "list distinguishes transport errors from statistical decode errors");
        if (!transport_failure) {
            check(result.error().persisted_record_error().starts_with(
                      "missing statistical result column"),
                  "statistical decoder errors retain their precise diagnosis");
        }
        auto& stream = executor.query_stream_observed(
            fixture.memory, fixture.request(source, true), 1, observer);
        auto* item = stream.wait_next();
        check(
            item && !*item && item->error().kind() == expected && !stream.wait_next() &&
                events.back().result_count == 0 &&
                events.back().sql_log.execution_outcome == SqlExecutionOutcome::Failure,
            "stream decode failures close the cursor, count no undelivered row and preserve typed errors");
    }
    check(events.size() == 4 && transport.active == 0 && transport.closed == 4,
          "each failed statement has one diagnostic and one native cleanup");
    source.object_group_bys[0].query.entity = "Missing";
    const auto& result =
        executor.query_observed(fixture.memory, fixture.request(source, true), observer).wait();
    auto& stream =
        executor.query_stream_observed(fixture.memory, fixture.request(source, true), 1, observer);
    auto* item = stream.wait_next();
    check(!result && result.error().kind() == SqlExecutorError<String>::Kind::Compile && item &&
              !*item && item->error().kind() == SqlExecutorError<String>::Kind::Compile &&
              transport.fetches == 2 && transport.cursors == 2 && events.size() == 4,
          "metadata rejection starts no protected I/O and invents no SQL diagnostic");
}

void ownership(ExecutionFixture& fixture,
               GlobalContext& global,
               UserContext& infrastructure_context) {
    auto& transport = infrastructure_context.make<FaultTransport>();
    auto& executor = infrastructure_context.make<SqlDataServiceExecutor<String, FaultTransport>>(
        fixture.dialect, transport, fixture.schema, fixture.state);
    (void)fixture.state.entity_descriptor(fixture.schema, "School");
    auto& events = global.make<Vector<ExecutionMetadata>>();
    auto source = grouped(fixture);
    const auto baseline = global.live_user_bytes();
    for (const bool cursor : {false, true}) {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        transport.pending = true;
        auto& local = user_context->make<SelectQuery>(source);
        local.comment("Close pending statistical execution")
            .purpose("Verify native cleanup before Context reclamation");
        ExecutionObserver observer(
            std::allocator_arg, Allocator(memory), [&](ExecutionMetadata metadata) {
                check(transport.active == 0,
                      "pending native work is reaped before diagnostic delivery");
                events.emplace_back(std::move(metadata));
            });
        QueryRequest request(std::allocator_arg, Allocator(memory), local, false, true);
        if (cursor) {
            auto& stream = executor.query_stream_observed(memory, std::move(request), 1, observer);
            check(stream.poll_next().kind ==
                      StreamPoll<Result<StreamChunk, SqlExecutorError<String>>>::Kind::Pending,
                  "native statistical cursor is pending");
        } else {
            auto& operation = executor.query_observed(memory, std::move(request), observer);
            check(!operation.poll(), "statistical fetch is pending");
        }
        check(transport.active == 1, "pending execution owns one native operation");
        user_context->close();
        check(transport.active == 0 && global.live_user_bytes() == baseline,
              "closing UserContext cancels native work and reclaims all statistical plan blocks");
    }
    check(events.size() == 2 && transport.closed == 2 &&
              events[0].sql_log.execution_outcome == SqlExecutionOutcome::Cancelled &&
              events[1].sql_log.execution_outcome == SqlExecutionOutcome::Cancelled,
          "pending list and cursor each record one cancellation");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    try {
        check(argc == 2, "select one execution contract");
        ExecutionFixture fixture(*user_context);
        const std::string_view name(argv[1]);
        if (name == "list") {
            list(fixture);
        } else if (name == "stream") {
            native_stream(fixture);
        } else if (name == "observed") {
            observed(fixture);
        } else if (name == "transaction") {
            transaction(fixture);
        } else if (name == "membership") {
            membership(fixture);
        } else if (name == "cache_privacy") {
            cache_privacy(fixture);
        } else if (name == "routes") {
            routes(fixture);
        } else if (name == "failures") {
            failures(fixture, *user_context);
        } else if (name == "ownership") {
            ownership(fixture, global, *user_context);
        } else {
            throw std::runtime_error("unknown execution contract");
        }
        std::cout << name << " passed\n";
        return 0;
    } catch (const SqlCompileError& error) {
        std::cerr << error.to_string(user_context->memory_resource()) << '\n';
        return 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
