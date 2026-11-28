#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/secure_random.hpp>
#include <algorithm>
#include <cerrno>
#include <iostream>
#include <limits>
#if defined(TEAQL_TEST_ENTROPY_CONTROL)
#include <sys/random.h>

namespace {
enum class EntropyMode { Normal, Failure, Interrupt, Short, NoSystemCall };
EntropyMode entropy_mode = EntropyMode::Normal;
unsigned entropy_calls = 0;
}

extern "C" ssize_t __real_getrandom(void*, std::size_t, unsigned);

extern "C" ssize_t __wrap_getrandom(void* data, std::size_t size, unsigned flags) {
    ++entropy_calls;
    if (entropy_mode == EntropyMode::Failure) {
        errno = EIO;
        return -1;
    }
    if (entropy_mode == EntropyMode::NoSystemCall) {
        errno = ENOSYS;
        return -1;
    }
    if (entropy_mode == EntropyMode::Interrupt && entropy_calls == 1) {
        errno = EINTR;
        return -1;
    }
    if (entropy_mode == EntropyMode::Short) {
        size = std::min(size, std::size_t(3));
    }
    return __real_getrandom(data, size, flags);
}
#endif
#if defined(__unix__)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace teaql;

void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

class Resolver final : public ContextFixResolver {
public:
    using allocator_type = Allocator;

    Resolver(std::allocator_arg_t, Allocator allocator)
        : payload(allocator.resource()), entity(allocator.resource()), field(allocator.resource()),
          function(allocator.resource()), arguments(allocator.resource()) {}

    Result<Value, ContextFixError> resolve(const UserContext& user_context,
                                           const ContextFixInput& input) const override {
        ++calls;
        entity = input.entity;
        field = input.field;
        function = input.function;
        status = input.status;
        now = input.now;
        arguments.clear();
        for (const auto& argument : input.arguments) {
            arguments.emplace_back(argument);
        }
        if (close_owner) {
            detail::resource_arena(payload.memory_resource()).close();
        }
        if (close_context) {
            const_cast<UserContext&>(user_context).close();
        }
        if (throws) {
            throw std::runtime_error("PRIVATE-CANARY provider payload");
        }
        using Output = Result<Value, ContextFixError>;
        return fails ? Output::err(user_context.memory_resource(), ContextFixError{})
                     : Output::ok(user_context.memory_resource(),
                                  Value(user_context.memory_resource(), payload));
    }

    Value payload;
    mutable String entity, field, function;
    mutable Vector<String> arguments;
    mutable Timestamp now;
    mutable CheckObjectStatus status = CheckObjectStatus::Unknown;
    mutable unsigned calls = 0;
    bool fails = false, throws = false, close_context = false, close_owner = false;
};

void fixed_clock(UserContext& user_context) {
    auto& value = user_context.make<FixedBusinessClock>(*UtcDateTime::from_timestamp(17, 0));
    user_context.set_business_clock(user_context, value);
}

template <class T>
std::optional<T>
resolve(UserContext& user_context, CheckResults& results, std::string_view function = "prepared") {
    return user_context.context_fix_value<T>(
        "Probe",
        "source_ip",
        function,
        {},
        CheckObjectStatus::Update,
        ObjectLocation::root(user_context.memory_resource()).member("entry_list").element(1),
        results);
}

void safe_failure(const CheckResults& results) {
    require(results.size() == 1, "One rejected Context Fix produces one finding");
    const auto& finding = results.front();
    require(finding.rule == CheckRule::InvalidType && finding.entity_type == "Probe" &&
                finding.location.instance_path(finding.memory_resource()) ==
                    "/entryList/1/sourceIp" &&
                !finding.input_value && !finding.system_value &&
                finding.message == "Context Fix failed for this field",
            "Context Fix failures retain model/field identity without provider values or causes");
    auto wire = finding.to_wire(finding.memory_resource(), JsonFieldNamingProfile::CamelCase);
    require(wire.to_json(finding.memory_resource())
                    .dump(finding.memory_resource())
                    .find("PRIVATE-CANARY") == String::npos,
            "Machine findings cannot expose private provider payloads");
}

void defaults() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixed_clock(*user_context);
    const auto memory = user_context->memory_resource();
    CheckResults results(memory);
    require(resolve<Timestamp>(*user_context, results, "now") == Timestamp(17'000),
            "Default now decodes the installed business clock as a Timestamp");
    Vector<String> arguments(memory);
    arguments.emplace_back("prefix-");
    arguments.emplace_back("ignored by the builtin");
    auto unique = [&] {
        return user_context->context_fix_value<String>("Probe",
                                                       "token",
                                                       "uniStr",
                                                       arguments,
                                                       CheckObjectStatus::Create,
                                                       ObjectLocation::root(memory),
                                                       results);
    };
    auto first = unique();
    auto second = unique();
    require(first && second && first->starts_with("prefix-") && first->size() == 39 &&
                *first != *second && first->get_allocator().resource() == memory &&
                std::ranges::all_of(std::string_view(*first).substr(7),
                                    [](char character) {
                                        return (character >= '0' && character <= '9') ||
                                               (character >= 'a' && character <= 'f');
                                    }) &&
                results.empty(),
            "uniStr uses a prefix and 128 bits of lowercase hexadecimal OS randomness");
    require(!resolve<String>(*user_context, results, "unknown"), "Unknown defaults reject");
    safe_failure(results);
}

void prepared() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixed_clock(*user_context);
    auto& provider = user_context->make<Resolver>();
    provider.payload = Value(user_context->memory_resource(), "prepared IP");
    user_context->with_context_fix_resolver(*user_context, provider);
    CheckResults results(user_context->memory_resource());
    auto value = resolve<String>(*user_context, results);
    require(value && *value == "prepared IP" && provider.calls == 1 && provider.entity == "Probe" &&
                provider.field == "source_ip" && provider.function == "prepared" &&
                provider.status == CheckObjectStatus::Update && provider.now == Timestamp(17'000) &&
                results.empty(),
            "Prepared custom providers receive the typed model/lifecycle/business-time input");
    require(resolve<String>(*user_context, results, "now") == value,
            "An installed provider takes precedence even over built-in function names");
}

void failures() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& provider = user_context->make<Resolver>();
    user_context->set_context_fix_resolver(*user_context, provider);
    const auto memory = user_context->memory_resource();
    for (unsigned mode = 0; mode < 8; ++mode) {
        provider.fails = mode == 0;
        provider.throws = mode == 1;
        provider.payload = Value(memory, std::int64_t(1));
        if (mode == 3) {
            provider.payload = Value(memory, std::numeric_limits<double>::quiet_NaN());
        } else if (mode == 4) {
            Value::List nested(memory);
            nested.emplace_back(std::numeric_limits<double>::infinity());
            provider.payload = Value(memory, nested);
        } else if (mode == 5) {
            Value::Object nested(memory);
            nested.emplace(String("value", memory),
                           Value(memory, -std::numeric_limits<double>::infinity()));
            provider.payload = Value(memory, nested);
        } else if (mode == 6) {
            Json::Array nested(memory);
            nested.emplace_back(std::numeric_limits<double>::quiet_NaN());
            Json value(memory);
            value.data = std::move(nested);
            provider.payload = Value(memory, value);
        } else if (mode == 7) {
            provider.payload = Value(memory, "PRIVATE-CANARY");
        }
        CheckResults results(memory);
        if (mode == 7) {
            require(!resolve<std::int64_t>(*user_context, results), "Wrong text target rejects");
        } else {
            require(!resolve<String>(*user_context, results), "Unsafe provider value rejects");
        }
        safe_failure(results);
    }
}

void conversions() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    const auto memory = user_context->memory_resource();
    auto& provider = user_context->make<Resolver>();
    user_context->set_context_fix_resolver(*user_context, provider);
    auto converted = [&]<class T>(Value value, bool success) {
        provider.payload = std::move(value);
        CheckResults results(memory);
        auto output = resolve<T>(*user_context, results);
        require(
            bool(output) == success && results.empty() == success,
            "Context Fix uses strict serde conversion rather than entity defaults or coercions");
        return output;
    };
    require(converted.operator()<bool>(Value(memory, true), true) == true, "Boolean stays Boolean");
    (void)converted.operator()<bool>(Value(memory, std::int64_t(1)), false);
    (void)converted.operator()<std::int64_t>(Value(memory, "1"), false);
    (void)converted.operator()<std::int64_t>(Value(memory), false);
    (void)converted.operator()<std::int32_t>(Value(memory, std::int64_t(INT32_MAX) + 1), false);
    (void)converted.operator()<std::int64_t>(Value(memory, UINT64_MAX), false);
    (void)converted.operator()<std::uint64_t>(Value(memory, std::int64_t(-1)), false);
    (void)converted.operator()<Timestamp>(Value(memory, "17000"), false);
    (void)converted.operator()<Timestamp>(Value(memory, UINT64_MAX), false);
    auto optional = converted.operator()<std::optional<String>>(Value(memory), true);
    require(optional && !*optional, "Nullable targets retain a successful explicit null");
    auto amount = converted.operator()<Decimal>(Value(memory, *Decimal::parse("3.50")), true);
    require(amount == Decimal::parse("3.50"), "Decimal retains its exact JSON string conversion");
    auto binary =
        converted.operator()<String>(Value(memory, Value::Binary({0, 255}, memory)), true);
    require(binary && *binary == "AP8=", "Binary follows the core Value JSON representation");
}

void containers() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    const auto memory = user_context->memory_resource();
    auto& provider = user_context->make<Resolver>();
    user_context->set_context_fix_resolver(*user_context, provider);
    Value::List items(memory);
    items.emplace_back("A long prepared value that requires allocation in the destination Context");
    items.emplace_back();
    Value::Object members(memory);
    members.emplace(String("items", memory), Value(memory, items));
    provider.payload = Value(memory, members);
    CheckResults results(memory);
    using Nested = std::pmr::map<String, Vector<std::optional<String>>, std::less<>>;
    auto value = resolve<Nested>(*user_context, results);
    require(value && value->get_allocator().resource() == memory &&
                value->begin()->first.get_allocator().resource() == memory &&
                value->begin()->second.get_allocator().resource() == memory &&
                value->begin()->second[0]->get_allocator().resource() == memory &&
                !value->begin()->second[1] && results.empty(),
            "Every nested map, vector and nullable string belongs to the requested UserContext");
}

void ownership() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    const auto memory = user_context->memory_resource();
    auto provider = user_context->make_ref<Resolver>();
    user_context->get(provider).payload = Value(memory, "prepared global retention value");
    user_context->set_context_fix_resolver(provider);
    CheckResults results(memory);
    auto value = resolve<String>(*user_context, results);
    require(bool(value), "Live checked provider resolves");
    auto& retained = global.make<String>(*value);
    bool refused = false;
    try {
        next_user_context->set_context_fix_resolver(*user_context, user_context->get(provider));
    } catch (const std::invalid_argument&) {
        refused = true;
    }
    require(refused, "A sibling cannot borrow another User's provider");
    user_context->destroy(provider);
    bool dead = false;
    try {
        (void)resolve<String>(*user_context, results);
    } catch (const ReferenceError& error) {
        dead = error.kind() == ReferenceError::Kind::Dead;
    }
    require(dead, "Destroyed providers reject before dispatch without a default fallback");
    user_context->close();
    require(retained == "prepared global retention value" &&
                retained.get_allocator().resource() == global.memory_resource(),
            "Only an explicit Global copy retains the prepared value after close");
}

#if defined(TEAQL_TEST_ENTROPY_CONTROL)
void entropy(bool failure) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    CheckResults results(user_context->memory_resource());
    for (auto mode : {EntropyMode::Interrupt, EntropyMode::Short, EntropyMode::NoSystemCall}) {
        entropy_mode = mode;
        entropy_calls = 0;
        auto value = resolve<String>(*user_context, results, "uniStr");
        require(value && value->size() == 32 && results.empty(),
                "OS entropy handles interruption, partial reads and the ENOSYS device fallback");
        require(mode != EntropyMode::Short || entropy_calls >= 6, "Partial reads are completed");
    }
    if (failure) {
        entropy_mode = EntropyMode::Failure;
        require(!resolve<String>(*user_context, results, "uniStr"),
                "Entropy failure rejects rather than falling back to time or counters");
        safe_failure(results);
    }
    entropy_mode = EntropyMode::Normal;
}
#endif

#if defined(__unix__)
void reentrant_close() {
    for (bool global_owner : {false, true}) {
        auto child = fork();
        require(child >= 0, "Create a task-owned lifetime child");
        if (child == 0) {
            std::set_terminate([] {
                _exit(86);
            });
            GlobalContext global;
            auto user_context = global.make_user_context();
            auto& provider =
                global_owner ? global.make<Resolver>() : user_context->make<Resolver>();
            provider.payload = Value(provider.payload.memory_resource(), "unreachable");
            provider.close_owner = global_owner;
            provider.close_context = !global_owner;
            if (global_owner) {
                user_context->set_context_fix_resolver(global, provider);
            } else {
                user_context->set_context_fix_resolver(*user_context, provider);
            }
            CheckResults results(user_context->memory_resource());
            (void)resolve<String>(*user_context, results);
            _exit(1);
        }
        int status = 0;
        require(waitpid(child, &status, 0) == child && WIFEXITED(status) &&
                    WEXITSTATUS(status) == 86,
                "Synchronous providers cannot reclaim their owner or requesting Context");
    }
}
#endif
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        require(argc == 2, "Specify one Context Fix service contract");
        const auto contract = std::string_view(argv[1]);
        if (contract == "defaults") {
            defaults();
        } else if (contract == "prepared") {
            prepared();
        } else if (contract == "failures") {
            failures();
        } else if (contract == "conversions") {
            conversions();
        } else if (contract == "containers") {
            containers();
        } else if (contract == "ownership") {
            ownership();
#if defined(TEAQL_TEST_ENTROPY_CONTROL)
        } else if (contract == "entropy") {
            entropy(false);
        } else if (contract == "entropy_failure") {
            entropy(true);
#endif
#if defined(__unix__)
        } else if (contract == "reentrant_close") {
            reentrant_close();
#endif
        } else {
            throw std::invalid_argument("Unknown Context Fix service contract");
        }
        std::cout << "Rust 8.2.0 Context Fix service passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
