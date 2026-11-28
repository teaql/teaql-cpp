#include "../../tests/support/joined_inheritance_8_2_0_fixture.hpp"
#include <iostream>

using namespace joined_inheritance;

namespace {
using Error = SqlExecutorError<MutationExecutorError>;
using Outcome = Result<MutationResult, Error>;

class CountingSchema final : public SchemaProvider {
public:
    explicit CountingSchema(unsigned& lookups) : lookups_(lookups) {}

    const EntityDescriptor* get_entity(std::string_view) const override {
        ++lookups_;
        return nullptr;
    }

private:
    unsigned& lookups_;
};

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

template <class Command>
MutationRequest request(Fixture& fixture, Command&& command) {
    return MutationRequest(std::allocator_arg,
                           Allocator(fixture.memory),
                           std::forward<Command>(command),
                           "Verify atomic joined persistence");
}

const Outcome& apply(Fixture& fixture,
                     MutationRequest mutation,
                     std::optional<Expr> guard = {},
                     bool commit = true) {
    const auto& opened = fixture.service.begin(fixture.memory).wait();
    check(opened.is_ok(), "Open an owning SQLite transaction");
    auto& transaction = opened.value().get();
    auto& work = guard ? opened.value().get_as<GuardedMutationExecutor<Error>>().mutate_guarded(
                             fixture.memory,
                             GuardedMutationRequest(std::allocator_arg,
                                                    Allocator(fixture.memory),
                                                    std::move(mutation),
                                                    std::move(*guard)))
                       : transaction.mutate(fixture.memory, std::move(mutation));
    const auto& result = work.wait();
    const auto& finished = result && commit ? transaction.commit(fixture.memory).wait()
                                            : transaction.rollback(fixture.memory).wait();
    check(finished.is_ok(), "Finish every transaction before reading its connection");
    return result;
}

const CompactRow& read(Fixture& fixture, std::int64_t id) {
    SelectQuery query(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name);
    query.filter(Expr::eq(fixture.memory, "id", id))
        .comment("Read joined state")
        .purpose("Verify persistence and rollback");
    const auto& result =
        fixture.service
            .query(fixture.memory,
                   QueryRequest(std::allocator_arg, Allocator(fixture.memory), query, false, false))
            .wait();
    check(result && result.value().rows.size() == 1, "Read one complete logical joined row");
    return result.value().rows[0];
}

std::int64_t version(const Outcome& result) {
    check(result && result.value().persisted_snapshot.has_value(),
          "A successful write has authoritative readback");
    return result.value().persisted_snapshot->fields.find("version")->second.try_i64().value();
}

void transaction() {
    GlobalContext global;
    const auto config = Json::parse(global.memory_resource(),
                                    "{\"depth\":2,\"columns\":\"legacy\",\"leaf_only\":true}");
    Fixture fixture(global, *config, "off");
    check(fixture.user_context->ensure_schema().wait().is_ok(), "Ensure the physical hierarchy");
    InsertCommand insert(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name);
    insert.value("id", 7)
        .value("version", 1)
        .value("name", "Original school")
        .value("campus", "NORTH")
        .value("specialty", "robotics");
    const auto& inserted = apply(fixture, request(fixture, std::move(insert)));
    if (!inserted) {
        throw std::runtime_error(std::string(inserted.error().to_string(fixture.memory)));
    }
    check(inserted.value().affected_rows == 1 && version(inserted) == 1 &&
              inserted.value().metadata.statements.size() == 3,
          "Insert each declaring table and return one logical result");
    for (const bool commit : {false, true}) {
        UpdateCommand update(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name, 7);
        update.expected_version(1).value("name", "Approved school").value("specialty", "mechanics");
        const auto& result = apply(fixture, request(fixture, std::move(update)), {}, commit);
        check(result && result.value().affected_rows == 1 && version(result) == 2,
              "Root and child updates share one optimistic version");
        const auto& row = read(fixture, 7);
        check(row.get("version")->try_i64() == (commit ? 2 : 1) &&
                  row.get("name")->try_text() == (commit ? "Approved school" : "Original school") &&
                  row.get("specialty")->try_text() == (commit ? "mechanics" : "robotics"),
              "Rollback restores the whole hierarchy, and the same version can be retried");
    }
}

void guards() {
    GlobalContext global;
    const auto config = Json::parse(global.memory_resource(), "{\"depth\":2}");
    Fixture fixture(global, *config, "off");
    unsigned lookups = 0;
    auto& schema = global.make_resource<CountingSchema>(lookups);
    auto& state = global.make<SqlExecutorState>();
    auto& dialect = global.make_resource<SqliteDialect>();
    auto& executor = global.make<SqlDataServiceExecutor<MutationExecutorError>>(
        dialect, fixture.provider, schema, state);
    const auto global_memory = global.memory_resource();
    InsertCommand invalid(std::allocator_arg, Allocator(global_memory), "Missing");
    invalid.value("id", 1);
    const auto& invalid_kind =
        executor
            .mutate_guarded(global_memory,
                            GuardedMutationRequest(
                                std::allocator_arg,
                                Allocator(global_memory),
                                MutationRequest(std::allocator_arg,
                                                Allocator(global_memory),
                                                std::move(invalid),
                                                "Reject the unsupported guarded command kind"),
                                Expr::eq(global_memory, "id", 1)))
            .wait();
    check(!invalid_kind && lookups == 0 &&
              invalid_kind.error()
                      .to_string(global_memory)
                      .find("supports update, delete, and recover only") != String::npos,
          "Unsupported guarded command kinds fail before metadata lookup");
    UpdateCommand missing(std::allocator_arg, Allocator(global_memory), "Missing", 1);
    missing.expected_version(1).value("name", "Missing metadata");
    const auto& unknown_entity =
        executor
            .mutate_guarded(
                global_memory,
                GuardedMutationRequest(std::allocator_arg,
                                       Allocator(global_memory),
                                       MutationRequest(std::allocator_arg,
                                                       Allocator(global_memory),
                                                       std::move(missing),
                                                       "Reject one missing guarded entity"),
                                       Expr::eq(global_memory, "id", 1)))
            .wait();
    check(
        !unknown_entity && lookups == 1,
        "A supported guarded command performs one metadata lookup before reporting its missing entity");
    check(fixture.user_context->ensure_schema().wait().is_ok(), "Ensure the joined guard fixture");
    fixture.seed();
    for (const bool allowed : {false, true}) {
        UpdateCommand update(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name, 3);
        update.expected_version(1).value("name", "Approved school");
        const auto& result =
            apply(fixture,
                  request(fixture, std::move(update)),
                  Expr::eq(fixture.memory, "campus", allowed ? "value" : "forbidden"));
        check(result && result.value().affected_rows == (allowed ? 1 : 0),
              "A first-statement guard controls the whole logical mutation");
    }
    UpdateCommand update(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name, 3);
    update.expected_version(2).value("campus", "SOUTH");
    const auto& rejected = apply(
        fixture, request(fixture, std::move(update)), Expr::eq(fixture.memory, "campus", "value"));
    check(!rejected && rejected.error().to_string(fixture.memory).find("could not be read back") !=
                           String::npos,
          "Changing a guard field fails authoritative readback");
    const auto& unchanged = read(fixture, 3);
    check(unchanged.get("version")->try_i64() == 2 &&
              unchanged.get("campus")->try_text() == "value",
          "Rollback restores root and child after a readback failure");
    UpdateCommand unowned(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name, 3);
    unowned.expected_version(2).value("name", "Must not execute");
    const auto& no_transaction =
        fixture.service
            .mutate_guarded(fixture.memory,
                            GuardedMutationRequest(std::allocator_arg,
                                                   Allocator(fixture.memory),
                                                   request(fixture, std::move(unowned)),
                                                   Expr::eq(fixture.memory, "campus", "value")))
            .wait();
    check(!no_transaction && no_transaction.error()
                                     .to_string(fixture.memory)
                                     .find("require an explicit transaction") != String::npos,
          "Readback capability does not authorize a multi-table transaction");
}

void recovery() {
    GlobalContext global;
    const auto config = Json::parse(global.memory_resource(), "{\"depth\":2}");
    Fixture fixture(global, *config, "off");
    check(fixture.user_context->ensure_schema().wait().is_ok(),
          "Ensure the joined recovery fixture");
    fixture.seed();
    DeleteCommand stale(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name, 3);
    stale.hard_delete().expected_version(99);
    const auto& rejected = apply(fixture, request(fixture, std::move(stale)));
    check(!rejected && rejected.error().to_string(fixture.memory).find("conflict at school_data") !=
                           String::npos,
          "Leaf-first deletion retains the final root version check");
    check(read(fixture, 3).get("version")->try_i64() == 1,
          "Root conflict restores every deleted descendant");
    DeleteCommand remove(std::allocator_arg, Allocator(fixture.memory), fixture.leaf().name, 3);
    remove.expected_version(1);
    const auto& removed = apply(fixture, request(fixture, std::move(remove)));
    check(removed && version(removed) == -2, "Soft delete stores the root tombstone only");
    RecoverCommand restore(std::allocator_arg,
                           Allocator(fixture.memory),
                           fixture.leaf().name,
                           Value(fixture.memory, 3),
                           -2);
    restore.value("name", "Recovered school").value("specialty", "recovered robotics");
    const auto& restored = apply(fixture, request(fixture, std::move(restore)));
    check(restored && version(restored) == 3 &&
              restored.value().metadata.operation == DataServiceOperation::Recover,
          "Recovery preserves its logical operation across physical child updates");
    check(read(fixture, 3).get("specialty")->try_text() == "recovered robotics",
          "Persist the recovered child scalar");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select one joined mutation contract");
        const std::string_view name(argv[1]);
        if (name == "transaction") {
            transaction();
        } else if (name == "guards") {
            guards();
        } else if (name == "recovery") {
            recovery();
        } else {
            throw std::invalid_argument("Unknown joined mutation contract");
        }
        std::cout << name << " passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
