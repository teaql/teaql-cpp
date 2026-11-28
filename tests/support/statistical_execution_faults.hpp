#pragma once
#include <teaql/sql/executor.hpp>

namespace statistical_fixture {
// Fault injection exercises executor decoding and cleanup independently of the
// provider. Successful query/stream cases use the real SQLite transport.
struct FaultTransport final : teaql::StreamingSqlTransport<teaql::String> {
    using allocator_type = teaql::Allocator;
    bool pending = false, transport_failure = false;
    unsigned fetches = 0, cursors = 0, active = 0, closed = 0;

    FaultTransport(std::allocator_arg_t, teaql::Allocator) {}

    struct Fetch {
        using allocator_type = teaql::Allocator;
        teaql::Memory memory;
        FaultTransport& owner;
        bool stopped = false;

        Fetch(std::allocator_arg_t, teaql::Allocator a, FaultTransport& owner)
            : memory(a.resource()), owner(owner) {
            ++owner.active;
        }

        std::optional<teaql::Result<Rows, teaql::String>> poll(teaql::WakeSignal&) {
            using Output = teaql::Result<Rows, teaql::String>;
            if (owner.pending) {
                return {};
            }
            if (owner.transport_failure) {
                return Output::err(memory, teaql::String("injected transport failure", memory));
            }
            Rows rows(memory);
            rows.emplace_back();
            rows.back().insert("wrong_column", teaql::Value(memory, 1));
            return Output::ok(memory, std::move(rows));
        }

        void finish_and_wait() noexcept {
            close();
        }

        void cancel_and_wait() noexcept {
            close();
        }

        void close() noexcept {
            if (!stopped) {
                stopped = true;
                --owner.active;
                ++owner.closed;
            }
        }
    };

    struct Cursor : Fetch {
        using Fetch::Fetch;
        using Item = teaql::Result<teaql::StreamChunk, teaql::String>;
        bool delivered = false;

        std::optional<std::optional<Item>> poll_next(teaql::WakeSignal&) {
            if (owner.pending) {
                return {};
            }
            if (delivered) {
                return std::optional<Item>{};
            }
            delivered = true;
            if (owner.transport_failure) {
                return std::optional<Item>(
                    Item::err(memory, teaql::String("injected cursor failure", memory)));
            }
            teaql::StreamChunk chunk(std::allocator_arg, teaql::Allocator(memory), 7, false);
            chunk.rows.emplace_back();
            chunk.rows.back().insert("wrong_column", teaql::Value(memory, 1));
            return std::optional<Item>(Item::ok(memory, std::move(chunk)));
        }
    };

    teaql::DataServiceOperationResult<Rows, teaql::String>&
    fetch_all_compact_sql(teaql::Memory memory, const teaql::CompiledQuery&) override {
        ++fetches;
        return teaql::make_operation<teaql::Result<Rows, teaql::String>, Fetch>(memory, *this);
    }

    teaql::DataServiceOperationResult<std::uint64_t, teaql::String>&
    execute_sql(teaql::Memory, const teaql::CompiledQuery&) override {
        throw std::logic_error("statistical query must not execute a mutation");
    }

    teaql::QueryStream<teaql::String>&
    stream_sql(teaql::Memory memory, teaql::CompiledQuery, std::size_t) override {
        ++cursors;
        return teaql::make_stream<Item, Cursor>(memory, *this);
    }

private:
    using Item = Cursor::Item;
};
}
