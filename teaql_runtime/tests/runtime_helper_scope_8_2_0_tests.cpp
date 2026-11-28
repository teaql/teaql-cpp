#include "../../tests/generated_dynamic_json/include/cpp_dynamic_json.hpp"
#include "../../tests/support/entity_graph_plan_fixture.hpp"
#include <teaql/runtime/entity_query.hpp>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sqlite3.h>

using namespace teaql;
using OrderQuery = EntityQuery<cpp_dynamic_json::Order, cpp_dynamic_json::DataServiceExecutor>;
using PersonQuery = EntityQuery<cpp_dynamic_json::Person, cpp_dynamic_json::DataServiceExecutor>;

namespace {
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

struct ScopePolicy final : RequestPolicy {
    using allocator_type = Allocator;
    Memory memory;
    mutable Vector<QueryRequestScope> scopes;
    mutable Vector<String> entities, comments;
    bool deny_count = false, deny_child = false;

    ScopePolicy(std::allocator_arg_t, Allocator a)
        : memory(a.resource()), scopes(memory), entities(memory), comments(memory) {}

    RuntimeHookResult
    enforce_select(Memory destination, const UserContext&, SelectQuery& query) const override {
        const auto* scope = query.request_scope();
        check(scope != nullptr, "Policy receives an owned execution request");
        scopes.emplace_back(*scope);
        entities.emplace_back(query.entity);
        comments.emplace_back(query.comment_text ? std::string_view(*query.comment_text)
                                                 : std::string_view{});
        if ((deny_count && scope->operation() &&
             scope->operation()->kind() == QueryOperationKind::NamedCount) ||
            (deny_child && query.entity == "Person")) {
            return RuntimeHookResult::err(destination,
                                          RuntimeError::policy(destination, "HELPER_SCOPE_DENIED"));
        }
        return RuntimeHookResult::ok(destination, {});
    }
};

ScopePolicy& initialize(UserContext& user_context) {
    auto& module = cpp_dynamic_json::moduleWithBehaviorsAndCheckers(user_context);
    module.apply_to(user_context);
    user_context.set_metadata(user_context, module.metadata);
    auto& connection = user_context.make_resource<SqliteConnection>();
    auto& transport = user_context.make<SqliteMutationExecutor>(connection);
    use_sqlite_provider(user_context, user_context, transport);
    auto dialect = user_context.require_resource<SqliteDialect>();
    auto& state = user_context.make<SqlExecutorState>();
    user_context.register_executor(user_context.make_ref<cpp_dynamic_json::DataServiceExecutor>(
        cpp_dynamic_json::require_value(dialect).get(), transport, module.metadata, state));
    // Preserve the retained existing-database graph while using current Decimal storage.
    // Generated startup and modeled-schema reconciliation have separate acceptance.
    for (const auto* fixture : {"runtime_helper_schema_8_2_0.sql", "dynamic_json_dataset.sql"}) {
        std::ifstream file(std::string(TEAQL_SOURCE_DIR) + "/tests/support/" + fixture);
        std::ostringstream sql;
        sql << file.rdbuf();
        if (!file ||
            sqlite3_exec(
                connection.native_handle(), sql.str().c_str(), nullptr, nullptr, nullptr) !=
                SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(connection.native_handle()));
        }
    }
    user_context.with_active_root("Platform", 1);
    user_context.set_sql_log_options(SqlLogOptions{.select = false, .mutation = false});
    auto& policy = user_context.make<ScopePolicy>();
    user_context.set_request_policy(user_context, policy);
    return policy;
}

auto orders(UserContext& user_context) {
    return OrderQuery(user_context)
        .orderAsc("id")
        .comment("Load orders")
        .purpose("Render bounded orders");
}

void split(UserContext& user_context) {
    auto r = user_context.memory_resource();
    SelectQuery raw(std::allocator_arg, Allocator(r), "Order");
    raw.comment("Load orders")
        .project("id")
        .order_asc("id")
        .page(1, 2)
        .sum("amount", "sum")
        .count("total");
    raw.and_filter(Expr::eq(r, "customer", 2));
    request::QueryOptions options(std::allocator_arg, Allocator(r));
    options.page_count_operation.emplace(
        QueryOperation::create(r, QueryOperationKind::NamedCount, "countAs"));
    options.page_count_operation->with_alias("total");
    PurposedSelectQuery authorized(std::allocator_arg, Allocator(r), raw, "Render bounded orders");
    auto root = *authorized.as_query().request_scope();
    auto requested = authorized.take_requested_list_count(options);
    check(requested && requested->first == "total",
          "only the explicit matching count marker splits");
    const auto& main = authorized.as_query();
    const auto& count = requested->second.as_query();
    check(main.slice == Slice{2, 1} && main.aggregates.size() == 1 &&
              main.aggregates[0].alias == "sum" && count.aggregates.size() == 1 &&
              count.aggregates[0].alias == "total" && !count.slice && count.projection.empty() &&
              main.predicate == count.predicate,
          "count retains membership while other scalar aliases keep their projections");
    check(count.request_scope()->parent_request() &&
              *count.request_scope()->parent_request() == root &&
              count.request_scope()->operation()->method() == "countAs" &&
              main.request_scope()->root_request() == root,
          "count uses its native operation under the original root");
    auto* diagnostic = detail::EntityDataServiceAccess::diagnostic_source(requested->second);
    check(diagnostic && diagnostic->order_by.size() == 1 && diagnostic->aggregates.size() == 1 &&
              diagnostic->aggregates[0].alias == "sum" && diagnostic->predicate == raw.predicate,
          "diagnostic membership and ordering survive without a fake count projection");
    auto missing = detail::clone_in(r, authorized);
    check(!missing.take_requested_list_count(options), "metadata cannot split a missing marker");
    raw.group_by("customer");
    PurposedSelectQuery grouped(std::allocator_arg, Allocator(r), raw, "Render grouped orders");
    check(!grouped.take_requested_list_count(options) && grouped.as_query().aggregates.size() == 2,
          "grouped counts retain row projection semantics");
}

void metadata(GlobalContext& global, UserContext& user_context) {
    auto r = user_context.memory_resource();
    request::QuerySelection* retained = nullptr;
    {
        auto child = PersonQuery(user_context).comment("Select visible people").selection();
        auto query = OrderQuery(user_context).selectRelation("customer", child).countAs("total");
        query.aggregateRelation("lines", "lineCount", OrderQuery(user_context).selection(), true);
        query.groupByObject("customer", "customer", child);
        query.facetBy("customer", "customers", child);
        auto selection = query.selection();
        retained = &global.make<request::QuerySelection>(selection);
        check(
            *retained == selection &&
                retained->query_options.page_count_operation->memory_resource() ==
                    global.memory_resource(),
            "destination copies retain marker and descriptor identity in the destination resource");
    }
    user_context.close();
    auto materialized = detail::clone_in(global.memory_resource(), *retained).into_query();
    check(materialized.relations.back().operation->method() == "selectRelation" &&
              materialized.relation_aggregates.back().operation->method() == "aggregateRelation" &&
              materialized.object_group_bys.back().operation->method() == "groupByObject" &&
              materialized.facets.back().operation->method() == "facetBy",
          "runtime adapters preserve every native descriptor after the source Context closes");
}

void named_count(UserContext& user_context, ScopePolicy& policy) {
    auto query = orders(user_context).countAs("total").pageOffset(1, 1);
    const auto& result = query.executeForList(user_context).wait();
    if (!result) {
        throw std::runtime_error(
            std::string(result.error().to_string(user_context.memory_resource())));
    }
    check(result && result.value().len() == 1 && result.value().total_count == 3 &&
              result.value().aggregations.at("total").try_u64() == 3,
          "a named count returns typed page rows, total and the caller's aggregation alias");
    check(policy.scopes.size() == 2 && policy.scopes[0].operation() &&
              policy.scopes[0].operation()->method() == "countAs" &&
              !policy.scopes[1].parent_request() &&
              *policy.scopes[0].parent_request() == policy.scopes[1] &&
              policy.comments[0] == policy.comments[1],
          "count and page share one business invocation while Policy sees the actual operation");
    check(query.query().aggregates.size() == 1 && query.query().slice == Slice{1, 1},
          "execution leaves a reusable bound query description unchanged");
    policy.scopes.clear();
    const auto& page = query.executeForPage(user_context, 2, 1).wait();
    check(page && page.value().len() == 1 && page.value().total_count == 3 &&
              page.value().aggregations.at("total").try_u64() == 3 && policy.scopes.size() == 2 &&
              policy.scopes[0].operation()->method() == "countAs" &&
              !policy.scopes[0].parent_request()->operation(),
          "the page convenience path preserves the named alias and derives count exactly once");
}

void scalar_aliases(UserContext& user_context, ScopePolicy& policy) {
    auto query = OrderQuery(user_context)
                     .aggregateSum("amount", "sum")
                     .countAs("total")
                     .comment("Load orders")
                     .purpose("Render order statistics");
    const auto& result = query.executeForList(user_context).wait();
    if (!result) {
        throw std::runtime_error(
            std::string(result.error().to_string(user_context.memory_resource())));
    }
    check(result && result.value().len() == 0 && result.value().total_count == 3 &&
              result.value().aggregations.at("total").try_u64() == 3 &&
              result.value().aggregations.at("sum").try_decimal() == Decimal::parse("40") &&
              policy.scopes.size() == 2,
          "the list-count marker does not swallow an independent scalar aggregate");
    policy.scopes.clear();
    const auto& scalar = OrderQuery(user_context)
                             .aggregateCount("count")
                             .comment("Count visible orders")
                             .purpose("Render order statistics")
                             .executeForList(user_context)
                             .wait();
    check(scalar && scalar.value().len() == 0 && !scalar.value().total_count &&
              scalar.value().aggregations.at("count").try_u64() == 3 && policy.scopes.size() == 1,
          "an ordinary COUNT alias is not implicitly treated as a named page count");
}

void scalar_execution(UserContext& user_context, ScopePolicy& policy) {
    auto query = orders(user_context)
                     .aggregateSum("amount", "sum")
                     .countAs("total")
                     .groupBy("customer_id")
                     .page(20, 1)
                     .selectRelation("unknownRelation");
    const auto& result = query.executeForCount(user_context).wait();
    check(
        result && result.value() == 3 && policy.scopes.size() == 1 &&
            policy.scopes[0].operation()->method() == "countAs",
        "explicit count clears all non-membership execution projections and honors a custom alias");
}

void grouped(UserContext& user_context, ScopePolicy& policy) {
    auto query = OrderQuery(user_context)
                     .groupBy("customer_id")
                     .count()
                     .comment("Group visible orders")
                     .purpose("Render order statistics");
    const auto& list = query.executeForList(user_context).wait();
    check(!list &&
              list.error().to_string(user_context.memory_resource()).find("executeForRows") !=
                  String::npos &&
              policy.scopes.empty(),
          "grouped projections fail on the typed-list path before provider admission");
    const auto& rows = query.executeForRows(user_context).wait();
    if (!rows) {
        throw std::runtime_error(
            std::string(rows.error().to_string(user_context.memory_resource())));
    }
    check(rows && rows.value().len() == 2,
          "grouped requests remain executable through the row-result path");
}

void relations(UserContext& user_context, ScopePolicy& policy) {
    auto r = user_context.memory_resource();
    SelectQuery captured(std::allocator_arg, Allocator(r), "Person");
    captured.comment("Read selected customers");
    PurposedSelectQuery foreign(std::allocator_arg, Allocator(r), captured, "Another invocation");
    auto old_root = *foreign.as_query().request_scope();
    const auto& result = orders(user_context)
                             .selectRelation("customer", foreign.as_query())
                             .executeForList(user_context)
                             .wait();
    check(result && result.value().len() == 3 && policy.scopes.size() == 2,
          "actual relation hydration reaches its own Policy admission");
    const auto& child = policy.scopes[1];
    check(policy.entities[1] == "Person" && child.comment() == "Read selected customers" &&
              child.parent_request()->operation()->method() == "selectRelation" &&
              child.root_request() == policy.scopes[0] && child.root_request() != old_root &&
              policy.comments[1] == "Load orders",
          "a captured child is rebound to its trusted parent without losing its local comment");
}

void facets(UserContext& user_context, ScopePolicy& policy) {
    auto people =
        PersonQuery(user_context)
            .aggregateRelation("orders", "orders", OrderQuery(user_context).selection(), true)
            .comment("Visible customers");
    const auto& result = orders(user_context)
                             .facetBy("customer", "customers", people.selection(), false)
                             .executeForList(user_context)
                             .wait();
    check(result && result.value().len() == 3 && result.value().facets.at("customers").len() == 2 &&
              policy.scopes.size() == 3,
          "shared facet execution loads the filtered facet and its actual relation counts");
    const auto& facet = policy.scopes[1];
    check(facet.comment() == "Visible customers" &&
              facet.parent_request()->operation()->method() == "facetBy" &&
              facet.root_request() == policy.scopes[0],
          "facet execution retains the application operation and root");
    const auto& helper = policy.scopes[2];
    check(helper.comment() == "aggregate customer" &&
              *helper.parent_request() == *facet.parent_request() &&
              helper.root_request() == policy.scopes[0],
          "facet statistics are a helper of the facet operation");
}

void denial(UserContext& user_context, ScopePolicy& policy) {
    policy.deny_count = true;
    const auto& denied = orders(user_context).count().executeForList(user_context).wait();
    check(!denied && policy.scopes.size() == 1,
          "count denial stops the main page before its admission");
    policy.deny_count = false;
    policy.deny_child = true;
    policy.scopes.clear();
    const auto& child =
        orders(user_context).selectRelation("customer").executeForList(user_context).wait();
    check(!child && policy.scopes.size() == 2,
          "relation denial propagates instead of bypassing child admission");
    auto people = PersonQuery(user_context).selection();
    const auto& missing = orders(user_context)
                              .facetBy("unknown", "invalid", people)
                              .executeForList(user_context)
                              .wait();
    check(!missing && missing.error().runtime_error().kind() == RuntimeError::Kind::MissingRelation,
          "shared facet errors retain their original typed runtime category");
    const auto& denied_facet = orders(user_context)
                                   .facetBy("customer", "denied", people)
                                   .executeForList(user_context)
                                   .wait();
    check(!denied_facet && denied_facet.error().runtime_error().kind() == RuntimeError::Kind::Graph,
          "facet service failures retain the shared adapter's error boundary");
    auto message = denied_facet.error().to_string(user_context.memory_resource());
    constexpr std::string_view prefix = "graph write error: ";
    check(message.starts_with(prefix) && message.find(prefix, prefix.size()) == String::npos,
          "the facade does not wrap a shared facet failure in Graph twice");
}

void pagination(UserContext& user_context, ScopePolicy& policy) {
    auto& buffer = user_context.make<UnifiedLogBuffer>();
    user_context.insert_resource(user_context, buffer);
    user_context.set_sql_log_options(SqlLogOptions{.select = true, .mutation = false});
    const auto& result = orders(user_context)
                             .optimizePaginationWithIdSetConfig("helper_scope", 1000, 100)
                             .countAs("total")
                             .page(1, 1)
                             .executeForList(user_context)
                             .wait();
    check(result && result.value().len() == 1 && result.value().total_count == 3 &&
              result.value().aggregations.at("total").try_u64() == 3,
          "ID-set pagination supplies the named total without another count");
    check(policy.scopes.size() == 1 && !policy.scopes[0].parent_request(),
          "ID collection reuses the already governed query instead of running Policy twice");
    unsigned statements = 0, helpers = 0;
    for (const auto& entry : buffer.entries) {
        if (const auto* sql = std::get_if<SqlLogEntry>(&entry.payload)) {
            ++statements;
            bool root = false, purpose = false;
            for (const auto& node : sql->trace_chain) {
                root |= node.kind == TraceKind::Comment && node.comment == "Load orders";
                purpose |=
                    node.kind == TraceKind::Purpose && node.comment == "Render bounded orders";
                if (node.kind == TraceKind::Comment &&
                    node.comment == "collect Order IDs for pagination") {
                    ++helpers;
                }
                check(node.comment.find("countAs") == String::npos,
                      "ID-set total reuse does not execute a separate count request");
            }
            check(root && purpose, "each statement retains the original business ancestry");
        }
    }
    check(statements == 2 && helpers == 1,
          "the real ID scan and page retain distinct owned SQL provenance");
}

void cancellation(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto& executor = user_context.make<graph_plan_fixture::Executor>();
    auto& service = EntityDataService<graph_plan_fixture::Executor>::for_executor(
        user_context, "Order", user_context, executor);
    executor.pending = true;
    for (bool count : {false, true}) {
        SelectQuery query(std::allocator_arg, Allocator(r), "Order");
        query.comment("Load cancellation fixture");
        request::QueryOptions options(std::allocator_arg, Allocator(r));
        if (count) {
            query.count("total");
            options.page_count_operation.emplace(
                QueryOperation::create(r, QueryOperationKind::NamedCount, "countAs"));
            options.page_count_operation->with_alias("total");
        }
        PurposedSelectQuery authorized(
            std::allocator_arg, Allocator(r), query, "Verify helper cleanup");
        auto& work = detail::execute_generated_list_query<cpp_dynamic_json::Order>(
            service, authorized, options);
        check(!work.poll(), "provider work remains pending through the generated result wrapper");
        work.cancel();
    }
    check(executor.cancelled == 2 && executor.child_wake == nullptr &&
              executor.requests.size() == 2 &&
              executor.requests.back().request_scope().operation()->method() == "countAs",
          "cancellation reaps both ordinary and derived-count work");
}
}

int main(int argc, char** argv) {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "one contract name is required");
        GlobalContext global;
        auto user_context = global.make_user_context();
        std::string_view name(argv[1]);
        if (name == "split") {
            split(*user_context);
        } else if (name == "metadata") {
            metadata(global, *user_context);
        } else if (name == "cancellation") {
            cancellation(*user_context);
        } else {
            auto& policy = initialize(*user_context);
            if (name == "named_count") {
                named_count(*user_context, policy);
            } else if (name == "scalar_aliases") {
                scalar_aliases(*user_context, policy);
            } else if (name == "scalar_execution") {
                scalar_execution(*user_context, policy);
            } else if (name == "grouped") {
                grouped(*user_context, policy);
            } else if (name == "relations") {
                relations(*user_context, policy);
            } else if (name == "facets") {
                facets(*user_context, policy);
            } else if (name == "denial") {
                denial(*user_context, policy);
            } else if (name == "pagination") {
                pagination(*user_context, policy);
            } else {
                throw std::invalid_argument("unknown contract");
            }
        }
        user_context.reset();
        check(global.live_user_bytes() == 0, "all helper state is reclaimed with its UserContext");
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
