#include <cpp_graph_save.hpp>
#include <teaql/runtime/transaction.hpp>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
using namespace cpp_graph_save;

namespace {
const Json& field(const Json& object, std::string_view key) {
    const auto& values = std::get<Json::Object>(object.data);
    auto found = values.find(key);
    if (found == values.end()) {
        throw std::runtime_error("A required graph fixture field is absent");
    }
    return found->second;
}

std::string_view text(const Json& object, std::string_view key) {
    return std::get<String>(field(object, key).data);
}

template <class T>
Json optional(Memory r, const std::optional<T>& value) {
    return value ? Json(r, *value) : Json(r);
}

Json::Array strings(Memory r, const Vector<String>& values) {
    Json::Array out(r);
    for (const auto& value : values) {
        out.emplace_back(value);
    }
    return out;
}

void number(String& target, auto value) {
    std::array<char, 32> buffer{};
    auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    if (result.ec != std::errc{}) {
        throw std::runtime_error("The graph fixture identity must fit its trace buffer");
    }
    target.append(buffer.data(), result.ptr);
}

struct State {
    using allocator_type = Allocator;
    String mode;
    Vector<String> checks, resolutions, execution_ids;
    Json::Array plans, audits, inside;

    State(std::allocator_arg_t, Allocator a, std::string_view mode)
        : mode(mode, a.resource()), checks(a.resource()), resolutions(a.resource()),
          execution_ids(a.resource()), plans(a.resource()), audits(a.resource()),
          inside(a.resource()) {}

    Memory memory_resource() const {
        return mode.get_allocator().resource();
    }
};

template <class T>
void trace(State& state, std::string_view prefix, const T& entity, CheckObjectStatus status) {
    String result(prefix, state.memory_resource());
    result += T::ENTITY_NAME;
    result += ':';
    number(result, entity.id());
    result += ':';
    result += check_object_status_name(status);
    result += ':';
    if constexpr (std::same_as<T, Document>) {
        result += entity.name();
    } else {
        result += entity.note();
        result += ':';
        number(result, entity.quantity());
    }
    state.checks.emplace_back(std::move(result));
}

class DocumentLogic final : public DocumentCheckerLogic {
public:
    DocumentLogic(std::allocator_arg_t, Allocator a, State& state)
        : DocumentCheckerLogic(std::allocator_arg, a), state_(state) {}

    void fixDocument(const UserContext&,
                     Document& entity,
                     CheckObjectStatus status,
                     const ObjectLocation&,
                     CheckResults&) const override {
        trace(state_, "fix:", entity, status);
    }

    void checkDocument(const UserContext&,
                       const Document& entity,
                       CheckObjectStatus status,
                       const ObjectLocation&,
                       CheckResults&) const override {
        trace(state_, "check:", entity, status);
    }

private:
    State& state_;
};

class EntryLogic final : public EntryCheckerLogic {
public:
    EntryLogic(std::allocator_arg_t, Allocator a, State& state)
        : EntryCheckerLogic(std::allocator_arg, a), state_(state) {}

    void fixEntry(const UserContext&,
                  Entry& entity,
                  CheckObjectStatus status,
                  const ObjectLocation&,
                  CheckResults&) const override {
        trace(state_, "fix:", entity, status);
        if (state_.mode == "repair" && entity.note() == "repair") {
            entity.updateNote("fixed");
        }
    }

    void checkEntry(const UserContext&,
                    const Entry& entity,
                    CheckObjectStatus status,
                    const ObjectLocation& location,
                    CheckResults& results) const override {
        trace(state_, "check:", entity, status);
        if (state_.mode == "checker" && entity.id() == 21) {
            results.emplace_back(
                CheckResult::required(memory_resource(),
                                      detail::clone_in(memory_resource(), location).member("note"))
                    .with_message("The entry requires application approval"));
        }
    }

private:
    State& state_;
};

class Resolver final : public ContextFixResolver {
public:
    using allocator_type = Allocator;

    Resolver(std::allocator_arg_t, Allocator, State& state) : state_(state) {}

    Memory memory_resource() const {
        return state_.memory_resource();
    }

    Result<Value, ContextFixError> resolve(const UserContext& user_context,
                                           const ContextFixInput& input) const override {
        auto r = user_context.memory_resource();
        String entry(input.entity, r);
        entry += ':';
        entry += input.field;
        entry += ':';
        entry += input.function;
        entry += ':';
        entry += check_object_status_name(input.status);
        entry += ':';
        for (std::size_t i = 0; i < input.arguments.size(); ++i) {
            if (i != 0) {
                entry += '|';
            }
            entry += input.arguments[i];
        }
        state_.resolutions.emplace_back(std::move(entry));
        if (input.function != "actorName") {
            return Result<Value, ContextFixError>::err(r, {});
        }
        return Result<Value, ContextFixError>::ok(
            r, Value(r, input.arguments.empty() ? std::string_view{} : input.arguments.front()));
    }

private:
    State& state_;
};

std::string_view kind(MutationOperationKind value) {
    switch (value) {
    case MutationOperationKind::Create:
        return "Create";
    case MutationOperationKind::Update:
        return "Update";
    case MutationOperationKind::Delete:
        return "Delete";
    case MutationOperationKind::Recover:
        return "Recover";
    }
    throw std::runtime_error("Unknown graph operation kind");
}

class Policy final : public MutationPolicy {
public:
    using allocator_type = Allocator;

    Policy(std::allocator_arg_t, Allocator, State& state) : state_(state) {}

    Memory memory_resource() const {
        return state_.memory_resource();
    }

    MutationPolicyIdentity identity(Memory r) const override {
        return MutationPolicyIdentity(
            std::allocator_arg, Allocator(r), "graph-save", "1", "graph-save-fixture-v1");
    }

    MutationDecision review(Memory r, const UserContext&, const MutationPlan& plan) const override {
        Json::Array operations(r);
        for (const auto& operation : plan.operations) {
            auto item = detail::model_json(r);
            auto changed = detail::model_json(r);
            for (const auto& [name, value] : operation.changed_values) {
                detail::model_put(changed, name, value.to_json_value(r));
            }
            detail::model_put(item, "kind", kind(operation.kind));
            detail::model_put(item, "entity", operation.entity.entity);
            detail::model_put(item, "id", operation.entity.id.to_json_value(r));
            detail::model_put(item, "version", optional(r, operation.original_version));
            detail::model_put(item, "values", changed);
            operations.emplace_back(std::move(item));
        }
        auto item = detail::model_json(r);
        detail::model_put(item, "root", plan.root_entity_type);
        detail::model_put(item, "request", plan.request_key);
        detail::model_put(item, "reason", optional(r, plan.audit_reason));
        detail::model_put(item, "executionPresent", !plan.execution_id.empty());
        detail::model_put(item, "operations", operations);
        state_.plans.emplace_back(std::move(item));
        state_.execution_ids.emplace_back(plan.execution_id);
        if (state_.mode == "deny") {
            Vector<String> fields(r);
            fields.emplace_back("entry_list");
            return MutationDecision::deny(
                r, "GRAPH_DENIED", "Application denied this graph", fields);
        }
        return MutationDecision::allow(r);
    }

private:
    State& state_;
};

class Registry final : public MutationPolicyRegistry {
public:
    using allocator_type = Allocator;

    Registry(std::allocator_arg_t, Allocator a, UserContext& user_context, const Policy& policy)
        : policy_(std::allocator_arg,
                  a,
                  policy,
                  detail::resource_arena(user_context.memory_resource())) {}

    Memory memory_resource() const {
        return policy_.memory_resource();
    }

    std::optional<MutationPolicyBorrow> resolve(Memory r, std::string_view) const override {
        return MutationPolicyBorrow(std::allocator_arg, Allocator(r), policy_);
    }

private:
    MutationPolicyBorrow policy_;
};

void execute(sqlite3* database, const char* sql) {
    if (sqlite3_exec(database, sql, nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

Json rows(Memory r, sqlite3* database) {
    auto output = detail::model_json(r);
    for (const auto* table : {"documents", "entries"}) {
        bool documents = std::string_view(table) == "documents";
        auto sql =
            documents
                ? "SELECT id,tenant,name,created_by,stamp,version FROM document_data ORDER BY id"
                : "SELECT id,document,note,quantity,created_by,stamp,version FROM entry_data ORDER BY id";
        sqlite3_stmt* raw = nullptr;
        if (sqlite3_prepare_v2(database, sql, -1, &raw, nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw, sqlite3_finalize);
        Json::Array values(r);
        int status;
        while ((status = sqlite3_step(statement.get())) == SQLITE_ROW) {
            Json::Array value(r);
            for (int i = 0; i < sqlite3_column_count(statement.get()); ++i) {
                if (i < 2 || i == sqlite3_column_count(statement.get()) - 1 ||
                    (!documents && i == 3)) {
                    value.emplace_back(std::int64_t(sqlite3_column_int64(statement.get(), i)));
                } else {
                    auto data = sqlite3_column_text(statement.get(), i);
                    auto count = sqlite3_column_bytes(statement.get(), i);
                    value.emplace_back(
                        std::string_view(reinterpret_cast<const char*>(data), count));
                }
            }
            values.emplace_back(std::move(value));
        }
        if (status != SQLITE_DONE) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        detail::model_put(output, table, values);
    }
    detail::model_put(output, "autocommit", sqlite3_get_autocommit(database) != 0);
    return output;
}

std::string_view kind(RawAuditEventKind value) {
    switch (value) {
    case RawAuditEventKind::Created:
        return "Created";
    case RawAuditEventKind::Updated:
        return "Updated";
    case RawAuditEventKind::Deleted:
        return "Deleted";
    case RawAuditEventKind::Recovered:
        return "Recovered";
    default:
        throw std::runtime_error("Unexpected bootstrap event in application graph Save");
    }
}

std::string_view kind(TraceKind value) {
    switch (value) {
    case TraceKind::Operation:
        return "Operation";
    case TraceKind::Request:
        return "Request";
    case TraceKind::Relation:
        return "Relation";
    case TraceKind::Entity:
        return "Entity";
    case TraceKind::Provider:
        return "Provider";
    case TraceKind::Sql:
        return "Sql";
    case TraceKind::Comment:
        return "Comment";
    case TraceKind::Purpose:
        return "Purpose";
    case TraceKind::AuditReason:
        return "AuditReason";
    }
    throw std::runtime_error("Unknown trace kind");
}

Json governance(Memory r, const MutationGovernanceSnapshot& snapshot, const State& state) {
    auto out = detail::model_json(r);
    detail::model_put(out,
                      "executionMatchesPolicy",
                      std::ranges::any_of(state.execution_ids, [&](const auto& id) {
                          return id == snapshot.execution_id;
                      }));
    detail::model_put(out, "request", snapshot.request_key);
    detail::model_put(out,
                      "source",
                      snapshot.source == MutationPolicySource::Customer ? "Customer"
                                                                        : "GeneratedDefault");
    detail::model_put(
        out,
        "approval",
        snapshot.approval_status == MutationPolicyApprovalStatus::Approved  ? "Approved"
        : snapshot.approval_status == MutationPolicyApprovalStatus::Missing ? "Missing"
                                                                            : "NotApplicable");
    detail::model_put(out, "warnings", strings(r, snapshot.warning_codes));
    auto policy = Json(r);
    if (snapshot.policy) {
        policy = detail::model_json(r);
        detail::model_put(policy, "id", snapshot.policy->id);
        detail::model_put(policy, "version", snapshot.policy->version);
        detail::model_put(policy, "fingerprint", snapshot.policy->fingerprint);
    }
    detail::model_put(out, "policy", policy);
    Json::Array operations(r);
    for (const auto& operation : snapshot.operations) {
        auto item = detail::model_json(r);
        detail::model_put(item, "kind", kind(operation.kind));
        detail::model_put(item, "entity", operation.entity.entity);
        detail::model_put(item, "id", operation.entity.id.to_json_value(r));
        detail::model_put(item, "fields", strings(r, operation.changed_fields));
        operations.emplace_back(std::move(item));
    }
    detail::model_put(out, "operations", operations);
    return out;
}

class Sink final : public SafeAuditEventSink {
public:
    using allocator_type = Allocator;

    Sink(std::allocator_arg_t, Allocator, State& state, sqlite3* database)
        : state_(state), database_(database) {}

    Memory memory_resource() const {
        return state_.memory_resource();
    }

    Result<std::monostate, RuntimeError>
    on_safe_event(Memory r, const UserContext&, const SafeAuditEvent& event) const override {
        Json::Array fields(r), trace(r);
        for (const auto& field : event.fields) {
            auto item = detail::model_json(r);
            detail::model_put(item, "name", field.name);
            detail::model_put(item, "value", optional(r, field.value));
            detail::model_put(item, "masked", field.masked);
            detail::model_put(item, "truncated", field.truncated);
            detail::model_put(item, "rawLength", optional(r, field.raw_length));
            detail::model_put(item, "outputLength", optional(r, field.output_length));
            detail::model_put(item, "maskReason", optional(r, field.mask_reason));
            detail::model_put(item, "truncateReason", optional(r, field.truncate_reason));
            fields.emplace_back(std::move(item));
        }
        for (const auto& frame : event.trace_chain) {
            auto item = detail::model_json(r);
            detail::model_put(item, "kind", kind(frame.kind));
            detail::model_put(item, "entity", frame.entity_type);
            detail::model_put(item, "id", optional(r, frame.entity_id));
            detail::model_put(item, "comment", frame.comment);
            trace.emplace_back(std::move(item));
        }
        auto item = detail::model_json(r);
        detail::model_put(item, "kind", kind(event.kind));
        detail::model_put(item, "entity", event.entity);
        detail::model_put(item, "id", optional(r, event.entity_id));
        detail::model_put(item, "fields", fields);
        detail::model_put(item, "trace", trace);
        detail::model_put(item,
                          "governance",
                          event.mutation_governance
                              ? governance(r, *event.mutation_governance, state_)
                              : Json(r));
        detail::model_put(item, "bootstrapAbsent", !event.bootstrap_audit);
        detail::model_put(item, "stored", rows(r, database_));
        state_.audits.emplace_back(std::move(item));
        if (state_.mode == "audit") {
            return Result<std::monostate, RuntimeError>::err(
                r, RuntimeError::event(r, "Application audit delivery failed"));
        }
        return Result<std::monostate, RuntimeError>::ok(r, {});
    }

private:
    State& state_;
    sqlite3* database_;
};

Json error(Memory r, const RuntimeError& value) {
    std::string_view name;
    Json::Array findings(r);
    Json cause(r);
    switch (value.kind()) {
    case RuntimeError::Kind::Check:
        name = "Check";
        for (const auto& finding : value.check_results()) {
            findings.emplace_back(finding.to_wire(r, JsonFieldNamingProfile::CamelCase).to_json(r));
        }
        break;
    case RuntimeError::Kind::Policy:
        name = "Policy";
        break;
    case RuntimeError::Kind::Graph:
        name = "Graph";
        break;
    case RuntimeError::Kind::Behavior:
        name = "Behavior";
        break;
    case RuntimeError::Kind::Event:
        name = "Event";
        break;
    case RuntimeError::Kind::OptimisticLockConflict:
        name = "OptimisticLockConflict";
        break;
    case RuntimeError::Kind::AuditAfterCommit:
        name = "AuditAfterCommit";
        cause = error(r, value.audit_after_commit_error());
        break;
    case RuntimeError::Kind::Transaction:
        name = "Transaction";
        break;
    default:
        throw std::runtime_error("An unexpected error escaped the graph fixture");
    }
    auto out = detail::model_json(r);
    detail::model_put(out, "kind", name);
    detail::model_put(out, "human", value.to_string(r));
    detail::model_put(out, "findings", findings);
    detail::model_put(out, "cause", cause);
    return out;
}

Json pending(Memory r, const EntityRuntimeState* ledger) {
    auto out = detail::model_json(r);
    detail::model_put(out, "present", ledger != nullptr);
    Json::Array rows(r);
    bool empty = true;
    if (ledger) {
        auto changes = ledger->current_change_set();
        empty = changes.is_empty();
        for (const auto& [key, values] : changes.changes()) {
            auto row = detail::model_json(r);
            detail::model_put(row, "entity", key.entity);
            detail::model_put(row, "id", key.id.to_json_value(r));
            detail::model_put(
                row, "originalVersion", optional(r, ledger->get_original_version(key)));
            auto fields = detail::model_json(r);
            for (const auto& [name, value] : values.named_entries()) {
                detail::model_put(fields, name, value.to_json_value(r));
            }
            detail::model_put(row, "values", fields);
            rows.emplace_back(std::move(row));
        }
    }
    detail::model_put(out, "empty", empty);
    detail::model_put(out, "changes", rows);
    return out;
}

Json outcome(Memory r, const Result<Document, RuntimeError>& result) {
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", bool(result));
    detail::model_put(out, "id", result ? Json(r, result.value().id()) : Json(r));
    detail::model_put(out, "version", result ? Json(r, result.value().version()) : Json(r));
    detail::model_put(out, "error", result ? Json(r) : error(r, result.error()));
    return out;
}

class OuterBody {
public:
    using allocator_type = Allocator;
    using Output = Result<Document, RuntimeError>;

    OuterBody(std::allocator_arg_t,
              Allocator a,
              const TransactionScope<ServiceRuntimeExecutor>& scope,
              const Document& parent,
              const std::optional<EntityRuntimeState>& ledger,
              State& state,
              bool rollback,
              const UserContext& expected)
        : resource_(a.resource()), scope_(scope), parent_(std::allocator_arg, a, parent),
          ledger_(detail::clone_in(a.resource(), ledger)), state_(state), rollback_(rollback),
          same_context_(&scope.context() == &expected) {}

    std::optional<Output> poll(WakeSignal& wake) {
        if (!save_) {
            save_ = &scope_.save_audited(
                std::move(parent_).audit_as("Save the generated graph operation"));
        }
        forwarding_.attach(save_->wake_signal(), wake);
        auto* result = save_->poll();
        if (!result) {
            return {};
        }
        forwarding_.reset();
        auto snapshot = detail::model_json(resource_);
        detail::model_put(snapshot, "contextSame", same_context_);
        detail::model_put(snapshot, "result", outcome(resource_, *result));
        detail::model_put(snapshot, "pending", pending(resource_, ledger_ ? &*ledger_ : nullptr));
        detail::model_put(snapshot, "auditCount", state_.audits.size());
        state_.inside.emplace_back(std::move(snapshot));
        if (!*result) {
            return Output::err(resource_, detail::clone_in(resource_, result->error()));
        }
        if (rollback_) {
            return Output::err(
                resource_,
                RuntimeError::graph(resource_, "Application requested outer graph rollback"));
        }
        return Output::ok(resource_, detail::clone_in(resource_, result->value()));
    }

    void finish_and_wait() noexcept {
        forwarding_.reset();
    }

    void cancel_and_wait() noexcept {
        forwarding_.reset();
        if (save_) {
            save_->cancel();
        }
    }

private:
    Memory resource_;
    const TransactionScope<ServiceRuntimeExecutor>& scope_;
    Document parent_;
    std::optional<EntityRuntimeState> ledger_;
    State& state_;
    bool rollback_, same_context_;
    AsyncOperation<Output>* save_ = nullptr;
    WakeSignal::Forward forwarding_;
};

Json observe(GlobalContext& global, Memory destination, const Json& fixture) {
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto mode = text(fixture, "mode");
    auto executor = setup(*user_context);
    auto* database = user_context->get(executor).transport.connection().native_handle();
    auto& ids = user_context->make<AtomicCounterIdGenerator>(100);
    user_context->set_internal_id_generator(*user_context, ids);
    execute(
        database,
        "INSERT INTO document_data(id,tenant,name,created_by,stamp,version) VALUES(11,1,'original','seed','old',1);"
        "INSERT INTO entry_data(id,document,note,quantity,created_by,stamp,version) VALUES"
        "(21,11,'existing',1,'seed','old',1),(22,11,'removable',2,'seed','old',1);");
    auto& state = user_context->make<State>(mode);
    auto& registry = user_context->make<InMemoryCheckerRegistry>();
    auto& document_logic = user_context->make<DocumentLogic>(state);
    auto& document_checker = user_context->make<DocumentChecker>(document_logic);
    auto& document_adapter = user_context->make<TypedEntityChecker<Document, DocumentChecker>>(
        *user_context, document_checker);
    registry.register_checker(*user_context, document_adapter);
    auto& entry_logic = user_context->make<EntryLogic>(state);
    auto& entry_checker = user_context->make<EntryChecker>(entry_logic);
    auto& entry_adapter =
        user_context->make<TypedEntityChecker<Entry, EntryChecker>>(*user_context, entry_checker);
    registry.register_checker(*user_context, entry_adapter);
    user_context->set_checker_registry(*user_context, registry);
    auto& resolver = user_context->make<Resolver>(state);
    user_context->set_context_fix_resolver(*user_context, resolver);
    auto& policy = user_context->make<Policy>(state);
    auto& policies = user_context->make<Registry>(*user_context, policy);
    user_context->set_mutation_policy_registry(*user_context, policies);
    auto& sink = user_context->make<Sink>(state, database);
    user_context->set_custom_event_sink(*user_context, sink);
    auto Q = user_context->queries<query_factory>();
    auto& parent = [&]() -> Document& {
        if (mode == "create") {
            auto& value = Q.documents()
                              .comment("Create a generated graph root")
                              .purpose("Qualify mixed graph persistence and governance")
                              .newEntity(*user_context);
            value.updateName("new root").updateStamp("initial");
            return value;
        }
        const auto& result =
            require_value(Q.documents()
                              .withIdIs(11)
                              .comment("Load the complete graph root")
                              .purpose("Qualify mixed graph persistence and governance")
                              .executeForOne(*user_context)
                              .wait());
        if (!result) {
            throw std::runtime_error("The seeded graph root must exist");
        }
        return user_context->make<Document>(*result);
    }();
    const auto& existing_result =
        require_value(Q.entries()
                          .withIdIs(21)
                          .comment("Load the child to update")
                          .purpose("Preserve its authoritative version for graph Save")
                          .executeForOne(*user_context)
                          .wait());
    const auto& removable_result =
        require_value(Q.entries()
                          .withIdIs(22)
                          .comment("Load the child to delete")
                          .purpose("Preserve its authoritative version for graph Save")
                          .executeForOne(*user_context)
                          .wait());
    if (!existing_result || !removable_result) {
        throw std::runtime_error("Both seeded graph children must exist");
    }
    auto& existing = user_context->make<Entry>(*existing_result);
    auto& removable = user_context->make<Entry>(*removable_result);
    auto& added = Q.entries()
                      .comment("Create a child for graph composition")
                      .purpose("Qualify create update and delete in one Save")
                      .newEntity(*user_context);
    added.updateDocumentId(parent.id())
        .updateNote("added")
        .updateQuantity(3)
        .updateStamp("initial");
    auto compose = [&](const Entry& child) {
        if (!parent.includePendingMutationsFrom(child)) {
            throw std::runtime_error("A well-formed generated graph must compose");
        }
    };
    bool mixed = mode != "noop" && mode != "root" && mode != "delete" && mode != "create";
    if (mixed || mode == "root") {
        parent.updateName("changed");
    }
    if (mixed) {
        existing.updateNote(mode == "repair" ? "repair" : "updated")
            .updateQuantity(mode == "bound" ? 0 : 4);
        removable.markForDeletion();
        compose(existing);
        compose(removable);
        compose(added);
    } else if (mode == "delete") {
        removable.markForDeletion();
        compose(removable);
    } else if (mode == "create") {
        compose(added);
    } else if (mode == "noop") {
        compose(existing);
    }
    if (mode == "stale") {
        execute(database, "UPDATE entry_data SET version=2 WHERE id=21");
    }
    if (mode == "provider") {
        execute(
            database,
            "CREATE TRIGGER reject_new_entry BEFORE INSERT ON entry_data BEGIN SELECT RAISE(ABORT,'probe insert refused'); END;");
    }
    auto ledger = parent.entity_runtime_state();
    auto pending_before = pending(r, ledger ? &*ledger : nullptr);
    auto& retry_parent = user_context->make<Document>(parent);
    auto callback = [&](const TransactionScope<ServiceRuntimeExecutor>& scope)
        -> AsyncOperation<Result<Document, RuntimeError>>& {
        return make_operation<Result<Document, RuntimeError>, OuterBody>(
            r,
            scope,
            parent,
            ledger,
            state,
            text(fixture, "completion") == "rollback",
            *user_context);
    };
    const auto& result =
        std::get<bool>(field(fixture, "send").data)
            ? user_context->execute_in_send_transaction<ServiceRuntimeExecutor, Document>(callback)
                  .wait()
            : user_context->execute_in_transaction<ServiceRuntimeExecutor, Document>(callback)
                  .wait();
    auto transaction_outcome = outcome(r, result);
    auto pending_after = pending(r, ledger ? &*ledger : nullptr);
    auto stored_before_retry = rows(r, database);
    auto audit_count_before_retry = state.audits.size();
    Json retried(r);
    if (std::get<bool>(field(fixture, "retry").data)) {
        const auto& retry =
            AuditedSaveExt<Document>::save(
                std::move(retry_parent).audit_as("Retry the generated graph after rollback"),
                *user_context)
                .wait();
        retried = outcome(r, retry);
    }
    auto pending_after_retry = pending(r, ledger ? &*ledger : nullptr);
    Json::Array evidence(r);
    for (const auto& item : user_context->last_fix_evidence()) {
        auto value = detail::model_json(r);
        detail::model_put(value, "entity", item.entity_type);
        detail::model_put(value, "path", item.model_path);
        detail::model_put(
            value, "source", item.source == FixEvidenceSource::Context ? "Context" : "Clock");
        detail::model_put(value, "label", item.source_label);
        evidence.emplace_back(std::move(value));
    }
    auto out = detail::model_json(r);
    detail::model_put(out, "id", text(fixture, "id"));
    detail::model_put(out, "outcome", transaction_outcome);
    detail::model_put(out, "checks", strings(r, state.checks));
    detail::model_put(out, "resolutions", strings(r, state.resolutions));
    detail::model_put(out, "plans", state.plans);
    detail::model_put(out, "audits", state.audits);
    detail::model_put(out, "fixEvidence", evidence);
    detail::model_put(out, "stored", rows(r, database));
    detail::model_put(out, "inside", state.inside);
    detail::model_put(out, "pendingBefore", pending_before);
    detail::model_put(out, "pendingAfter", pending_after);
    detail::model_put(out, "storedBeforeRetry", stored_before_retry);
    detail::model_put(out, "auditCountBeforeRetry", audit_count_before_retry);
    detail::model_put(out, "retry", retried);
    detail::model_put(out, "pendingAfterRetry", pending_after_retry);
    return Json(destination, out);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_OUTER_TRANSACTION_CASES");
    if (!path) {
        throw std::runtime_error("Require the complete shared graph Save corpus");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(*corpus, "schema") != "teaql.cpp.generated_outer_transaction_cases.v1") {
        throw std::runtime_error("Require a valid generated graph Save corpus");
    }
    Json::Array cases(r);
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        cases.emplace_back(observe(global, r, fixture));
    }
    auto output = detail::model_json(r);
    detail::model_put(output, "input", input);
    detail::model_put(output, "cases", cases);
    std::cout << output.dump(r) << '\n';
}
