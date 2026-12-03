// Current regression: explicit runtime policy guards reach provider mutations.
// Public older headers intentionally compile this same test but do not invoke
// the new callback; the guarded-dispatch assertion remains RED there.
#include <teaql/runtime/data_service.hpp>
#include <iostream>
#include <stdexcept>
using namespace teaql;

void check(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
    std::cout << "PASS " << message << '\n';
}

struct Counters {
    unsigned policy = 0, plain = 0, guarded = 0;
};

struct Failure {
    using allocator_type = Allocator;
    Memory memory;

    Failure(std::allocator_arg_t, Allocator allocator) : memory(allocator.resource()) {}

    std::optional<Result<MutationResult, int>> poll(WakeSignal&) {
        return Result<MutationResult, int>::err(memory, 42);
    }

    void finish_and_wait() noexcept {}

    void cancel_and_wait() noexcept {}
};

class Guarded final : public GuardedMutationExecutor<int> {
public:
    Counters& counts;

    explicit Guarded(Counters& counts) : counts(counts) {}

    DataServiceCapabilities capabilities() const override {
        return {};
    }

    DataServiceOperationResult<MutationResult, int>& mutate(Memory memory,
                                                            MutationRequest request) override {
        ++counts.plain;
        check(request.comment() == "Guard bridge regression", "plain intent retained");
        return make_operation<Result<MutationResult, int>, Failure>(memory);
    }

    DataServiceOperationResult<MutationResult, int>&
    mutate_guarded(Memory memory, GuardedMutationRequest request) override {
        ++counts.guarded;
        check(request.mutation.comment() == "Guard bridge regression", "guarded intent retained");
        check(request.guard == Expr::eq(memory, "tenant", std::uint64_t{7}),
              "exact trusted predicate reaches executor");
        return make_operation<Result<MutationResult, int>, Failure>(memory);
    }
};

class Plain final : public MutationExecutor<int> {
public:
    Counters& counts;

    explicit Plain(Counters& counts) : counts(counts) {}

    DataServiceCapabilities capabilities() const override {
        return {};
    }

    DataServiceOperationResult<MutationResult, int>& mutate(Memory memory,
                                                            MutationRequest) override {
        ++counts.plain;
        return make_operation<Result<MutationResult, int>, Failure>(memory);
    }
};

enum class Mode { Guard, None, Deny };

class Policy final : public RequestPolicy {
public:
    using allocator_type = Allocator;
    Counters& counts;
    Mode mode;

    Policy(std::allocator_arg_t, Allocator, Counters& counts, Mode mode)
        : counts(counts), mode(mode) {}

    Result<std::optional<Expr>, RuntimeError>
    mutation_guard(Memory memory, const UserContext& user_context, const MutationRequest&) const
#if defined(TEAQL_RUNTIME_HAS_MUTATION_GUARD)
        override
#endif
    {
        ++counts.policy;
        check(user_context.user_identifier() == std::optional<std::string_view>("trusted-actor"),
              "guard callback receives actual trusted Context");
        using R = Result<std::optional<Expr>, RuntimeError>;
        if (mode == Mode::Deny) {
            return R::err(memory, RuntimeError::policy(memory, "Synthetic guarded write denial"));
        }
        if (mode == Mode::None) {
            return R::ok(memory, std::optional<Expr>{});
        }
        return R::ok(memory, std::optional<Expr>(Expr::eq(memory, "tenant", std::uint64_t{7})));
    }
};

template <class Executor, bool erased = false>
void exercise(Mode mode) {
    GlobalContext global;
    Counters counts;
    auto owner = global.make_user_context();
    auto& user_context = *owner;
    auto memory = user_context.memory_resource();
    user_context.set_user_identifier("trusted-actor");
    user_context.set_sql_log_options(SqlLogOptions::disabled());
    auto& policy = user_context.make<Policy>(counts, mode);
    user_context.set_request_policy(user_context, policy);
    auto& metadata = user_context.make<detail::UserContextMetadata>(user_context);
    auto& executor = user_context.make_resource<Executor>(counts);
    // Runtime transactions expose the base executor while retaining the
    // guarded capability on the concrete provider transaction.
    using Bound = std::conditional_t<erased, MutationExecutor<int>, Executor>;
    ResourceBorrow<Bound> borrow(
        std::allocator_arg, Allocator(memory), executor, detail::resource_arena(memory));
    auto& service =
        user_context.make<detail::RuntimeDataService<detail::UserContextMetadata, Bound>>(metadata,
                                                                                          borrow);
    auto intent = MutationIntent::create(memory, "Guard bridge regression");
    check(bool(intent), "nonempty audit intent");
    service.with_mutation_intent(intent.value());
    UpdateCommand command(std::allocator_arg, Allocator(memory), "Probe", std::uint64_t{1});
    command.expected_version_value = 1;
    command.value("note", "authorized change");
    const auto& result = service.update(command).wait();
    check(!result, "synthetic executor/policy error remains a failure");
    check(counts.policy == 1, "explicit policy guard is reviewed exactly once");
    if (mode == Mode::Deny || (mode == Mode::Guard && std::same_as<Executor, Plain>)) {
        check(counts.plain == 0 && counts.guarded == 0,
              "denial and unsupported guard reject before executor construction");
        check(result.error().kind() == DataServiceError<int>::Kind::Runtime &&
                  result.error().runtime_error().kind() == RuntimeError::Kind::Policy,
              "guard failure preserves typed Runtime Policy error");
    } else if (mode == Mode::Guard) {
        check(counts.plain == 0 && counts.guarded == 1,
              "explicit guard never falls back to an unguarded mutation");
        check(result.error().kind() == DataServiceError<int>::Kind::Executor &&
                  result.error().executor_error() == 42,
              "guarded executor error is preserved");
    } else {
        check(counts.plain == 1 && counts.guarded == 0,
              "explicit no-guard decision retains plain execution");
    }
}

int main() {
    try {
        exercise<Guarded>(Mode::Guard);
        exercise<Guarded>(Mode::None);
        exercise<Guarded>(Mode::Deny);
        exercise<Plain>(Mode::Guard);
        exercise<Plain>(Mode::None);
        exercise<Guarded, true>(Mode::Guard);
        exercise<Guarded, true>(Mode::None);
        exercise<Guarded, true>(Mode::Deny);
        exercise<Plain, true>(Mode::Guard);
        std::cout << "NATIVE_MUTATION_POLICY_GUARD_OK\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "NATIVE_MUTATION_POLICY_GUARD_FAILED " << error.what() << '\n';
        return 1;
    }
}
