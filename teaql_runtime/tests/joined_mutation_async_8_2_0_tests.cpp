#include "../../tests/support/joined_mutation_async_8_2_0_fixture.hpp"
#include <iostream>
#include <thread>
#include <cstdlib>
#include <filesystem>

using namespace joined_mutation_async;

namespace {
enum class Action { Resume, Cancel, CancelTransaction, Close, Fail, Throw, ThrowingSink };

class OwnedDirectory {
public:
    OwnedDirectory()
        : previous_(std::filesystem::current_path()),
          path_((std::filesystem::temp_directory_path() / "teaql_joined_async_XXXXXX").string()) {
        if (!::mkdtemp(path_.data())) {
            throw std::runtime_error("Cannot create the owned asynchronous fixture directory");
        }
        std::cout << "owned_fixture_directory=" << path_ << '\n' << std::flush;
        try {
            std::filesystem::current_path(path_);
        } catch (...) {
            std::error_code error;
            std::filesystem::remove_all(path_, error);
            throw;
        }
    }

    ~OwnedDirectory() {
        std::error_code error;
        std::filesystem::current_path(previous_, error);
        std::filesystem::remove_all(path_, error);
    }

    std::uintmax_t close() {
        std::uintmax_t removed_bytes = 0;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(path_)) {
            if (entry.is_regular_file()) {
                removed_bytes += entry.file_size();
            }
        }
        std::filesystem::current_path(previous_);
        std::filesystem::remove_all(path_);
        check(!std::filesystem::exists(path_),
              "Remove owned fixture logs after native work has stopped");
        return removed_bytes;
    }

private:
    std::filesystem::path previous_;
    std::string path_;
};

template <class Function>
void rejects_pending(Function&& function) {
    bool rejected = false;
    try {
        function();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    check(rejected, "An outstanding mutation prevents transaction consumption");
}

unsigned busy_statements(SqliteConnection& connection) {
    unsigned count = 0;
    for (auto* statement = sqlite3_next_stmt(connection.native_handle(), nullptr); statement;
         statement = sqlite3_next_stmt(connection.native_handle(), statement)) {
        count += sqlite3_stmt_busy(statement) != 0;
    }
    return count;
}

void scenario(Action action, std::string_view kind, bool guarded, Stop stop, bool after) {
    GlobalContext global;
    const auto config = Json::parse(
        global.memory_resource(),
        "{\"depth\":2,\"columns\":\"legacy\",\"leaf_only\":true,\"root_policy\":\"mask\",\"child_policy\":\"mask\"}");
    auto& controls = global.make_resource<Controls>(stop, after);
    auto& events = global.make<Vector<ExecutionMetadata>>();
    Fixture fixture(global, *config, "off");
    prepare(fixture, kind);
    auto& before = global.make<DatabaseState>(physical_state(
        global.memory_resource(), fixture.dialect, fixture.provider, fixture.models));
    auto& transaction = begin(fixture, controls);
    const auto memory = fixture.memory;
    ExecutionObserver observer(
        std::allocator_arg, Allocator(memory), [&](ExecutionMetadata metadata) {
            check(controls.active == 0, "Native operation cleanup precedes diagnostic delivery");
            check(metadata.memory_resource() == memory,
                  "Physical metadata belongs to its initiating Context");
            events.emplace_back(metadata);
            if (action == Action::ThrowingSink) {
                throw std::runtime_error("injected diagnostic sink failure");
            }
        });
    // GuardedMutationRequest copies its borrowed input. Destroy the owning
    // stack request before any later explicit Context close.
    auto& work = [&]() -> DataServiceOperationResult<MutationResult, Error>& {
        auto request = mutation(fixture, kind);
        if (guarded) {
            return transaction.mutate_guarded_observed(
                memory,
                GuardedMutationRequest(
                    std::allocator_arg, Allocator(memory), request, Expr::eq(memory, "id", 3)),
                observer);
        }
        return transaction.mutate_observed(memory, std::move(request), observer);
    }();
    check(!work.poll(), "The logical mutation suspends at the selected physical boundary");
    const auto prior_writes = stop == Stop::Readback ? 3u : controls.target() - (after ? 0u : 1u);
    check(controls.writes == prior_writes &&
              controls.reads == unsigned(stop == Stop::Readback && after),
          "The gate follows actual SQLite execution without skipping or repeating statements");
    check(controls.active == 1 && events.empty(),
          "One suspended child retains an unflushed failure journal");
    const auto ticket = work.wake_signal().ticket();
    controls.signal.notify();
    check(work.wake_signal().ticket() != ticket,
          "Native wake reaches the suspended logical mutation");
    rejects_pending([&] {
        transaction.commit(memory);
    });
    rejects_pending([&] {
        transaction.rollback(memory);
    });
    check(!transaction.consumed(), "Rejected terminal calls preserve transaction ownership");

    auto next_user_context = global.make_user_context();
    const auto next_memory = next_user_context->memory_resource();
    auto& queued_query = next_user_context->make<CompiledQuery>();
    queued_query.sql = "SELECT 1 AS ready";
    auto& queued = fixture.provider.fetch_all_compact_sql(next_memory, queued_query);
    check(!queued.poll(), "A different Context waits for the current native transaction");

    const bool completed = action == Action::Resume;
    if (completed) {
        controls.released = true;
        controls.signal.notify();
        const auto& result = work.wait();
        check(result && result.value().affected_rows == 1 && controls.writes == 3,
              "Resumption completes exactly one logical mutation and each physical write once");
        check(result.value().persisted_snapshot.has_value() == (kind != "delete") &&
                  controls.reads == unsigned(kind != "delete"),
              "Only a persisted result receives one authoritative readback");
        check(transaction.commit(memory).wait().is_ok(), "Commit the resumed logical mutation");
        check(events.empty(),
              "Successful metadata returns through the result without duplicate journal delivery");
    } else if (action == Action::Fail || action == Action::Throw) {
        controls.completion = action == Action::Fail ? Completion::Error : Completion::Exception;
        controls.released = true;
        controls.signal.notify();
        if (action == Action::Fail) {
            const auto& result = work.wait();
            check(!result && result.error().kind() == Error::Kind::Transport &&
                      result.error().transport_error().kind() == NativeError::Kind::Lock,
                  "A typed child failure retains the SQL/provider error boundary");
        } else {
            bool rejected = false;
            try {
                work.wait();
            } catch (const std::runtime_error& error) {
                rejected = std::string_view(error.what()) == "injected joined native exception";
            }
            check(rejected && work.status() == AsyncStatus::Failed,
                  "A child exception closes pending operations and retains the original failure");
        }
        check(transaction.rollback(memory).wait().is_ok(),
              "Roll back earlier physical writes after failure");
    } else if (action == Action::CancelTransaction) {
        transaction.cancel();
        transaction.cancel();
        check(transaction.consumed() && work.status() == AsyncStatus::Cancelled,
              "Transaction cancellation consumes its borrow and cancels its pending mutation");
    } else if (action == Action::Close) {
        fixture.user_context->close();
    } else {
        work.cancel();
        work.cancel();
        check(work.status() == AsyncStatus::Cancelled,
              "Explicit cancellation is terminal and idempotent");
        check(transaction.rollback(memory).wait().is_ok(),
              "Cancel the mutation before explicitly rolling back");
    }

    check(controls.active == 0 && controls.created == controls.completed + controls.cancelled,
          "Every created child has exactly one terminal cleanup");
    check(controls.cancelled ==
              unsigned(action == Action::Cancel || action == Action::CancelTransaction ||
                       action == Action::Close || action == Action::Throw ||
                       action == Action::ThrowingSink),
          "Only the suspended child is cancelled; typed failure follows normal completion");
    if (!completed) {
        const auto expected_events = stop == Stop::Readback ? 4u : controls.target();
        check(events.size() == expected_events,
              "Flush prior successes and the final exceptional statement once");
        for (std::size_t i = 0; i < events.size(); ++i) {
            const auto expected = i + 1 < events.size() ? SqlExecutionOutcome::Success
                                  : action == Action::Fail || action == Action::Throw
                                      ? SqlExecutionOutcome::Failure
                                      : SqlExecutionOutcome::Cancelled;
            check(events[i].sql_log.execution_outcome == expected,
                  "Preserve exceptional physical statement order");
        }
    }
    check(sqlite3_get_autocommit(fixture.connection.native_handle()) != 0 &&
              busy_statements(fixture.connection) == 0,
          "Completion or cancellation releases the native transaction and every busy statement");
    const auto* ready = queued.poll();
    check(ready && ready->is_ok() && ready->value().size() == 1,
          "Release and wake a different Context's queued SQLite operation");
    if (action != Action::Close) {
        const auto detached = work.wake_signal().ticket();
        controls.signal.notify();
        check(work.wake_signal().ticket() == detached,
              "Terminal cleanup detaches the native wake source");
        fixture.user_context->close();
    }
    check(fixture.user_context->allocation_stats().live_blocks == 0 &&
              fixture.user_context->allocation_stats().live_objects == 0 &&
              controls.destroyed_while_active == 0,
          "Quiesce every child before destroying objects and returning all Context blocks");
    const auto count = events.size();
    std::jthread notification([&] {
        controls.signal.notify();
    });
    notification.join();
    check(events.size() == count,
          "Late native notification cannot retain or reenter the closed Context");
    for (const auto& metadata : events) {
        check(metadata.memory_resource() == global.memory_resource() &&
                  metadata.parameterized_query.has_value(),
              "Explicit Global copies retain complete diagnostic data after User close");
        check(metadata.comment == "Persist root_private / child_private / credential_private" &&
                  !metadata.trace_chain.empty(),
              "Retain the original logical intent and typed trace");
        if (kind != "delete") {
            Vector<String> secrets(global.memory_resource());
            metadata.sql_log.intent_redactions.extend_secrets(false, secrets);
            for (const auto canary : {"root_private", "child_private", "credential_private"}) {
                check(
                    std::any_of(secrets.begin(),
                                secrets.end(),
                                [&](const auto& value) {
                                    return value == canary;
                                }),
                    "Exceptional diagnostics retain complete logical privacy after Context close");
            }
        }
    }
    inspect(global, fixture.provider, *config, kind, completed, before);
}

unsigned matrix(Action action) {
    unsigned count = 0;
    for (const auto kind : {"insert", "update", "recover", "delete"}) {
        for (const bool guarded : {false, true}) {
            if (guarded && std::string_view(kind) == "insert") {
                continue;
            }
            for (const auto stop :
                 {Stop::FirstWrite, Stop::MiddleWrite, Stop::LastWrite, Stop::Readback}) {
                if (stop == Stop::Readback && std::string_view(kind) == "delete") {
                    continue;
                }
                for (const bool after : {false, true}) {
                    scenario(action, kind, guarded, stop, after);
                    ++count;
                }
            }
        }
    }
    return count;
}

unsigned native_waiter() {
    unsigned count = 0;
    for (const auto action : {Action::Resume, Action::CancelTransaction, Action::Close}) {
        GlobalContext global;
        const auto config = Json::parse(global.memory_resource(),
                                        "{\"depth\":2,\"columns\":\"legacy\",\"leaf_only\":true}");
        auto& events = global.make<Vector<ExecutionMetadata>>();
        Fixture fixture(global, *config, "off");
        prepare(fixture, "update");
        auto& before = global.make<DatabaseState>(physical_state(
            global.memory_resource(), fixture.dialect, fixture.provider, fixture.models));
        const auto memory = fixture.memory;
        const auto& opened = fixture.provider.begin_sql(memory).wait();
        check(opened.is_ok(), "Open the actual native cursor transaction");
        auto& native = opened.value().get();
        auto& transaction = fixture.user_context->make<SqlDataServiceTransaction<NativeError>>(
            fixture.dialect, native, fixture.service.schema_provider, fixture.service.state);
        auto* streaming = dynamic_cast<StreamingSqlTransport<NativeError>*>(&native);
        check(streaming != nullptr, "The real SQLite transaction supports native cursors");
        CompiledQuery query(std::allocator_arg, Allocator(memory));
        query.sql = "SELECT \"Legacy ID\" FROM school_data ORDER BY \"Legacy ID\"";
        auto& stream = streaming->stream_sql(memory, std::move(query), 1);
        const auto* chunk = stream.wait_next();
        check(chunk && chunk->is_ok() && chunk->value().rows.size() == 1 &&
                  busy_statements(fixture.connection) == 1,
              "A partially consumed native cursor retains a real busy SQLite statement");
        ExecutionObserver observer(
            std::allocator_arg, Allocator(memory), [&](ExecutionMetadata metadata) {
                events.emplace_back(metadata);
            });
        auto& work = transaction.mutate_observed(memory, mutation(fixture, "update"), observer);
        check(!work.poll(), "An inherited mutation genuinely waits on the native connection lease");
        auto next_user_context = global.make_user_context();
        auto& queued_query = next_user_context->make<CompiledQuery>();
        queued_query.sql = "SELECT 1 AS ready";
        auto& queued = fixture.provider.fetch_all_compact_sql(next_user_context->memory_resource(),
                                                              queued_query);
        check(!queued.poll(), "An independent Context waits behind the same actual native lease");
        const auto ticket = queued.wake_signal().ticket();
        if (action == Action::Resume) {
            stream.cancel();
            const auto& result = work.wait();
            check(result && result.value().affected_rows == 1,
                  "Releasing the cursor resumes inherited writes");
            check(transaction.commit(memory).wait().is_ok(),
                  "Commit after the actual native wait completes");
            check(events.empty(), "Successful native wait has no fallback diagnostic delivery");
        } else if (action == Action::CancelTransaction) {
            transaction.cancel();
            check(work.status() == AsyncStatus::Cancelled &&
                      stream.status() == StreamStatus::Cancelled,
                  "Cancellation joins the waiting mutation and the active native cursor");
        } else {
            fixture.user_context->close();
        }
        check(sqlite3_get_autocommit(fixture.connection.native_handle()) &&
                  busy_statements(fixture.connection) == 0,
              "Native completion or Context close releases both the transaction and actual cursor");
        check(queued.wake_signal().ticket() != ticket,
              "Native cleanup wakes the waiting independent Context");
        const auto* ready = queued.poll();
        check(ready && ready->is_ok(), "The next Context can use the connection immediately");
        if (action != Action::Close) {
            fixture.user_context->close();
        }
        if (action != Action::Resume) {
            check(
                events.size() == 1 &&
                    events[0].sql_log.execution_outcome == SqlExecutionOutcome::Cancelled &&
                    events[0].memory_resource() == global.memory_resource(),
                "Retain exactly one explicitly copied cancellation diagnostic after native cleanup");
        }
        check(fixture.user_context->allocation_stats().live_blocks == 0 &&
                  fixture.user_context->allocation_stats().live_objects == 0,
              "Actual cursor cleanup precedes complete Context memory reclamation");
        inspect(global, fixture.provider, *config, "update", action == Action::Resume, before);
        ++count;
    }
    return count;
}

unsigned unpolled() {
    unsigned count = 0;
    for (const auto kind : {"insert", "update", "recover", "delete"}) {
        GlobalContext global;
        const auto config =
            Json::parse(global.memory_resource(), "{\"depth\":2,\"columns\":\"legacy\"}");
        auto& controls = global.make_resource<Controls>(Stop::MiddleWrite, false);
        Fixture fixture(global, *config, "off");
        prepare(fixture, kind);
        auto& before = global.make<DatabaseState>(physical_state(
            global.memory_resource(), fixture.dialect, fixture.provider, fixture.models));
        auto& transaction = begin(fixture, controls);
        auto& work = transaction.mutate(fixture.memory, mutation(fixture, kind));
        check(controls.created == 0, "Constructing a mutation performs no child SQL");
        rejects_pending([&] {
            transaction.commit(fixture.memory);
        });
        auto next_user_context = global.make_user_context();
        bool rejected = false;
        try {
            transaction.mutate(next_user_context->memory_resource(), mutation(fixture, kind));
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        check(rejected && controls.created == 0,
              "Reject foreign allocation before planning or executing a child");
        work.cancel();
        check(transaction.rollback(fixture.memory).wait().is_ok(),
              "Release an unpolled mutation before rollback");
        check(controls.created == 0 && controls.writes == 0 && controls.reads == 0,
              "Unpolled cancellation neither executes nor invents physical statement diagnostics");
        inspect(global, fixture.provider, *config, kind, false, before);
        ++count;
    }
    return count;
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select an inherited asynchronous lifecycle contract");
        OwnedDirectory owned_directory;
        const std::string_view name(argv[1]);
        unsigned count = 0;
        if (name == "unpolled") {
            count = unpolled();
        } else if (name == "native_waiter") {
            count = native_waiter();
        } else if (name == "resume") {
            count = matrix(Action::Resume);
        } else if (name == "cancel") {
            count = matrix(Action::Cancel);
        } else if (name == "transaction_cancel") {
            count = matrix(Action::CancelTransaction);
        } else if (name == "context_close") {
            count = matrix(Action::Close);
        } else if (name == "failure") {
            count = matrix(Action::Fail);
        } else if (name == "exception") {
            count = matrix(Action::Throw);
        } else if (name == "throwing_sink") {
            count = matrix(Action::ThrowingSink);
        } else {
            throw std::invalid_argument("Unknown inherited asynchronous lifecycle contract");
        }
        const auto removed_bytes = owned_directory.close();
        std::cout << name << " passed " << count << " scenarios; removed " << removed_bytes
                  << " owned log bytes\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
