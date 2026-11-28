#include "../../tests/support/statistical_execution_8_2_0_fixture.hpp"
#include <teaql/runtime/data_service.hpp>
#include <teaql/runtime/registry.hpp>
#include <teaql/core/request_debug.hpp>
#include <sqlite3.h>
#include <array>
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

struct NavigationPolicy final : RequestPolicy {
    using allocator_type = Allocator;
    mutable Vector<String> entities;
    bool deny_root = false, deny_kind = false;

    NavigationPolicy(std::allocator_arg_t, Allocator a) : entities(a.resource()) {}

    RuntimeHookResult
    enforce_select(Memory memory, const UserContext&, SelectQuery& selected) const override {
        check(selected.request_scope() != nullptr, "Customer Policy receives a real request scope");
        entities.emplace_back(selected.entity);
        if ((deny_root && selected.entity == "School") ||
            (deny_kind && selected.entity == "Kind")) {
            return RuntimeHookResult::err(
                memory, RuntimeError::policy(memory, "NAVIGATION_POPULATION_DENIED"));
        }
        return RuntimeHookResult::ok(memory, {});
    }
};

struct RuntimeFixture : ExecutionFixture {
    NavigationPolicy& policy;
    EntityDataService<Executor>& service;
    StatementCounter statements;

    explicit RuntimeFixture(UserContext& user_context)
        : ExecutionFixture(user_context), policy(user_context.make<NavigationPolicy>()),
          service(EntityDataService<Executor>::for_executor(
              user_context, "School", user_context, sql_executor)),
          statements(connection) {
        auto& metadata = user_context.make<InMemoryMetadataStore>();
        for (const auto& descriptor : descriptors) {
            metadata.register_entity(detail::clone_in(memory, descriptor));
        }
        user_context.set_metadata(user_context, metadata);
        user_context.set_request_policy(user_context, policy);
        user_context.set_sql_log_options(SqlLogOptions{.select = false, .mutation = false});
    }

    Expr member(std::optional<std::string_view> relation) {
        auto parent = query(memory, "Kind");
        parent.filter(Expr::eq(memory, "ordinal", std::int64_t{1}));
        return relation ? request::rollup_navigation_membership(
                              memory, *relation, "kind_id", *lookup("Kind"), parent)
                        : Expr::in_subquery(memory, "kind_id", *lookup("Kind"), parent, "id");
    }

    const detail::RelationRowsResult<Executor>& fetch(const SelectQuery& selected) {
        PurposedSelectQuery request(
            std::allocator_arg, Allocator(memory), selected, "Render governed navigation");
        return service.fetch_all(request).wait();
    }
};

void run(RuntimeFixture& fixture, std::string_view name) {
    auto memory = fixture.memory;
    auto selected = query(memory, "School");
    selected.comment("Review navigation and business membership").project("id").order_asc("id");
    auto navigation = fixture.member(name == "unrelated" ? "other" : "kind");
    if (name == "preserve_business") {
        auto business = fixture.member({});
        selected.filter(
            Expr::all_of(memory, std::array{std::move(navigation), std::move(business)}));
    } else {
        selected.filter(navigation);
    }
    if (name == "foreign_scope") {
        auto intent =
            QueryIntent::create(memory, "Load schools", "Render governed navigation").value();
        QueryRequest first(std::allocator_arg, Allocator(memory), selected, intent);
        QueryRequest foreign(std::allocator_arg, Allocator(memory), selected, intent);
        auto replacement = first.with_query(foreign.query);
        check(!replacement && fixture.statements.statements == 0 && fixture.policy.entities.empty(),
              "Navigation origin cannot override actual request invocation ownership");
        return;
    }
    if (name == "statistical_denial" || name == "invalid_metadata") {
        auto parent = query(memory, "Kind");
        parent.group_by("label").count("types");
        selected = fixture.source(parent);
        selected.comment("Review governed roll-up navigation").filter(navigation);
        if (name == "statistical_denial") {
            fixture.policy.deny_kind = true;
        } else {
            selected.object_group_bys[0].storage_field = "capacity";
        }
    }
    if (name == "deny_before" || name == "deny_after") {
        fixture.policy.deny_root = true;
    }
    if (name != "deny_before") {
        check(request::clear_rollup_navigation(selected, "kind", "id").is_ok(),
              "Valid Core navigation clearing succeeds");
    }
    auto original = selected.clone(memory);
    const auto& result = fixture.fetch(selected);
    check(selected == original,
          "Execution preserves the reusable cleared source and its business predicates");
    if (name == "deny_before" || name == "deny_after" || name == "statistical_denial" ||
        name == "invalid_metadata") {
        check(!result && fixture.statements.statements == 0,
              "Denied or invalid requests perform no protected SQL");
        if (name == "statistical_denial") {
            check(fixture.policy.entities.size() == 2 && fixture.policy.entities[1] == "Kind",
                  "Clearing navigation leaves the statistical population under its own Policy");
        } else {
            check(fixture.policy.entities.size() == 1 && fixture.policy.entities[0] == "School",
                  "Root Policy or metadata admission rejects before protected child execution");
        }
        return;
    }
    auto expected = name == "clear_navigation" ? std::size_t{5} : std::size_t{4};
    check(
        result && result.value().size() == expected && fixture.statements.statements == 1,
        "Physical SQLite rows distinguish retained business/foreign navigation from cleared navigation");
    check(!fixture.policy.entities.empty() && fixture.policy.entities[0] == "School",
          "Navigation creation and clearing never suppress customer root Policy");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    check(argc == 2, "Select one SQLite navigation scenario");
    GlobalContext global;
    auto user_context = global.make_user_context();
    RuntimeFixture fixture(*user_context);
    const std::string_view name(argv[1]);
    check(name == "preserve_business" || name == "clear_navigation" || name == "unrelated" ||
              name == "deny_before" || name == "deny_after" || name == "statistical_denial" ||
              name == "invalid_metadata" || name == "foreign_scope",
          "Unknown navigation scenario");
    run(fixture, name);
    std::cout << "SQLite navigation scenario passed: " << name << '\n';
}
