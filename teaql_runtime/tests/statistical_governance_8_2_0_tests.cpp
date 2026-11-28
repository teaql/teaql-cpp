#include "../../tests/support/statistical_execution_8_2_0_fixture.hpp"
#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/registry.hpp>
#include <sqlite3.h>
#include <iostream>

using namespace teaql;
using namespace statistical_fixture;

namespace {
struct StatementCounter {
    sqlite3* connection;
    std::size_t statements = 0;

    explicit StatementCounter(SqliteConnection& source) : connection(source.native_handle()) {
        sqlite3_trace_v2(
            connection,
            SQLITE_TRACE_STMT,
            [](unsigned, void* state, void*, void*) {
                ++static_cast<StatementCounter*>(state)->statements;
                return 0;
            },
            this);
    }

    ~StatementCounter() {
        sqlite3_trace_v2(connection, 0, nullptr, nullptr);
    }
};

struct LayerPolicy final : RequestPolicy {
    using allocator_type = Allocator;
    Memory memory;
    mutable Vector<QueryRequestScope> scopes;
    mutable Vector<String> names;
    bool restrict_kind = false, deny_platform = false, rewrite_kind = false, add_platform = false;

    LayerPolicy(std::allocator_arg_t, Allocator a)
        : memory(a.resource()), scopes(memory), names(memory) {}

    RuntimeHookResult
    enforce_select(Memory destination, const UserContext&, SelectQuery& selected) const override {
        check(selected.request_scope() != nullptr,
              "Policy always sees an execution-owned request scope");
        scopes.emplace_back(*selected.request_scope());
        names.emplace_back(selected.entity);
        if (selected.entity == "Kind" && restrict_kind) {
            selected.and_filter(Expr::eq(destination, "ordinal", 1));
        }
        if (selected.entity == "Kind" && add_platform) {
            auto platform = query(destination, "Platform");
            platform.group_by("name").count("platforms");
            selected.group_by("platform_id").object_group_by("platform", "platform_id", platform);
        }
        if (selected.entity == "Kind" && rewrite_kind) {
            selected.entity = "Platform";
        }
        if (selected.entity == "Platform" && deny_platform) {
            return RuntimeHookResult::err(
                destination, RuntimeError::policy(destination, "STATISTICS_PLATFORM_DENIED"));
        }
        return RuntimeHookResult::ok(destination, {});
    }
};

struct RuntimeFixture : ExecutionFixture {
    UserContext& user_context;
    InMemoryMetadataStore& metadata;
    LayerPolicy& policy;
    EntityDataService<Executor>& service;
    StatementCounter statements;

    explicit RuntimeFixture(UserContext& user_context)
        : ExecutionFixture(user_context), user_context(user_context),
          metadata(user_context.make<InMemoryMetadataStore>()),
          policy(user_context.make<LayerPolicy>()),
          service(EntityDataService<Executor>::for_executor(
              user_context, "School", user_context, sql_executor)),
          statements(connection) {
        for (const auto& descriptor : descriptors) {
            metadata.register_entity(detail::clone_in(memory, descriptor));
        }
        user_context.set_metadata(user_context, metadata);
        user_context.set_request_policy(user_context, policy);
        user_context.set_sql_log_options(SqlLogOptions{.select = false, .mutation = false});
    }

    SelectQuery grouped(bool multihop = false) const {
        auto parent = query(memory, "Kind");
        parent.count("types").sum("ordinal", "ranks");
        if (multihop) {
            auto platform = query(memory, "Platform");
            platform.group_by("name").count("platforms");
            parent.group_by("platform_id").object_group_by("platform", "platform_id", platform);
        } else {
            parent.group_by("label");
        }
        auto result = source(parent);
        result.comment("Observe governed statistics");
        return result;
    }

    const detail::RelationRowsResult<Executor>& fetch(const SelectQuery& source) {
        PurposedSelectQuery request(
            std::allocator_arg, Allocator(memory), source, "Render the statistics dashboard");
        return service.fetch_all(request).wait();
    }
};

void rows_and_scopes(RuntimeFixture& fixture) {
    fixture.policy.restrict_kind = true;
    auto source = fixture.grouped();
    auto original = source.clone(fixture.memory);
    auto& result = fixture.fetch(source);
    check(result && result.value().size() == 1 &&
              field(result.value()[0], "schools").try_i64() == 4 &&
              nested(result.value()[0], "kind", "types").try_i64() == 1,
          "statistical SQL consumes every authorized population at its owner grain");
    check(
        fixture.statements.statements == 1 && fixture.policy.names.size() == 2 &&
            fixture.policy.names[0] == "School" && fixture.policy.names[1] == "Kind" &&
            source == original,
        "one combined SQL statement follows root/parent Policy without mutating the reusable source");
    const auto& root = fixture.policy.scopes[0];
    const auto& child = fixture.policy.scopes[1];
    check(
        !root.parent_request() && child.parent_request() && child.parent_request()->operation() &&
            child.parent_request()->operation()->kind() == QueryOperationKind::Aggregate &&
            child.parent_request()->operation()->relation() == "kind" &&
            child.root_request() == root && child.comment() == "load Kind" &&
            child.purpose() == "Render the statistics dashboard",
        "Policy sees exact root, operation and local request ownership even with logging disabled");
}

void native_operation(RuntimeFixture& fixture) {
    auto source = fixture.grouped();
    source.object_group_bys[0].query.comment("Group visible kinds");
    auto operation =
        QueryOperation::create(fixture.memory, QueryOperationKind::Aggregate, "rollUpToKind");
    operation.with_relation("kind");
    source.object_group_bys[0].with_operation(operation);
    auto& result = fixture.fetch(source);
    check(result && fixture.policy.scopes.size() == 2,
          "native operation descriptions survive the statistical query boundary");
    const auto& child = fixture.policy.scopes[1];
    check(child.comment() == "Group visible kinds" &&
              child.parent_request()->comment() == "rollUpToKind()" &&
              child.parent_request()->operation()->method() == "rollUpToKind",
          "local comments and generator-supplied operation identifiers keep separate headers");
}

void deny_before_sql(RuntimeFixture& fixture) {
    fixture.policy.deny_platform = true;
    auto& result = fixture.fetch(fixture.grouped(true));
    check(!result && fixture.policy.names.size() == 3 &&
              fixture.policy.names.back() == "Platform" && fixture.statements.statements == 0,
          "deepest population denial prevents all protected SQL");
}

void rewrite(RuntimeFixture& fixture) {
    fixture.policy.rewrite_kind = true;
    auto& result = fixture.fetch(fixture.grouped());
    check(!result && fixture.policy.names.size() == 2 && fixture.statements.statements == 0,
          "Policy cannot redirect a validated statistical relation to a different entity");
}

void introduced_path(RuntimeFixture& fixture) {
    fixture.policy.add_platform = true;
    fixture.policy.deny_platform = true;
    auto& result = fixture.fetch(fixture.grouped());
    check(!result && fixture.policy.names.size() == 3 &&
              fixture.policy.names.back() == "Platform" && fixture.statements.statements == 0,
          "paths introduced by a Policy receive bounded recursive preparation before SQL");
}

SelectQuery membership(RuntimeFixture& fixture) {
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("id");
    auto population = fixture.source(parent);
    population.having(Expr::gt(fixture.memory, "schools", 2));
    auto source = query(fixture.memory, "Kind");
    source.project("id").filter(
        Expr::in_subquery(fixture.memory, "id", *fixture.lookup("School"), population, "kind.id"));
    source.comment("Observe governed eligibility");
    return source;
}

void nested_membership(RuntimeFixture& fixture, bool stream) {
    auto source = membership(fixture);
    auto& service = EntityDataService<Executor>::for_executor(
        fixture.user_context, "Kind", fixture.user_context, fixture.sql_executor);
    PurposedSelectQuery request(
        std::allocator_arg, Allocator(fixture.memory), source, "Render the statistics dashboard");
    if (stream) {
        auto& started = service.fetch_stream(request).wait();
        check(started.is_ok(), "governed membership opens its entity stream");
        auto& cursor = started.value().get();
        auto* item = cursor.wait_next();
        check(item && *item && item->value().rows.size() == 1 &&
                  field(item->value().rows[0], "id").try_i64() == 1001 && !cursor.wait_next(),
              "stream preserves ordinary entity labels after authorized statistical membership");
    } else {
        const auto& result = service.fetch_all(request).wait();
        check(result && result.value().size() == 1 &&
                  field(result.value()[0], "id").try_i64() == 1001,
              "ordinary outer rows use a completed authorized statistical population");
    }
    check(fixture.policy.scopes.size() == 3 && fixture.policy.names[0] == "Kind" &&
              fixture.policy.names[1] == "School" && fixture.policy.names[2] == "Kind" &&
              fixture.policy.scopes[1].root_request() == fixture.policy.scopes[0] &&
              fixture.policy.scopes[2].root_request() == fixture.policy.scopes[0] &&
              fixture.statements.statements == 1,
          "membership and each parent population are prepared once before one physical statement");
}

void incompatible(RuntimeFixture& fixture) {
    auto source = fixture.grouped();
    source.relation("kind");
    auto& result = fixture.fetch(source);
    check(!result && fixture.policy.names.size() == 1 && fixture.statements.statements == 0,
          "entity-row enhancement cannot be silently combined with statistical DTO execution");
}

void metadata_and_limits(RuntimeFixture& fixture) {
    auto source = fixture.grouped();
    auto descriptor = detail::clone_in(fixture.memory, *fixture.lookup("Kind"));
    descriptor.data_service.emplace("external", fixture.memory);
    fixture.metadata.register_entity(std::move(descriptor));
    auto& routed = fixture.fetch(source);
    check(!routed && fixture.policy.names.size() == 1 && fixture.statements.statements == 0,
          "cross-route statistical parents are rejected before parent Policy and SQL");
    auto local_descriptor = detail::clone_in(fixture.memory, *fixture.lookup("Kind"));
    local_descriptor.relation("parent", "Kind").local("id");
    fixture.metadata.register_entity(std::move(local_descriptor));
    fixture.policy.names.clear();
    fixture.policy.scopes.clear();
    source.object_group_bys[0].storage_field = "capacity";
    auto& mismatch = fixture.fetch(source);
    check(!mismatch && fixture.policy.names.size() == 1 && fixture.statements.statements == 0,
          "statistical relation storage keys must match trusted metadata before child admission");
    auto parent = query(fixture.memory, "Kind");
    parent.group_by("id");
    for (unsigned index = 0; index < 64; ++index) {
        auto next = query(fixture.memory, "Kind");
        next.group_by("id").object_group_by("parent", "id", parent);
        parent = std::move(next);
    }
    auto deep = fixture.source(parent);
    deep.comment("Bound recursive statistical preparation");
    fixture.policy.names.clear();
    fixture.policy.scopes.clear();
    auto& limited = fixture.fetch(deep);
    check(!limited && fixture.policy.scopes.size() == 64 && fixture.statements.statements == 0,
          "one preparation budget bounds root and all hook-expanded population layers");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    try {
        check(argc == 2, "select one statistical governance contract");
        RuntimeFixture fixture(*user_context);
        const std::string_view name(argv[1]);
        if (name == "rows_scopes") {
            rows_and_scopes(fixture);
        } else if (name == "native_operation") {
            native_operation(fixture);
        } else if (name == "denial") {
            deny_before_sql(fixture);
        } else if (name == "rewrite") {
            rewrite(fixture);
        } else if (name == "introduced_path") {
            introduced_path(fixture);
        } else if (name == "membership") {
            nested_membership(fixture, false);
        } else if (name == "stream") {
            nested_membership(fixture, true);
        } else if (name == "incompatible") {
            incompatible(fixture);
        } else if (name == "metadata_limits") {
            metadata_and_limits(fixture);
        } else {
            throw std::runtime_error("unknown statistical governance contract");
        }
        std::cout << name << " passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
