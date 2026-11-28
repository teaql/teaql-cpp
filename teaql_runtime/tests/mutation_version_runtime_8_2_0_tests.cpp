#include "../../tests/support/audited_save_fixture.hpp"
#include <teaql/runtime/detail/mutation_version.hpp>
#include <teaql/runtime/i18n.hpp>
#include <array>
#include <iostream>
#include <limits>

namespace {
using namespace teaql;
using Access = detail::EntityDataServiceAccess;
using Executor = mutation_fixture::Executor;
constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
constexpr auto minimum = std::numeric_limits<std::int64_t>::min();

void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

struct Controls {
    mutable unsigned hooks = 0, policies = 0;
    std::optional<std::int64_t> hook_version, policy_version;
    bool hook_soft = false;
};

struct Behavior final : EntityDataServiceBehavior {
    Controls& control;

    explicit Behavior(Controls& value) : control(value) {}

    RuntimeHookResult
    before_update(Memory resource, const UserContext&, UpdateCommand& command) const override {
        ++control.hooks;
        if (control.hook_version) {
            command.expected_version_value = control.hook_version;
        }
        return RuntimeHookResult::ok(resource, {});
    }

    RuntimeHookResult
    before_delete(Memory resource, const UserContext&, DeleteCommand& command) const override {
        ++control.hooks;
        if (control.hook_version) {
            command.expected_version_value = control.hook_version;
        }
        if (control.hook_soft) {
            command.soft_delete = true;
        }
        return RuntimeHookResult::ok(resource, {});
    }

    RuntimeHookResult
    before_recover(Memory resource, const UserContext&, RecoverCommand& command) const override {
        ++control.hooks;
        if (control.hook_version) {
            command.expected_version = *control.hook_version;
        }
        return RuntimeHookResult::ok(resource, {});
    }
};

struct Policy final : RequestPolicy {
    Controls& control;

    explicit Policy(Controls& value) : control(value) {}

    RuntimeHookResult
    enforce_update(Memory resource, const UserContext&, UpdateCommand& command) const override {
        ++control.policies;
        if (control.policy_version) {
            command.expected_version_value = control.policy_version;
        }
        return RuntimeHookResult::ok(resource, {});
    }

    RuntimeHookResult
    enforce_delete(Memory resource, const UserContext&, DeleteCommand& command) const override {
        ++control.policies;
        if (control.policy_version) {
            command.expected_version_value = control.policy_version;
        }
        return RuntimeHookResult::ok(resource, {});
    }

    RuntimeHookResult
    enforce_recover(Memory resource, const UserContext&, RecoverCommand& command) const override {
        ++control.policies;
        if (control.policy_version) {
            command.expected_version = *control.policy_version;
        }
        return RuntimeHookResult::ok(resource, {});
    }
};

struct Fixture {
    GlobalContext global;
    Controls control;
    decltype(global.make_user_context()) user_context = global.make_user_context();
    Memory resource = user_context->memory_resource();
    mutation_fixture::State& state = user_context->make<mutation_fixture::State>();
    Executor& executor = user_context->make_resource<Executor>(state);
    EntityDataService<Executor>* service = nullptr;

    Fixture() {
        user_context->disable_sql_log();
        auto& metadata = user_context->make<InMemoryMetadataStore>();
        metadata.register_entity(audited_fixture::Model::entity_descriptor(resource));
        user_context->set_metadata(*user_context, metadata);
        auto& behavior = user_context->make_resource<Behavior>(control);
        auto& behaviors = user_context->make<InMemoryEntityDataServiceBehaviorRegistry>();
        behaviors.register_behavior("Order", *user_context, behavior);
        user_context->set_entity_data_service_behavior_registry(*user_context, behaviors);
        auto& policy = user_context->make_resource<Policy>(control);
        user_context->set_request_policy(*user_context, policy);
        auto& sink = user_context->make_resource<mutation_fixture::Sink>(state);
        user_context->set_event_sink(*user_context, sink);
        service = &EntityDataService<Executor>::for_executor(
            *user_context, "Order", *user_context, executor);
        require(bool(Access::bind_mutation_intent(*service, "Verify runtime version admission")),
                "The private command path has explicit business intent");
    }
};

void finding(const RuntimeError& error, CheckRule rule, std::int64_t version, Memory resource) {
    require(error.kind() == RuntimeError::Kind::Check && error.check_results().size() == 1,
            "A lifecycle error is one structured Checker finding");
    const auto& result = error.check_results().front();
    require(result.rule == rule && result.location.model_path(resource) == "version" &&
                result.entity_type && *result.entity_type == "Order" && result.input_value &&
                result.input_value->try_i64() == version && result.message &&
                !result.message->empty(),
            "The finding preserves its rule, field, entity, raw input and diagnostic");
}

enum class Action { Update, Delete, Recover };

void callback_order(Action action) {
    for (unsigned stage = 0; stage != 3; ++stage) {
        Fixture fixture;
        auto r = fixture.resource;
        if (stage == 1) {
            fixture.control.hook_version = 0;
        } else if (stage == 2) {
            fixture.control.policy_version = 0;
        }
        auto original = stage == 0                  ? std::int64_t(0)
                        : action == Action::Recover ? std::int64_t(-2)
                                                    : std::int64_t(1);
        auto check = [&](const auto& result) {
            require(!result, "Invalid initial or rewritten versions reject the operation");
            finding(result.error().runtime_error(),
                    action == Action::Delete ? CheckRule::InvalidDeletionState
                                             : CheckRule::InvalidVersionState,
                    0,
                    r);
            require(fixture.control.hooks == unsigned(stage != 0) &&
                        fixture.control.policies == unsigned(stage == 2) &&
                        fixture.state.requests.empty() && fixture.state.queries.empty() &&
                        fixture.state.events.empty(),
                    "No later callback, read, write or audit runs after version rejection");
        };
        if (action == Action::Update) {
            UpdateCommand command(std::allocator_arg, Allocator(r), "Order", std::uint64_t(7));
            command.expected_version(original).value("name", "edited");
            check(Access::update_internal(*fixture.service, command).wait());
            require(command.expected_version_value == original,
                    "Callbacks never mutate caller-owned input");
        } else if (action == Action::Delete) {
            DeleteCommand command(std::allocator_arg, Allocator(r), "Order", std::uint64_t(7));
            command.expected_version(original);
            check(Access::delete_internal(*fixture.service, command).wait());
        } else {
            RecoverCommand command(
                std::allocator_arg, Allocator(r), "Order", std::uint64_t(7), original);
            check(Access::recover_internal(*fixture.service, command).wait());
        }
    }
}

void prepared_and_batch() {
    Fixture fixture;
    auto r = fixture.resource;
    BatchUpdateCommand batch(std::allocator_arg, Allocator(r), "Order");
    batch.update_fields.emplace_back("name");
    for (auto version : {std::int64_t(1), maximum}) {
        batch.batch_ids.emplace_back(std::uint64_t(batch.batch_ids.size() + 1));
        batch.batch_values.emplace_back();
        batch.batch_values.back().fields.emplace(String("name", r), Value(r, "edited"));
        batch.batch_expected_versions.emplace_back(version);
    }
    auto& result = Access::execute_prepared_batch_update(*fixture.service, batch).wait();
    require(!result && fixture.state.requests.empty(),
            "Every batch version is checked before its first write");
    finding(result.error().runtime_error(), CheckRule::VersionExhausted, maximum, r);
    batch.batch_expected_versions[1] = 5;
    auto& valid = Access::execute_prepared_batch_update(*fixture.service, batch).wait();
    require(valid && fixture.state.events.size() == 2 &&
                fixture.state.events[0].new_values->at(String("version", r)).try_i64() == 2 &&
                fixture.state.events[1].new_values->at(String("version", r)).try_i64() == 6,
            "Batch audits use the captured checked successors");
}

void hard_delete() {
    Fixture fixture;
    auto r = fixture.resource;
    DeleteCommand command(std::allocator_arg, Allocator(r), "Order", std::uint64_t(7));
    command.hard_delete().expected_version(-2);
    auto& result = Access::delete_internal(*fixture.service, command).wait();
    require(result && fixture.state.requests.size() == 1,
            "Explicit hard deletion can target a tombstone");
    fixture.control.hook_soft = true;
    auto& rejected = Access::delete_internal(*fixture.service, command).wait();
    require(!rejected && fixture.state.requests.size() == 1 && fixture.control.policies == 1,
            "A hook changing hard deletion to soft deletion must pass lifecycle validation");
}

void graphs() {
    Fixture fixture;
    auto r = fixture.resource;
    GraphNode root(std::allocator_arg, Allocator(r), "Order");
    root.value("id", std::uint64_t(7)).value("version", std::int64_t(1));
    root.set_comment("Inspect complete graph versions before reads");
    GraphNode child(std::allocator_arg, Allocator(r), "Order");
    child.value("id", std::uint64_t(8)).value("version", maximum);
    root.relation("children", std::move(child));
    auto& planned = fixture.service->plan_graph(std::move(root)).wait();
    require(!planned && fixture.state.queries.empty(),
            "A nested invalid update rejects before planner reads");
    finding(planned.error().runtime_error(), CheckRule::VersionExhausted, maximum, r);
    GraphNode node(std::allocator_arg, Allocator(r), "Order");
    node.value("id", std::uint64_t(7)).value("version", std::int64_t(0));
    require(bool(detail::mutation_version::graph_input(*fixture.user_context, node)),
            "An unclassified preassigned-ID zero version retains its create path");
    node.dirty_fields.emplace(r);
    node.dirty_fields->emplace("name");
    require(!detail::mutation_version::graph_input(*fixture.user_context, node),
            "Known update intent makes zero an invalid original version");
    node.operation = GraphOperation::Create;
    require(bool(detail::mutation_version::graph_input(*fixture.user_context, node)),
            "Explicit create keeps its role");
    node.operation = GraphOperation::Reference;
    node.value("version", minimum);
    require(bool(detail::mutation_version::graph_input(*fixture.user_context, node)),
            "References need no mutation successor");
}

void ledger_before_policy() {
    for (auto version : {std::int64_t(0), maximum}) {
        Fixture fixture;
        auto r = fixture.resource;
        unsigned reviews = 0;
        auto registry = fixture.user_context->make_ref<FunctionMutationPolicyRegistry>(
            [&](Memory, std::string_view) -> std::optional<MutationPolicyBorrow> {
                ++reviews;
                return {};
            });
        fixture.user_context->set_mutation_policy_registry(registry);
        auto& root = fixture.user_context->make<EntityRuntimeState>();
        EntityKey key(std::allocator_arg, Allocator(r), "Order", Value(r, std::uint64_t(7)));
        root.set_original_version(key, version);
        root.set(key, "name", Value(r, "edited"));
        audited_fixture::Model model(std::allocator_arg, Allocator(r));
        model.values.fields.emplace(String("id", r), Value(r, std::uint64_t(7)));
        model.values.fields.emplace(String("version", r), Value(r, version));
        model.values.fields.emplace(String("name", r), Value(r, "edited"));
        model.runtime.emplace(std::allocator_arg, Allocator(r), root);
        Audited<audited_fixture::Model> audited(std::allocator_arg,
                                                Allocator(r),
                                                std::move(model),
                                                "Reject invalid finalized ledger versions");
        ResourceBorrow<Executor> borrowed(
            std::allocator_arg, Allocator(r), fixture.executor, detail::resource_arena(r));
        auto& result = save_audited_ledger_entity_with_executor(
                           std::move(audited), *fixture.user_context, borrowed)
                           .wait();
        require(
            !result && reviews == 0 && fixture.state.requests.empty() &&
                fixture.state.queries.empty(),
            "The audited outer-executor entry rejects an invalid ledger before Policy and provider activity");
        finding(result.error(),
                version == 0 ? CheckRule::InvalidVersionState : CheckRule::VersionExhausted,
                version,
                r);
    }
}

void audit() {
    Fixture fixture;
    auto r = fixture.resource;
    for (auto version : {minimum, minimum + 1, std::int64_t(0), std::int64_t(1)}) {
        auto result = RawAuditEvent::recovered_with_old_values(
            r, "Order", Value(r, std::uint64_t(7)), version, {});
        require(!result && result.error().version() == version,
                "Audit construction is fallible before allocation or arithmetic");
    }
    auto result = RawAuditEvent::recovered_with_old_values(
        r, "Order", Value(r, std::uint64_t(7)), minimum + 2, {});
    require(result && result.value().new_values->at(String("version", r)).try_i64() == maximum,
            "Recovery audit retains the last representable successor");
    RecoverCommand command(std::allocator_arg, Allocator(r), "Order", std::uint64_t(7), -2);
    command.audit_as("Retain explicit recovery lineage");
    auto& recovered = Access::recover_internal(*fixture.service, command).wait();
    require(recovered && fixture.state.events.size() == 1 &&
                fixture.state.events.front().trace_chain.size() == command.trace_chain.size() &&
                fixture.state.events.front().trace_chain.front().comment ==
                    "Retain explicit recovery lineage",
            "Recovery delivery preserves its actual command lineage");
}

void translation() {
    Fixture fixture;
    auto r = fixture.resource;
    auto catalog = I18nCatalog::builtin(r);
    for (auto rule : {CheckRule::InvalidDeletionState,
                      CheckRule::InvalidVersionState,
                      CheckRule::VersionExhausted}) {
        auto location = ObjectLocation::root(r);
        location.member("version");
        CheckResult result(std::allocator_arg, Allocator(r), rule, location);
        auto message = catalog.translate_check_result(r, Language::English, result);
        require(
            !message.empty() && !message.starts_with("checker.") &&
                message.find("{location}") == String::npos,
            "New runtime rules render natural-language messages without missing-key or index failures");
        require(!wire_id(rule).empty() && !debug_name(rule).empty(),
                "New rules have stable wire and diagnostic names");
    }
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Select one runtime version contract");
        std::string_view contract(argv[1]);
        if (contract == "update") {
            callback_order(Action::Update);
        } else if (contract == "delete") {
            callback_order(Action::Delete);
        } else if (contract == "recover") {
            callback_order(Action::Recover);
        } else if (contract == "batch") {
            prepared_and_batch();
        } else if (contract == "hard_delete") {
            hard_delete();
        } else if (contract == "graph") {
            graphs();
        } else if (contract == "ledger") {
            ledger_before_policy();
        } else if (contract == "audit") {
            audit();
        } else if (contract == "translation") {
            translation();
        } else {
            throw std::runtime_error("Unknown runtime version contract");
        }
        std::cout << "PASS " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
