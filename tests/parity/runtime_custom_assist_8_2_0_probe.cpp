#include "../../measurements/migration/2026_11_23_rust_8_2_0/m6_runtime_custom_assist_plain_examples.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
namespace domain = cpp_request_execution_8_2_0;
namespace help = domain::assist_runtime;

static void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

static String fixture(Memory memory, const char* variable) {
    const auto* path = std::getenv(variable);
    check(path != nullptr, "Require the bound SQLite fixture");
    std::ifstream stream(path, std::ios::binary);
    check(bool(stream), "Read the bound SQLite fixture");
    String source(memory);
    source.assign(std::istreambuf_iterator<char>(stream), {});
    return source;
}

class DelegationChecker final : public Checker {
public:
    using allocator_type = Allocator;
    static constexpr std::array<std::string_view, 1> managed{"managed"};
    static constexpr std::array<std::string_view, 1> custom{"custom"};
    mutable std::array<std::size_t, 8> calls{};
    mutable std::array<bool, 2> changed_flags{};

    DelegationChecker(std::allocator_arg_t,
                      Allocator,
                      const UserContext& user_context,
                      EntityValues& values,
                      const ObjectLocation& location,
                      CheckResults& results)
        : user_context_(&user_context), values_(&values), location_(&location), results_(&results) {
    }

    std::string_view entity() const override {
        ++calls[0];
        return "Delegation";
    }

    std::span<const std::string_view> managed_context_fields() const override {
        ++calls[1];
        return managed;
    }

    std::span<const std::string_view> custom_context_fields() const override {
        ++calls[2];
        return custom;
    }

    void check_and_fix(const UserContext& user_context,
                       EntityValues& values,
                       const ObjectLocation& location,
                       CheckResults& results) const override {
        same_arguments(user_context, values, location, results);
        ++calls[3];
        Checker::required(values, "missing", location, results);
    }

    void check_and_fix_for_mutation(const UserContext& user_context,
                                    EntityValues& values,
                                    const ObjectLocation& location,
                                    CheckResults& results,
                                    bool changed) const override {
        same_arguments(user_context, values, location, results);
        check(calls[4] < changed_flags.size(), "Bound the actual mutation dispatch calls");
        changed_flags[calls[4]++] = changed;
        Checker::required(values, "missing", location, results);
    }

    void required(const EntityValues& values,
                  std::string_view field,
                  const ObjectLocation& location,
                  CheckResults& results) const override {
        ++calls[5];
        Checker::required(values, field, location, results);
    }

    void min_string_length(const EntityValues& values,
                           std::string_view field,
                           std::size_t length,
                           const ObjectLocation& location,
                           CheckResults& results) const override {
        ++calls[6];
        Checker::min_string_length(values, field, length, location, results);
    }

    void max_string_length(const EntityValues& values,
                           std::string_view field,
                           std::size_t length,
                           const ObjectLocation& location,
                           CheckResults& results) const override {
        ++calls[7];
        Checker::max_string_length(values, field, length, location, results);
    }

private:
    void same_arguments(const UserContext& user_context,
                        EntityValues& values,
                        const ObjectLocation& location,
                        CheckResults& results) const {
        check(&user_context == user_context_ && &values == values_ && &location == location_ &&
                  &results == results_,
              "The emitted decorator preserves the original invocation objects");
    }

    const UserContext* user_context_;
    EntityValues* values_;
    const ObjectLocation* location_;
    CheckResults* results_;
};

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        {
            auto user_context = global.make_user_context();
            auto memory = user_context->memory_resource();
            auto connection = user_context->make_resource_ref<SqliteConnection>();
            auto* database = user_context->get(connection).native_handle();
            auto schema = fixture(memory, "TEAQL_REQUEST_SCHEMA");
            auto rows = fixture(memory, "TEAQL_REQUEST_ROWS");
            check(sqlite3_exec(database, schema.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK &&
                      sqlite3_exec(database, rows.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK,
                  "Initialize the original physical model fixture");
            auto original = domain::require_value(
                domain::serviceRuntimeFromConnection(*user_context, connection));
            user_context->with_active_root("Platform", 1);
            auto& baseline = domain::checkerRegistry(*user_context);
            std::size_t checker_calls = 0;
            help::CheckerObservation observation(
                std::allocator_arg, Allocator(memory), [&](std::string_view) {
                    ++checker_calls;
                });
            auto observed = help::installGeneratedCheckerObservation(*user_context, observation);
            std::size_t model_count = 0;
            for (const auto* descriptor : user_context->all_entities()) {
                auto expected = baseline.checker(memory, descriptor->name);
                auto actual = user_context->get(observed).checker(memory, descriptor->name);
                check(bool(expected) == bool(actual),
                      "All generated Checker entries are preserved");
                if (expected) {
                    check(expected->get().entity() == actual->get().entity(),
                          "A decorated Checker retains its canonical entity");
                    EntityValues before(std::allocator_arg, Allocator(memory));
                    EntityValues after(std::allocator_arg, Allocator(memory));
                    auto location = ObjectLocation::root(memory);
                    CheckResults expected_results(memory), actual_results(memory);
                    expected->get().check_and_fix(
                        *user_context, before, location, expected_results);
                    actual->get().check_and_fix(*user_context, after, location, actual_results);
                    check(expected_results == actual_results,
                          "Generated Checker findings retain complete delegated results");
                    ++model_count;
                }
            }
            check(model_count == 7 && checker_calls == model_count,
                  "Observation retains all seven original generated model Checkers");
            EntityValues values(std::allocator_arg, Allocator(memory));
            values.insert_named("name", Value(memory, "xy"));
            auto location = ObjectLocation::root(memory).member("delegation");
            CheckResults results(memory);
            auto& inner =
                user_context->make<DelegationChecker>(*user_context, values, location, results);
            auto& registry = user_context->make<InMemoryCheckerRegistry>();
            registry.register_checker(*user_context, inner);
            auto borrowed = registry.checker(memory, "Delegation");
            check(bool(borrowed), "Retain the checked inner resource");
            auto& decorator = user_context->make<help::ObservedChecker>(*borrowed, observation);
            check(decorator.entity() == "Delegation" &&
                      decorator.managed_context_fields().data() ==
                          DelegationChecker::managed.data() &&
                      decorator.custom_context_fields().data() == DelegationChecker::custom.data(),
                  "The decorator forwards identity and original managed/custom declarations");
            inner.Checker::required(values, "already_missing", location, results);
            decorator.check_and_fix(*user_context, values, location, results);
            decorator.check_and_fix_for_mutation(*user_context, values, location, results, false);
            decorator.check_and_fix_for_mutation(*user_context, values, location, results, true);
            decorator.required(values, "missing", location, results);
            decorator.min_string_length(values, "name", 3, location, results);
            decorator.max_string_length(values, "name", 1, location, results);
            check(results.size() == 7 && inner.calls[1] == 1 && inner.calls[2] == 1 &&
                      inner.calls[3] == 1 && inner.calls[4] == 2 && inner.calls[5] == 1 &&
                      inner.calls[6] == 1 && inner.calls[7] == 1 &&
                      inner.changed_flags == std::array{false, true} &&
                      checker_calls == model_count + 3,
                  "Every entry point delegates without clearing prior findings or changing flags");
            std::size_t metadata_calls = 0;
            String backend(memory);
            using Executor = domain::ServiceRuntimeExecutor;
            Executor::QueryMetadataObserver metadata_observation(
                std::allocator_arg, Allocator(memory), [&](const ExecutionMetadata& metadata) {
                    ++metadata_calls;
                    backend.assign(metadata.backend);
                });
            auto configured = help::installQueryMetadataObservation(
                *user_context, std::move(metadata_observation));
            check(&user_context->get(original) != &user_context->get(configured),
                  "Metadata configuration preserves the original executor value");
            check(user_context->get(original).transport.connection().native_handle() ==
                      user_context->get(configured).transport.connection().native_handle(),
                  "The configured copy retains the existing SQLite provider");
            user_context->set_sql_log_options(SqlLogOptions::select_only());
            auto Q = user_context->queries<domain::query_factory>();
            auto& loaded = domain::require_value(
                Q.people()
                    .selectId()
                    .comment("Execute the current runtime-customization example")
                    .purpose("Verify trusted metadata registration delegates through UserContext")
                    .executeForList(*user_context)
                    .wait());
            check(loaded.len() > 0 && metadata_calls > 0 && backend == "sqlite" &&
                      !user_context->sql_logs().empty(),
                  "A generated Context-only query executes through the observed provider");
        }
        check(global.live_user_bytes() == 0,
              "All example resources are reclaimed at Context close");
        std::pmr::set_default_resource(previous);
        std::cout << "Current runtime customization Assist passed\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
