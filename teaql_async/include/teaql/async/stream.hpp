#pragma once
#include <teaql/async/operation.hpp>

namespace teaql {
enum class StreamStatus { Open, Ended, Cancelled, Failed };

template <class T>
struct StreamPoll {
    enum class Kind { Pending, Item, End };
    Kind kind;
    const T* item = nullptr;
};

// State's poll_next returns nullopt when pending, optional(nullopt) at EOF,
// or optional(optional(item)). Native callbacks use this stream's stable wake
// signal. Items are separately Context-owned; polling never invalidates them.
// States may supply noexcept contextual finish/cancel, fail_and_wait(WakeSignal&)
// and item_delivered(const T&) hooks. Opt-in prioritize_context_close moves the
// existing registration ahead of children after each nonterminal poll.
template <class T>
class AsyncStream final {
public:
    using allocator_type = Allocator;

    template <class State>
    AsyncStream(std::allocator_arg_t, Allocator a, State& state)
        : resource_(a.resource()), state_(&state), table_(&table<State>) {
        quiescence_.attach(detail::async_arena(resource_), this, [](void* self) noexcept {
            static_cast<AsyncStream*>(self)->cancel();
        });
    }

    AsyncStream(const AsyncStream&) = delete;
    AsyncStream& operator=(const AsyncStream&) = delete;

    ~AsyncStream() {
        cancel();
    }

    StreamPoll<T> poll_next() {
        using Kind = typename StreamPoll<T>::Kind;
        if (status_ == StreamStatus::Cancelled) {
            throw OperationCancelled{};
        }
        if (status_ == StreamStatus::Failed) {
            std::rethrow_exception(failure_);
        }
        if (status_ == StreamStatus::Ended) {
            return {Kind::End};
        }
        if (polling_) {
            throw std::logic_error("Recursive poll of the same stream");
        }
        latest_item_ = nullptr;
        latest_slot_ = 0;
        polling_ = true;
        try {
            auto next = table_->poll(state_, wake_);
            const T* item = nullptr;
            const auto store_value = [&]() {
                if (next && *next) {
                    auto stored = static_cast<Arena*>(resource_)->template make_identified<T>(
                        std::move(**next));
                    item = latest_item_ = &stored.object;
                    latest_slot_ = stored.slot;
                    if (table_->delivered) {
                        table_->delivered(state_, *item);
                    }
                    return;
                }
                if (next) {
                    table_->finish(state_, wake_);
                    status_ = StreamStatus::Ended;
                    quiescence_.reset();
                }
            };
            store_value();
            if (table_->prioritize_context_close && status_ == StreamStatus::Open) {
                quiescence_.attach(detail::async_arena(resource_), this, [](void* self) noexcept {
                    static_cast<AsyncStream*>(self)->cancel();
                });
            }
            polling_ = false;
            return item ? StreamPoll<T>{Kind::Item, item}
                        : StreamPoll<T>{next ? Kind::End : Kind::Pending};
        } catch (...) {
            failure_ = std::current_exception();
            status_ = StreamStatus::Failed;
            table_->fail(state_, wake_);
            polling_ = false;
            quiescence_.reset();
            throw;
        }
    }

    const T* wait_next() {
        using Kind = typename StreamPoll<T>::Kind;
        for (;;) {
            auto observed = wake_.ticket();
            auto next = poll_next();
            if (next.kind != Kind::Pending) {
                return next.item;
            }
            wake_.wait(observed);
        }
    }

    // Take only the item from the most recent successful poll. Other delivered
    // borrows remain valid. This item's registered slot is retired immediately.
    T take_item() {
        auto& arena = detail::async_arena(resource_);
        arena.check_thread();
        if (!latest_item_) {
            throw std::logic_error("Stream has no current item to take");
        }
        auto result = detail::move_in(resource_, std::move(*latest_item_));
        auto slot = std::exchange(latest_slot_, 0);
        latest_item_ = nullptr;
        arena.destroy(slot, typeid(T), 0);
        return result;
    }

    void cancel() noexcept {
        if (polling_) {
            std::terminate();
        }
        if (status_ != StreamStatus::Open) {
            return;
        }
        polling_ = true;
        status_ = StreamStatus::Cancelled;
        table_->cancel(state_, wake_);
        polling_ = false;
        quiescence_.reset();
        wake_.notify();
    }

    void cancel_in_context(WakeSignal& parent) noexcept {
        if (status_ != StreamStatus::Open) {
            return;
        }
        WakeSignal::Forward forwarding;
        if (&parent != &wake_ && !wake_.forwards_to(parent)) {
            forwarding.attach(wake_, parent);
        }
        cancel();
    }

    StreamStatus status() const noexcept {
        return status_;
    }

    WakeSignal& wake_signal() noexcept {
        return wake_;
    }

    Memory memory_resource() const noexcept {
        return resource_;
    }

private:
    struct Table {
        std::optional<std::optional<T>> (*poll)(void*, WakeSignal&);
        void (*finish)(void*, WakeSignal&) noexcept;
        void (*cancel)(void*, WakeSignal&) noexcept;
        void (*fail)(void*, WakeSignal&) noexcept;
        void (*delivered)(void*, const T&) noexcept;
        bool prioritize_context_close;
    };

    template <class State>
    static void cancel_state(void* state, WakeSignal& wake) noexcept {
        if constexpr (requires(State& value) { value.cancel_and_wait(wake); }) {
            static_assert(noexcept(std::declval<State&>().cancel_and_wait(wake)));
            static_cast<State*>(state)->cancel_and_wait(wake);
        }
        if constexpr (!(requires(State& value) { value.cancel_and_wait(wake); })) {
            static_assert(noexcept(std::declval<State&>().cancel_and_wait()));
            static_cast<State*>(state)->cancel_and_wait();
        }
    }

    template <class State>
    static constexpr auto delivered_callback() {
        using Callback = void (*)(void*, const T&) noexcept;
        if constexpr (requires(State& value, const T& item) { value.item_delivered(item); }) {
            static_assert(
                noexcept(std::declval<State&>().item_delivered(std::declval<const T&>())));
            return Callback{[](void* state, const T& item) noexcept {
                static_cast<State*>(state)->item_delivered(item);
            }};
        }
        if constexpr (!(requires(State& value, const T& item) { value.item_delivered(item); })) {
            return Callback{nullptr};
        }
    }

    template <class State>
    static constexpr bool prioritized_cleanup() {
        if constexpr (requires { State::prioritize_context_close; }) {
            return bool(State::prioritize_context_close);
        }
        if constexpr (!(requires { State::prioritize_context_close; })) {
            return false;
        }
    }
    template <class State>
    static constexpr Table table{
        [](void* state, WakeSignal& wake) -> std::optional<std::optional<T>> {
            return static_cast<State*>(state)->poll_next(wake);
        },
        [](void* state, WakeSignal& wake) noexcept {
            if constexpr (requires(State& value) { value.finish_and_wait(wake); }) {
                static_assert(noexcept(std::declval<State&>().finish_and_wait(wake)));
                static_cast<State*>(state)->finish_and_wait(wake);
            }
            if constexpr (!(requires(State& value) { value.finish_and_wait(wake); })) {
                static_assert(noexcept(std::declval<State&>().finish_and_wait()));
                static_cast<State*>(state)->finish_and_wait();
            }
        },
        cancel_state<State>,
        [](void* state, WakeSignal& wake) noexcept {
            if constexpr (requires(State& value) { value.fail_and_wait(wake); }) {
                static_assert(noexcept(std::declval<State&>().fail_and_wait(wake)));
                static_cast<State*>(state)->fail_and_wait(wake);
            }
            if constexpr (!(requires(State& value) { value.fail_and_wait(wake); })) {
                cancel_state<State>(state, wake);
            }
        },
        delivered_callback<State>(),
        prioritized_cleanup<State>()};
    Memory resource_;
    void* state_;
    const Table* table_;
    WakeSignal wake_;
    Arena::Quiescence quiescence_;
    StreamStatus status_ = StreamStatus::Open;
    bool polling_ = false;
    T* latest_item_ = nullptr;
    std::uint32_t latest_slot_ = 0;
    std::exception_ptr failure_;
};

namespace detail {
template <class T>
T copy_or_take_item(AsyncStream<T>& stream, const T& item) {
    if constexpr (domain_copyable<T>) {
        return clone_in(stream.memory_resource(), item);
    }
    if constexpr (!(domain_copyable<T>)) {
        return stream.take_item();
    }
}

template <class T, class E>
E copy_or_take_error(AsyncStream<Result<T, E>>& stream, const Result<T, E>& item) {
    if constexpr (domain_copyable<E>) {
        return clone_in(stream.memory_resource(), item.error());
    }
    if constexpr (!(domain_copyable<E>)) {
        return std::move(stream.take_item()).error();
    }
}
}

template <class T, class State, class... Args>
AsyncStream<T>& make_stream(Memory r, Args&&... args) {
    static_assert(std::uses_allocator_v<State, Allocator> ||
                      std::is_trivially_destructible_v<State>,
                  "Managed stream state must propagate its allocator");
    auto& arena = detail::async_arena(r);
    auto& state = arena.template make<State>(std::forward<Args>(args)...);
    try {
        return arena.template make<AsyncStream<T>>(state);
    } catch (...) {
        state.cancel_and_wait();
        throw;
    }
}

template <class T, class State, class... Args>
AsyncStream<T>& make_resource_stream(Memory r, Args&&... args) {
    auto& arena = detail::async_arena(r);
    auto& state = arena.template make<State>(std::forward<Args>(args)...);
    try {
        return arena.template make<AsyncStream<T>>(state);
    } catch (...) {
        state.cancel_and_wait();
        throw;
    }
}

template <class T, class State, class Context, class... Args>
    requires requires(Context& c) { c.memory_resource(); }
AsyncStream<T>& make_stream(Context& context, Args&&... args) {
    return make_stream<T, State>(context.memory_resource(), std::forward<Args>(args)...);
}

template <class T, class State, class Context, class... Args>
    requires requires(Context& c) { c.memory_resource(); }
AsyncStream<T>& make_resource_stream(Context& context, Args&&... args) {
    return make_resource_stream<T, State>(context.memory_resource(), std::forward<Args>(args)...);
}
}
