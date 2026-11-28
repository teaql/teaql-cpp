#pragma once
#include "joined_inheritance_8_2_0_fixture.hpp"

namespace joined_mutation_async {
using namespace joined_inheritance;
using NativeError = MutationExecutorError;
using Error = SqlExecutorError<NativeError>;
using Outcome = Result<MutationResult, Error>;

inline void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

enum class Stop { FirstWrite, MiddleWrite, LastWrite, Readback };
enum class Completion { Ready, Error, Exception };

struct Controls {
    Stop stop;
    bool after;
    Completion completion = Completion::Ready;
    bool released = false;
    unsigned created = 0;
    unsigned active = 0;
    unsigned completed = 0;
    unsigned cancelled = 0;
    unsigned writes = 0;
    unsigned reads = 0;
    unsigned destroyed_while_active = 0;
    WakeSignal signal;

    Controls(Stop stop, bool after) : stop(stop), after(after) {}

    unsigned target() const {
        return stop == Stop::FirstWrite ? 1 : stop == Stop::MiddleWrite ? 2 : 3;
    }
};

// All calls still go through the real native SQLite transaction. The only
// injected behavior is suspension/failure at a physical boundary.
class PausedTransaction final : public SqlTransportTransaction<NativeError> {
public:
    using allocator_type = Allocator;

    PausedTransaction(std::allocator_arg_t,
                      Allocator a,
                      SqlTransportTransaction<NativeError>& inner,
                      Controls& controls)
        : SqlTransportTransaction<NativeError>(a.resource()), inner_(inner), controls_(controls) {}

    template <class T>
    class Call {
    public:
        using allocator_type = Allocator;
        using Output = Result<T, NativeError>;

        Call(std::allocator_arg_t,
             Allocator a,
             PausedTransaction& owner,
             const CompiledQuery& query,
             unsigned index)
            : memory_(a.resource()), owner_(owner), query_(std::allocator_arg, a, query),
              selected_(std::same_as<T, std::uint64_t> ? owner.controls_.stop != Stop::Readback &&
                                                             index == owner.controls_.target()
                                                       : owner.controls_.stop == Stop::Readback) {
            ++owner_.controls_.created;
            ++owner_.controls_.active;
        }

        std::optional<Output> poll(WakeSignal& wake) {
            if (selected_) {
                external_.attach(owner_.controls_.signal, wake);
                if (!owner_.controls_.after && !owner_.controls_.released) {
                    return {};
                }
                if (!owner_.controls_.after) {
                    if (auto failure = injected()) {
                        return failure;
                    }
                }
            }
            if (!native_) {
                if constexpr (std::same_as<T, std::uint64_t>) {
                    native_ = &owner_.inner_.execute_sql(memory_, query_);
                } else {
                    native_ = &owner_.inner_.fetch_all_compact_sql(memory_, query_);
                }
            }
            if (!value_) {
                forwarding_.attach(native_->wake_signal(), wake);
                const auto* result = native_->poll();
                if (!result) {
                    return {};
                }
                forwarding_.reset();
                value_.emplace(detail::clone_in(memory_, *result));
                if (*result) {
                    if constexpr (std::same_as<T, std::uint64_t>) {
                        ++owner_.controls_.writes;
                    } else {
                        ++owner_.controls_.reads;
                    }
                }
            }
            if (selected_ && owner_.controls_.after) {
                if (!owner_.controls_.released) {
                    return {};
                }
                if (auto failure = injected()) {
                    return failure;
                }
            }
            return std::move(*value_);
        }

        void finish_and_wait() noexcept {
            stop(false);
        }

        void cancel_and_wait() noexcept {
            stop(true);
        }

    private:
        std::optional<Output> injected() {
            if (owner_.controls_.completion == Completion::Exception) {
                throw std::runtime_error("injected joined native exception");
            }
            if (owner_.controls_.completion == Completion::Error) {
                return Output::err(memory_,
                                   NativeError::lock(memory_, "injected joined native failure"));
            }
            return {};
        }

        void stop(bool cancelled) noexcept {
            if (stopped_) {
                return;
            }
            if (native_) {
                native_->cancel();
            }
            forwarding_.reset();
            external_.reset();
            native_ = nullptr;
            stopped_ = true;
            --owner_.controls_.active;
            if (cancelled) {
                ++owner_.controls_.cancelled;
            } else {
                ++owner_.controls_.completed;
            }
        }

        Memory memory_;
        PausedTransaction& owner_;
        CompiledQuery query_;
        bool selected_;
        bool stopped_ = false;
        DataServiceOperationResult<T, NativeError>* native_ = nullptr;
        std::optional<Output> value_;
        WakeSignal::Forward forwarding_;
        WakeSignal::Forward external_;
    };

protected:
    TransactionResourceScope do_bind_transaction_resources(Memory memory) override {
        return inner_.bind_transaction_resources(memory);
    }

    DataServiceOperationResult<Rows, NativeError>&
    fetch_all_compact_sql_transaction(Memory memory, const CompiledQuery& query) override {
        return make_operation<Result<Rows, NativeError>, Call<Rows>>(
            memory, *this, query, ++read_index_);
    }

    DataServiceOperationResult<std::uint64_t, NativeError>&
    execute_sql_transaction(Memory memory, const CompiledQuery& query) override {
        return make_operation<Result<std::uint64_t, NativeError>, Call<std::uint64_t>>(
            memory, *this, query, ++write_index_);
    }

    DataServiceOperationResult<std::monostate, NativeError>&
    commit_sql_transaction(Memory memory) override {
        return inner_.commit_sql(memory);
    }

    DataServiceOperationResult<std::monostate, NativeError>&
    rollback_sql_transaction(Memory memory) override {
        return inner_.rollback_sql(memory);
    }

    void cancel_sql_transaction() noexcept override {
        inner_.cancel_sql();
    }

private:
    SqlTransportTransaction<NativeError>& inner_;
    Controls& controls_;
    unsigned write_index_ = 0;
    unsigned read_index_ = 0;
};

struct ReclamationProbe {
    Controls& controls;

    explicit ReclamationProbe(Controls& controls) : controls(controls) {}

    ~ReclamationProbe() {
        if (controls.active) {
            ++controls.destroyed_while_active;
        }
    }
};

inline SqlDataServiceTransaction<NativeError>& begin(Fixture& fixture, Controls& controls) {
    const auto& opened = fixture.provider.begin_sql(fixture.memory).wait();
    check(opened.is_ok(), "Open a real SQLite transaction");
    auto& paused =
        fixture.user_context->make_resource<PausedTransaction>(opened.value().get(), controls);
    fixture.user_context->make_resource<ReclamationProbe>(controls);
    return fixture.user_context->make<SqlDataServiceTransaction<NativeError>>(
        fixture.dialect, paused, fixture.service.schema_provider, fixture.service.state);
}

inline MutationRequest mutation(Fixture& fixture, std::string_view kind) {
    const auto memory = fixture.memory;
    const auto wrap = [&](auto&& value) {
        return MutationRequest(std::allocator_arg,
                               Allocator(memory),
                               std::forward<decltype(value)>(value),
                               "Persist root_private / child_private / credential_private");
    };
    if (kind == "insert") {
        InsertCommand command(std::allocator_arg, Allocator(memory), fixture.leaf().name);
        command.value("id", 3)
            .value("version", 1)
            .value("name", "root_private")
            .value("password", "credential_private")
            .value("campus", "child_private")
            .value("specialty", "child_private");
        return wrap(std::move(command));
    }
    if (kind == "delete") {
        DeleteCommand command(std::allocator_arg, Allocator(memory), fixture.leaf().name, 3);
        command.expected_version(1).hard_delete();
        return wrap(std::move(command));
    }
    if (kind == "recover") {
        RecoverCommand command(std::allocator_arg, Allocator(memory), fixture.leaf().name, 3, -1);
        command.value("name", "root_private")
            .value("password", "credential_private")
            .value("campus", "child_private")
            .value("specialty", "child_private");
        return wrap(std::move(command));
    }
    UpdateCommand command(std::allocator_arg, Allocator(memory), fixture.leaf().name, 3);
    command.expected_version(1)
        .value("name", "root_private")
        .value("password", "credential_private")
        .value("campus", "child_private")
        .value("specialty", "child_private");
    return wrap(std::move(command));
}

inline void prepare(Fixture& fixture, std::string_view kind) {
    check(fixture.user_context->ensure_schema().wait().is_ok(),
          "Ensure the joined suspension fixture");
    if (kind != "insert") {
        fixture.seed();
    }
    if (kind == "recover") {
        fixture.execute("UPDATE school_data SET \"Revision\"=-1 WHERE \"Legacy ID\"=3");
    }
}

using DatabaseState = std::pmr::map<String, Vector<Record>, std::less<>>;

inline DatabaseState physical_state(Memory memory,
                                    const SqliteDialect& dialect,
                                    SqliteMutationExecutor& provider,
                                    const Models& models) {
    DatabaseState state(memory);
    for (const auto& entity : models.values) {
        String sql("SELECT * FROM ", memory);
        sql.append(dialect.quote_ident(memory, entity.table_name))
            .append(" ORDER BY ")
            .append(dialect.quote_ident(memory, entity.require_id_property().column_name));
        CompiledQuery query(std::allocator_arg, Allocator(memory));
        query.sql = sql;
        auto result = provider.fetch_all_compact(memory, query);
        check(result.is_ok(), "Read each physical table independently of joined loading");
        auto& rows = state.try_emplace(String(entity.name, memory)).first->second;
        for (const auto& row : result.value()) {
            rows.emplace_back(row.into_map(memory));
        }
    }
    return state;
}

inline void inspect(GlobalContext& global,
                    SqliteMutationExecutor& provider,
                    const Json& config,
                    std::string_view kind,
                    bool committed,
                    const DatabaseState& before) {
    auto next_user_context = global.make_user_context();
    const auto memory = next_user_context->memory_resource();
    auto& models = next_user_context->make<Models>(config);
    auto& schema = next_user_context->make_resource<Schema>(models);
    auto& dialect = next_user_context->make_resource<SqliteDialect>();
    const auto physical = physical_state(memory, dialect, provider, models);
    if (!committed) {
        check(physical == before,
              "Rollback restores every physical table; a joined query must not hide orphan rows");
    } else {
        for (const auto& entity : models.values) {
            const auto& old_rows = before.find(entity.name)->second;
            const auto& new_rows = physical.find(entity.name)->second;
            const auto expected_count = kind == "insert"   ? old_rows.size() + 1
                                        : kind == "delete" ? old_rows.size() - 1
                                                           : old_rows.size();
            check(new_rows.size() == expected_count, "Commit changes each declaring table once");
            for (const auto& row : old_rows) {
                if (row.find(entity.require_id_property().column_name)->second.try_i64() != 3) {
                    check(std::find(new_rows.begin(), new_rows.end(), row) != new_rows.end(),
                          "An inherited mutation preserves every unrelated physical row");
                }
            }
        }
    }
    auto& executor = next_user_context->make<Executor>(
        dialect, provider, schema, next_user_context->make<SqlExecutorState>());
    SelectQuery query(std::allocator_arg, Allocator(memory), models.values.back().name);
    query.filter(Expr::eq(memory, "id", 3))
        .comment("Inspect joined cleanup")
        .purpose("Verify complete native rollback and subsequent execution");
    const auto& rows =
        executor
            .query(memory, QueryRequest(std::allocator_arg, Allocator(memory), query, false, false))
            .wait();
    check(rows.is_ok(), "The released connection accepts a new logical joined query");
    const bool absent = kind == "insert" ? !committed : kind == "delete" && committed;
    check(rows.value().rows.size() == (absent ? 0u : 1u),
          "Verify joined identity after completion or rollback");
    if (!absent) {
        const auto& row = rows.value().rows[0];
        const auto version = committed ? (kind == "insert" ? 1 : 2) : kind == "recover" ? -1 : 1;
        check(row.get("version")->try_i64() == version &&
                  row.get("name")->try_text() == (committed ? "root_private" : "value") &&
                  row.get("campus")->try_text() == (committed ? "child_private" : "value") &&
                  row.get("specialty")->try_text() == (committed ? "child_private" : "value"),
              "Root version and every descendant retain complete transaction state");
    }
}
}
