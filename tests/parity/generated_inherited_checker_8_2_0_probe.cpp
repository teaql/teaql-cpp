#include <cpp_inherited_graph_8_2_0.hpp>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
using namespace cpp_inherited_graph_8_2_0;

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
    Json::Array plans, audits;

    State(std::allocator_arg_t, Allocator a, std::string_view mode)
        : mode(mode, a.resource()), checks(a.resource()), resolutions(a.resource()),
          execution_ids(a.resource()), plans(a.resource()), audits(a.resource()) {}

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

template <class T>
void trace_inherited(State& state,
                     std::string_view prefix,
                     const T& entity,
                     CheckObjectStatus status) {
    String result(prefix, state.memory_resource());
    result += T::ENTITY_NAME;
    result += ':';
    number(result, entity.id());
    result += ':';
    result += check_object_status_name(status);
    result += ':';
    if constexpr (std::same_as<T, PriorityDocument>) {
        result += entity.name();
        result += ':';
        result += entity.region();
    } else {
        result += entity.note();
        result += ':';
        number(result, entity.quantity());
    }
    result += ':';
    result += entity.code();
    state.checks.emplace_back(std::move(result));
}

class PriorityDocumentLogic final : public PriorityDocumentCheckerLogic {
public:
    PriorityDocumentLogic(std::allocator_arg_t, Allocator a, State& state)
        : PriorityDocumentCheckerLogic(std::allocator_arg, a), state_(state) {}

    void fixPriorityDocument(const UserContext&,
                             PriorityDocument& entity,
                             CheckObjectStatus status,
                             const ObjectLocation&,
                             CheckResults&) const override {
        trace_inherited(state_, "fix:", entity, status);
    }

    void checkPriorityDocument(const UserContext&,
                               const PriorityDocument& entity,
                               CheckObjectStatus status,
                               const ObjectLocation&,
                               CheckResults&) const override {
        trace_inherited(state_, "check:", entity, status);
    }

private:
    State& state_;
};

class PriorityEntryLogic final : public PriorityEntryCheckerLogic {
public:
    PriorityEntryLogic(std::allocator_arg_t, Allocator a, State& state)
        : PriorityEntryCheckerLogic(std::allocator_arg, a), state_(state) {}

    void fixPriorityEntry(const UserContext&,
                          PriorityEntry& entity,
                          CheckObjectStatus status,
                          const ObjectLocation&,
                          CheckResults&) const override {
        trace_inherited(state_, "fix:", entity, status);
        if (state_.mode == "repair" && entity.note() == "repair") {
            entity.updateNote("fixed");
        }
    }

    void checkPriorityEntry(const UserContext&,
                            const PriorityEntry& entity,
                            CheckObjectStatus status,
                            const ObjectLocation& location,
                            CheckResults& results) const override {
        trace_inherited(state_, "check:", entity, status);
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
    for (auto [name, table, order] :
         {std::tuple{"tenant", "tenant_data", "id"},
          std::tuple{"document", "document_data", "id"},
          std::tuple{"regionalDocument", "regional_document_data", "id"},
          std::tuple{"priorityDocument", "priority_document_data", "id"},
          std::tuple{"entry", "entry_data", "id"},
          std::tuple{"priorityEntry", "priority_entry_data", "id"}}) {
        sqlite3_stmt* raw = nullptr;
        if (sqlite3_prepare_v2(
                database,
                "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?)",
                -1,
                &raw,
                nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> existence(raw, sqlite3_finalize);
        if (sqlite3_bind_text(existence.get(), 1, table, -1, SQLITE_STATIC) != SQLITE_OK ||
            sqlite3_step(existence.get()) != SQLITE_ROW) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        bool present = sqlite3_column_int64(existence.get(), 0) != 0;
        existence.reset();
        Json::Array values(r);
        if (present) {
            String sql("SELECT * FROM ", r);
            sql += table;
            sql += " ORDER BY ";
            sql += order;
            raw = nullptr;
            if (sqlite3_prepare_v2(database, sql.c_str(), -1, &raw, nullptr) != SQLITE_OK) {
                throw std::runtime_error(sqlite3_errmsg(database));
            }
            std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw,
                                                                                 sqlite3_finalize);
            int status;
            while ((status = sqlite3_step(statement.get())) == SQLITE_ROW) {
                auto value = detail::model_json(r);
                for (int i = 0; i < sqlite3_column_count(statement.get()); ++i) {
                    Json cell(r);
                    switch (sqlite3_column_type(statement.get(), i)) {
                    case SQLITE_NULL:
                        break;
                    case SQLITE_INTEGER:
                        cell = Json(r, std::int64_t(sqlite3_column_int64(statement.get(), i)));
                        break;
                    case SQLITE_FLOAT:
                        cell = Json(r, sqlite3_column_double(statement.get(), i));
                        break;
                    case SQLITE_TEXT: {
                        auto text = sqlite3_column_text(statement.get(), i);
                        auto count = sqlite3_column_bytes(statement.get(), i);
                        cell =
                            Json(r, std::string_view(reinterpret_cast<const char*>(text), count));
                        break;
                    }
                    default:
                        throw std::runtime_error("Unexpected blob in Business-ID rows");
                    }
                    detail::model_put(value, sqlite3_column_name(statement.get(), i), cell);
                }
                values.emplace_back(std::move(value));
            }
            if (status != SQLITE_DONE) {
                throw std::runtime_error(sqlite3_errmsg(database));
            }
        }
        auto part = detail::model_json(r);
        detail::model_put(part, "present", present);
        detail::model_put(part, "rows", values);
        detail::model_put(output, name, part);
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

template <Entity T>
Json encoded(UserContext& user_context, const T& entity) {
    auto r = user_context.memory_resource();
    auto out = detail::model_json(r);
    auto value = user_context.encode_entity_json(entity, generatedJsonFieldNamingProfile());
    Json json(r);
    if (value) {
        auto parsed = Json::parse(r, value.value());
        if (!parsed) {
            throw std::runtime_error("The strict model codec must emit valid JSON");
        }
        json = std::move(*parsed);
    }
    detail::model_put(out, "ok", bool(value));
    detail::model_put(out, "text", value ? Json(r, value.value()) : Json(r));
    detail::model_put(out, "value", json);
    detail::model_put(out, "wire", value ? Json(r) : value.error().to_wire(r));
    detail::model_put(out, "human", value ? Json(r) : Json(r, value.error().to_string(r)));
    return out;
}

template <class T, class F>
Json observed(Memory r, const ExpressionEvaluation<T>& result, F&& encode) {
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", result.isOk());
    detail::model_put(
        out, "value", result.isOk() && result.value() ? encode(*result.value()) : Json(r));
    detail::model_put(out, "wire", result.isErr() ? result.error().to_wire(r).to_json(r) : Json(r));
    detail::model_put(
        out, "human", result.isErr() ? Json(r, result.error().to_string(r)) : Json(r));
    return out;
}

Json values_json(Memory r, const EntityValues& values) {
    auto result = detail::model_json(r);
    for (const auto& [name, value] : values.named_entries()) {
        detail::model_put(result, name, value.to_json_value(r));
    }
    return result;
}

Json observe(GlobalContext& global, Memory destination, const Json& fixture) {
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto mode = text(fixture, "mode");
    auto entity = text(fixture, "entity");
    module(*user_context).apply_to(*user_context);
    user_context->with_active_root("Tenant", 1);
    require_value(user_context->set_locale_code(text(fixture, "language")));
    auto& state = user_context->make<State>(mode);
    auto& resolver = user_context->make<Resolver>(state);
    user_context->set_context_fix_resolver(*user_context, resolver);
    auto& registry = user_context->make<InMemoryCheckerRegistry>();
    auto& document_logic = user_context->make<PriorityDocumentLogic>(state);
    auto& document_checker = user_context->make<PriorityDocumentChecker>(document_logic);
    auto& document_adapter =
        user_context->make<TypedEntityChecker<PriorityDocument, PriorityDocumentChecker>>(
            *user_context, document_checker);
    registry.register_checker(*user_context, document_adapter);
    auto& entry_logic = user_context->make<PriorityEntryLogic>(state);
    auto& entry_checker = user_context->make<PriorityEntryChecker>(entry_logic);
    auto& entry_adapter =
        user_context->make<TypedEntityChecker<PriorityEntry, PriorityEntryChecker>>(*user_context,
                                                                                    entry_checker);
    registry.register_checker(*user_context, entry_adapter);
    user_context->set_checker_registry(*user_context, registry);
    Record row(r);
    row.emplace(String("id", r), Value(r, std::uint64_t(entity == "PriorityEntry" ? 21 : 11)));
    row.emplace(String("version", r), Value(r, std::int64_t(1)));
    row.emplace(String("created_by", r), Value(r, "seed"));
    row.emplace(String("stamp", r), Value(r, "old"));
    row.emplace(String("code", r), Value(r, mode == "code_bound" ? "X" : "EDIT"));
    Value::List dirty(r);
    if (entity == "PriorityEntry") {
        row.emplace(String("document", r), Value(r, std::uint64_t(11)));
        row.emplace(String("note", r), Value(r, mode == "repair" ? "repair" : "updated"));
        row.emplace(String("quantity", r), Value(r, std::int64_t(mode == "bound" ? 0 : 4)));
        for (auto name : {"note", "quantity", "code"}) {
            dirty.emplace_back(name);
        }
    } else {
        row.emplace(String("tenant", r), Value(r, std::uint64_t(1)));
        row.emplace(String("name", r), Value(r, mode == "bound" ? "X" : "changed"));
        row.emplace(String("region", r), Value(r, "south"));
        for (auto name : {"name", "region", "code"}) {
            dirty.emplace_back(name);
        }
    }
    EntityValues values(std::allocator_arg, Allocator(r), row);
    mark_entity_status(values, CheckObjectStatus::Update);
    values.insert("_dirty_fields", Value(r, dirty));
    auto before = values_json(r, values);
    auto result = user_context->check_and_fix_values(entity, values);
    auto output = detail::model_json(r);
    detail::model_put(output, "id", text(fixture, "id"));
    detail::model_put(output, "ok", bool(result));
    detail::model_put(output, "error", result ? Json(r) : error(r, result.error()));
    detail::model_put(output, "before", before);
    detail::model_put(output, "after", values_json(r, values));
    detail::model_put(output, "checks", strings(r, state.checks));
    detail::model_put(output, "resolutions", strings(r, state.resolutions));
    Json::Array evidence(r);
    for (const auto& item : user_context->last_fix_evidence()) {
        auto value = detail::model_json(r);
        detail::model_put(value, "entity", item.entity_type);
        detail::model_put(value, "path", item.model_path);
        detail::model_put(value, "label", item.source_label);
        detail::model_put(
            value, "source", item.source == FixEvidenceSource::Context ? "Context" : "Clock");
        evidence.emplace_back(std::move(value));
    }
    detail::model_put(output, "fixEvidence", evidence);
    return Json(destination, output);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_INHERITED_CHECKER_CASES");
    if (!path) {
        throw std::runtime_error("Require the complete inherited Checker corpus");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(*corpus, "schema") != "teaql.cpp.generated_inherited_checker_cases.v1") {
        throw std::runtime_error("Require a valid inherited Checker corpus");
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
