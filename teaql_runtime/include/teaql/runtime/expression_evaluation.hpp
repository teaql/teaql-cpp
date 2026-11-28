#pragma once
#include <teaql/core/eval_location.hpp>
#include <teaql/core/result.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/memory/object_borrow.hpp>
#include <exception>

namespace teaql {
namespace detail {
// A synchronous callback cannot quiesce its own stack. Match Checker teardown:
// reject reentrant owner destruction before reclaiming callback arguments.
class ExpressionCallbackScope {
public:
    explicit ExpressionCallbackScope(Arena& arena) {
        registration_.attach(arena, this, [](void*) noexcept {
            std::terminate();
        });
    }

private:
    Arena::Quiescence registration_;
};
}

// The Result lives in Context storage. This ordinary wrapper only checks and
// exposes it; destroying the wrapper never reads a captured allocator.
template <class T>
class ExpressionEvaluation {
public:
    using result_type = Result<std::optional<T>, NotLoadedDiagnostic>;

    static ExpressionEvaluation from_result(result_type result) {
        auto r = result.memory_resource();
        if (result.is_ok() && result.value()) {
            if constexpr (requires(const T& value) { value.memory_resource(); }) {
                if (result.value()->memory_resource() != r) {
                    throw std::invalid_argument(
                        "Expression results require an explicit destination copy");
                }
            }
        }
        auto& stored = detail::resource_arena(r).template make<result_type>(std::move(result));
        return ExpressionEvaluation(
            ArenaBorrow<result_type>(std::allocator_arg, Allocator(r), stored));
    }

    bool isOk() const {
        return result().is_ok();
    }

    bool isErr() const {
        return result().is_err();
    }

    explicit operator bool() const {
        return isOk();
    }

    const std::optional<T>& value() const {
        return result().value();
    }

    const NotLoadedDiagnostic& error() const {
        return result().error();
    }

    Memory memory_resource() const {
        return result().memory_resource();
    }

    ExpressionEvaluation copyTo(UserContext& destination) const
        requires(!requires(const T& value) { value.get(); })
    {
        return from_result(detail::clone_in(destination.memory_resource(), result()));
    }

private:
    explicit ExpressionEvaluation(ArenaBorrow<result_type> binding) : binding_(binding) {}

    const result_type& result() const {
        const auto& current = binding_.get();
        if constexpr (requires(const T& value) { value.get(); }) {
            if (current.is_ok() && current.value()) {
                (void)current.value()->get();
            }
        }
        return current;
    }

    ArenaBorrow<result_type> binding_;
};

namespace detail {
struct ExpressionFailure {
    using allocator_type = Allocator;
    NotLoadedDiagnostic diagnostic;
    String message;

    ExpressionFailure(std::allocator_arg_t, Allocator a, NotLoadedDiagnostic value)
        : diagnostic(std::allocator_arg, a, std::move(value)), message(a.resource()) {
        message = "\n💥 [Coding Logic Bug]\n";
        message += diagnostic.to_string(a.resource());
        message += '\n';
    }

    ExpressionFailure(std::allocator_arg_t, Allocator a, const ExpressionFailure& other)
        : diagnostic(std::allocator_arg, a, other.diagnostic),
          message(other.message, a.resource()) {}

    Memory memory_resource() const noexcept {
        return message.get_allocator().resource();
    }
};
}

class ExpressionLogicError : public std::exception {
public:
    using allocator_type = Allocator;

    explicit ExpressionLogicError(NotLoadedDiagnostic diagnostic)
        : ExpressionLogicError(diagnostic.memory_resource(), std::move(diagnostic)) {}

    ExpressionLogicError(std::allocator_arg_t, Allocator a, const ExpressionLogicError& other)
        : binding_(std::allocator_arg,
                   a,
                   detail::resource_arena(a.resource())
                       .make<detail::ExpressionFailure>(other.binding_.get())) {}

    const NotLoadedDiagnostic& diagnostic() const {
        return binding_.get().diagnostic;
    }

    const char* what() const noexcept override {
        try {
            return binding_.get().message.c_str();
        } catch (...) {
            return "Expression diagnostic is no longer available";
        }
    }

private:
    ExpressionLogicError(Memory r, NotLoadedDiagnostic diagnostic)
        : binding_(
              std::allocator_arg,
              Allocator(r),
              detail::resource_arena(r).make<detail::ExpressionFailure>(std::move(diagnostic))) {}

    ArenaBorrow<detail::ExpressionFailure> binding_;
};
}
