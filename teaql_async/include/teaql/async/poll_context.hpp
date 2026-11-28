#pragma once
#include <teaql/memory/arena.hpp>
#include <teaql/memory/clone.hpp>
#include <exception>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <typeinfo>

namespace teaql {
class WakeSignal;

namespace detail {
inline Arena& poll_capability_arena(Memory resource, bool allow_closing) {
    auto* arena = dynamic_cast<Arena*>(resource);
    if (!arena) {
        throw std::invalid_argument("Async work requires a Context arena");
    }
    arena->check_thread();
    if (arena->closed() || (!allow_closing && arena->closing())) {
        throw std::logic_error("Cannot start work in a closing Context");
    }
    return *arena;
}

inline Arena& async_arena(Memory resource) {
    return poll_capability_arena(resource, false);
}
}

// Owner-thread execution metadata. Native notifications do not access bindings.
class PollContext final {
public:
    class Binding;
    class IdentityBinding;
    PollContext() = default;
    PollContext(const PollContext&) = delete;

    template <class T>
    const T* find(Memory destination, bool allow_closing = false) const;

    template <class Tag>
    std::optional<std::uint64_t> identity() const noexcept;

private:
    const PollContext* parent_ = nullptr;
    const Binding* bindings_ = nullptr;
    const IdentityBinding* identities_ = nullptr;
    friend class WakeSignal;
};

// Comparison-only execution ancestry contains no pointer or Context payload.
class PollContext::IdentityBinding final {
public:
    template <class Tag>
    IdentityBinding(PollContext& context, std::type_identity<Tag>, std::uint64_t identity)
        : context_(context), previous_(context.identities_), type_(&typeid(Tag)),
          identity_(identity) {
        context_.identities_ = this;
    }

    IdentityBinding(const IdentityBinding&) = delete;

    ~IdentityBinding() {
        if (context_.identities_ != this) {
            std::terminate();
        }
        context_.identities_ = previous_;
    }

private:
    PollContext& context_;
    const IdentityBinding* previous_;
    const std::type_info* type_;
    std::uint64_t identity_;
    friend class PollContext;
};

template <class Tag>
std::optional<std::uint64_t> PollContext::identity() const noexcept {
    for (auto* context = this; context; context = context->parent_) {
        for (auto* binding = context->identities_; binding; binding = binding->previous_) {
            if (*binding->type_ == typeid(Tag)) {
                return binding->identity_;
            }
        }
    }
    return {};
}

class PollContext::Binding final {
public:
    template <class T>
    Binding(PollContext& context, Memory owner, const T& value, bool allow_closing = false)
        : context_(context), previous_(context.bindings_), type_(&typeid(T)), value_(&value),
          owner_(owner) {
        (void)detail::poll_capability_arena(owner, allow_closing);
        context_.bindings_ = this;
    }

    Binding(const Binding&) = delete;

    ~Binding() {
        if (context_.bindings_ != this) {
            std::terminate();
        }
        context_.bindings_ = previous_;
    }

private:
    PollContext& context_;
    const Binding* previous_;
    const std::type_info* type_;
    const void* value_;
    Memory owner_;
    friend class PollContext;
};

template <class T>
const T* PollContext::find(Memory destination, bool allow_closing) const {
    auto& target = detail::poll_capability_arena(destination, allow_closing);
    for (auto* context = this; context; context = context->parent_) {
        for (auto* binding = context->bindings_; binding; binding = binding->previous_) {
            if (*binding->type_ == typeid(T)) {
                if (!detail::poll_capability_arena(binding->owner_, allow_closing)
                         .can_lend_to(target)) {
                    throw std::invalid_argument("Poll capability belongs to another Context");
                }
                return static_cast<const T*>(binding->value_);
            }
        }
    }
    return nullptr;
}

namespace detail {
// Keep never-polled distinct from a completed poll whose value is Pending.
template <class Delegate, class Poll>
auto poll_with_optional_context(Delegate* delegate,
                                Poll&& poll,
                                bool suppress_duplicate_callbacks = false) {
    using Result = decltype(poll());
    if (!delegate) {
        return poll();
    }
    std::optional<Result> result;
    bool invoked = false;
    std::exception_ptr failure;
    auto callback = [&] {
        if (suppress_duplicate_callbacks && invoked) {
            return;
        }
        invoked = true;
        result.emplace(poll());
    };
    try {
        delegate->with_context(callback);
    } catch (...) {
        failure = std::current_exception();
    }
    if (result) {
        return std::move(*result);
    }
    if (failure && invoked) {
        std::rethrow_exception(failure);
    }
    if (suppress_duplicate_callbacks && invoked) {
        throw std::logic_error("Telemetry business callback did not complete");
    }
    return poll();
}
}
}
