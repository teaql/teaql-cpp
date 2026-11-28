#include <cpp_business_ids_8_2_0.hpp>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>
#include <tuple>

using namespace teaql;
using namespace cpp_business_ids_8_2_0;
using BusinessRecord = cpp_business_ids_8_2_0::SerialRecord;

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
    if constexpr (!std::same_as<T, Entry>) {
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

class RecordLogic final : public SerialRecordCheckerLogic {
public:
    RecordLogic(std::allocator_arg_t, Allocator a, State& state)
        : SerialRecordCheckerLogic(std::allocator_arg, a), state_(state) {}

    void fixSerialRecord(const UserContext&,
                         BusinessRecord& entity,
                         CheckObjectStatus status,
                         const ObjectLocation&,
                         CheckResults&) const override {
        trace(state_, "fix:", entity, status);
    }

    void checkSerialRecord(const UserContext&,
                           const BusinessRecord& entity,
                           CheckObjectStatus status,
                           const ObjectLocation&,
                           CheckResults&) const override {
        trace(state_, "check:", entity, status);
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
         {std::tuple{"documents", "document_data", "id"},
          std::tuple{"entries", "entry_data", "id"},
          std::tuple{"records", "serial_record_data", "id"},
          std::tuple{"allocations", "teaql_business_id_space", "scope_key"}}) {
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

Json definition(Memory r, const BusinessIdDefinition& value) {
    auto out = detail::model_json(r);
    detail::model_put(out, "field", value.field_name);
    detail::model_put(out, "profile", value.profile);
    detail::model_put(out, "prefix", value.prefix);
    detail::model_put(out, "namespace", value.namespace_name);
    detail::model_put(out, "splitByDate", value.split_by_date);
    detail::model_put(out, "preserveDigits", std::uint64_t(value.preserve_digits));
    detail::model_put(out, "separator", value.separator);
    return out;
}

Json::Array constructors(Memory r) {
    Json::Array output(r);
    for (auto input : {"", "   ", "  EXTERNAL-123  "}) {
        auto value = DocumentNumber::create(r, input);
        auto row = detail::model_json(r);
        detail::model_put(row, "input", input);
        detail::model_put(row, "ok", bool(value));
        detail::model_put(row, "value", value ? Json(r, value.value().asStr()) : Json(r));
        detail::model_put(
            row, "storage", value ? value.value().toValue(r).to_json_value(r) : Json(r));
        detail::model_put(row, "error", value ? Json(r) : Json(r, value.error()));
        output.emplace_back(std::move(row));
    }
    return output;
}

void install_date(UserContext& user_context, std::string_view date) {
    auto& value = user_context.make<BusinessDate>(BusinessDate{Date::parse(date).value()});
    user_context.insert_resource(user_context, value);
}

Document& new_document(UserContext& user_context, std::string_view name) {
    auto Q = user_context.queries<query_factory>();
    auto& parent = Q.documents()
                       .comment("Create a generated Business-ID graph")
                       .purpose("Qualify typed identity allocation and graph persistence")
                       .newEntity(user_context);
    parent.updateName(name).updateStamp("initial");
    auto& child = Q.entries()
                      .comment("Create a graph child")
                      .purpose("Qualify generated graph identity and audit")
                      .newEntity(user_context);
    child.updateDocumentId(parent.id())
        .updateNote("added")
        .updateQuantity(3)
        .updateStamp("initial");
    if (!parent.includePendingMutationsFrom(child)) {
        throw std::runtime_error("A well-formed generated Business-ID graph must compose");
    }
    return parent;
}

BusinessRecord& new_record(UserContext& user_context, std::string_view name) {
    auto Q = user_context.queries<query_factory>();
    auto& value = Q.serialRecords()
                      .comment("Create a legacy Business-ID aggregate")
                      .purpose("Qualify the explicit portable sequence profile")
                      .newEntity(user_context);
    value.updateName(name);
    return value;
}

template <class T>
auto get_number(const T& value) {
    if constexpr (std::same_as<T, Document>) {
        return value.documentNumber();
    } else {
        return value.serialNumber();
    }
}

template <class T, class Number>
void set_number(T& value, const Number& number) {
    if constexpr (std::same_as<T, Document>) {
        value.updateDocumentNumber(number);
    } else {
        value.updateSerialNumber(number);
    }
}

template <class T>
Json result_json(Memory r, const Result<T, RuntimeError>& result) {
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", bool(result));
    detail::model_put(out, "id", result ? Json(r, result.value().id()) : Json(r));
    detail::model_put(out, "version", result ? Json(r, result.value().version()) : Json(r));
    detail::model_put(
        out, "number", result ? Json(r, get_number(result.value()).asStr()) : Json(r));
    detail::model_put(out, "error", result ? Json(r) : error(r, result.error()));
    return out;
}

template <class T, class Number, class Create, class Load, class Lookup>
void execute_case(Json& output,
                  UserContext& user_context,
                  sqlite3* database,
                  std::string_view mode,
                  Create&& create,
                  Load&& load,
                  Lookup&& lookup) {
    auto r = user_context.memory_resource();
    auto& parent = create("new root");
    if constexpr (std::same_as<T, BusinessRecord>) {
        parent.updateName("new record");
    }
    if (mode == "preset") {
        auto value = Number::create(r, "  EXTERNAL-123  ");
        set_number(parent, require_value(value));
    }
    auto ledger = parent.entity_runtime_state();
    detail::model_put(output, "before", pending(r, ledger ? &*ledger : nullptr));
    if (mode == "provider") {
        execute(
            database,
            std::same_as<T, Document>
                ? "CREATE TRIGGER reject_business_id BEFORE INSERT ON document_data BEGIN SELECT RAISE(ABORT,'probe insert refused'); END;"
                : "CREATE TRIGGER reject_business_id BEFORE INSERT ON serial_record_data BEGIN SELECT RAISE(ABORT,'probe insert refused'); END;");
    }
    auto save = [&](const T& value, std::string_view reason) -> const Result<T, RuntimeError>& {
        auto& copy = user_context.make<T>(value);
        return AuditedSaveExt<T>::save(std::move(copy).audit_as(reason), user_context).wait();
    };
    const auto& first_result = save(parent, "Save generated Business IDs");
    auto first = result_json(r, first_result);
    detail::model_put(output, "first", first);
    detail::model_put(output, "afterFirst", pending(r, ledger ? &*ledger : nullptr));
    Json second(r);
    bool second_ok = false;
    if (mode == "provider") {
        execute(database, "DROP TRIGGER reject_business_id");
        const auto& next = save(parent, "Continue generated Business IDs");
        second_ok = bool(next);
        second = result_json(r, next);
    } else if (mode == "immutable") {
        const auto& loaded = load(first_result.value().id());
        auto& changed = user_context.make<T>(loaded);
        auto replacement = Number::create(r, "REPLACED");
        set_number(changed, require_value(replacement));
        const auto& next = save(changed, "Continue generated Business IDs");
        second_ok = bool(next);
        second = result_json(r, next);
    } else if (mode == "next" || mode == "day") {
        if (mode == "day") {
            install_date(user_context, "2026-09-21");
        }
        auto& value = create(std::same_as<T, Document> ? "second root" : "second record");
        const auto& next = save(value, "Continue generated Business IDs");
        second_ok = bool(next);
        second = result_json(r, next);
    }
    detail::model_put(output, "second", second);
    detail::model_put(output, "afterSecond", pending(r, ledger ? &*ledger : nullptr));
    Json found_json(r);
    if (first_result || second_ok) {
        auto number = Number::create(r, text(first_result ? first : second, "number"));
        const auto& found = lookup(require_value(number));
        if (found) {
            found_json = detail::model_json(r);
            detail::model_put(found_json, "id", found->id());
            detail::model_put(found_json, "number", get_number(*found).asStr());
        }
    }
    detail::model_put(output, "lookup", found_json);
}

Json observe(GlobalContext& global, Memory destination, const Json& fixture) {
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto mode = text(fixture, "mode");
    auto& config = user_context->make<ServiceRuntimeConfig>(":memory:");
    auto executor = require_value(serviceRuntime(*user_context, config));
    if (mode != "root_missing") {
        require_value(user_context->ensure_schema().wait());
    }
    auto* database = user_context->get(executor).transport.connection().native_handle();
    auto& ids = user_context->make<AtomicCounterIdGenerator>(100);
    user_context->set_internal_id_generator(*user_context, ids);
    install_date(*user_context, "2026-09-20");
    if (mode == "key_missing") {
        auto& allocator =
            user_context->make<SqliteBusinessIdAllocator>(user_context->get(executor).transport);
        user_context->set_business_id_infrastructure(*user_context, allocator);
    }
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
    auto& record_logic = user_context->make<RecordLogic>(state);
    auto& record_checker = user_context->make<SerialRecordChecker>(record_logic);
    auto& record_adapter =
        user_context->make<TypedEntityChecker<BusinessRecord, SerialRecordChecker>>(*user_context,
                                                                                    record_checker);
    registry.register_checker(*user_context, record_adapter);
    user_context->set_checker_registry(*user_context, registry);
    auto& resolver = user_context->make<Resolver>(state);
    user_context->set_context_fix_resolver(*user_context, resolver);
    auto& policy = user_context->make<Policy>(state);
    auto& policies = user_context->make<Registry>(*user_context, policy);
    user_context->set_mutation_policy_registry(*user_context, policies);
    auto& sink = user_context->make<Sink>(state, database);
    user_context->set_custom_event_sink(*user_context, sink);
    auto output = detail::model_json(r);
    detail::model_put(output, "id", text(fixture, "id"));
    detail::model_put(output, "beforeRows", rows(r, database));
    auto Q = user_context->queries<query_factory>();
    if (text(fixture, "profile") == "permuted") {
        execute_case<Document, DocumentNumber>(
            output,
            *user_context,
            database,
            mode,
            [&](std::string_view name) -> Document& {
                return new_document(*user_context, name);
            },
            [&](std::uint64_t id) -> const Document& {
                return *require_value(Q.documents()
                                          .withIdIs(id)
                                          .comment("Load the persisted Business ID")
                                          .purpose("Check identifier immutability")
                                          .executeForOne(*user_context)
                                          .wait());
            },
            [&](const DocumentNumber& value) -> const std::optional<Document>& {
                return require_value(Q.documentByDocumentNumber(value)
                                         .comment("Look up a generated Business ID")
                                         .purpose("Verify typed identifier persistence")
                                         .executeForOne(*user_context)
                                         .wait());
            });
    } else {
        execute_case<BusinessRecord, SerialNumber>(
            output,
            *user_context,
            database,
            mode,
            [&](std::string_view name) -> BusinessRecord& {
                return new_record(*user_context, name);
            },
            [&](std::uint64_t id) -> const BusinessRecord& {
                return *require_value(Q.serialRecords()
                                          .withIdIs(id)
                                          .comment("Load the persisted Business ID")
                                          .purpose("Check identifier immutability")
                                          .executeForOne(*user_context)
                                          .wait());
            },
            [&](const SerialNumber& value) -> const std::optional<BusinessRecord>& {
                return require_value(Q.serialRecordBySerialNumber(value)
                                         .comment("Look up a generated Business ID")
                                         .purpose("Verify typed identifier persistence")
                                         .executeForOne(*user_context)
                                         .wait());
            });
    }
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
    detail::model_put(output, "checks", strings(r, state.checks));
    detail::model_put(output, "resolutions", strings(r, state.resolutions));
    detail::model_put(output, "plans", state.plans);
    detail::model_put(output, "audits", state.audits);
    detail::model_put(output, "fixEvidence", evidence);
    detail::model_put(output, "stored", rows(r, database));
    return Json(destination, output);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_BUSINESS_ID_CASES");
    if (!path) {
        throw std::runtime_error("Require the complete shared Business-ID corpus");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(*corpus, "schema") != "teaql.cpp.generated_business_id_cases.v1") {
        throw std::runtime_error("Require a valid generated Business-ID corpus");
    }
    Json::Array cases(r);
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        cases.emplace_back(observe(global, r, fixture));
    }
    Json::Array definitions(r);
    definitions.emplace_back(definition(r, DocumentNumber::definition(r)));
    definitions.emplace_back(definition(r, SerialNumber::definition(r)));
    auto output = detail::model_json(r);
    detail::model_put(output, "input", input);
    detail::model_put(output, "definitions", definitions);
    detail::model_put(output, "constructors", constructors(r));
    detail::model_put(output, "cases", cases);
    std::cout << output.dump(r) << '\n';
}
