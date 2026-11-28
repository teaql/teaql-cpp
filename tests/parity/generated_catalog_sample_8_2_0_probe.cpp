#include <cpp_catalog_sample_8_2_0.hpp>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
using namespace cpp_catalog_sample_8_2_0;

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
    bool sample_phase = false;
    Vector<String> checks, resolutions, execution_ids;
    Json::Array plans, audits;

    State(std::allocator_arg_t, Allocator a, std::string_view mode)
        : mode(mode, a.resource()), checks(a.resource()), resolutions(a.resource()),
          execution_ids(a.resource()), plans(a.resource()), audits(a.resource()) {}

    Memory memory_resource() const {
        return mode.get_allocator().resource();
    }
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
            std::allocator_arg, Allocator(r), "catalog-sample", "1", "catalog-sample-fixture-v1");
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
        if (state_.sample_phase &&
            ((state_.mode == "deny_document" && plan.root_entity_type == "Document") ||
             (state_.mode == "deny_person" && plan.root_entity_type == "Person"))) {
            Vector<String> fields(r);
            fields.emplace_back("sample");
            return MutationDecision::deny(
                r, "SAMPLE_DENIED", "Application denied this sample aggregate", fields);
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
    for (auto [name, table, order] : {std::tuple{"tenant", "tenant_data", "id"},
                                      std::tuple{"status", "order_status_data", "id"},
                                      std::tuple{"document", "document_data", "id"},
                                      std::tuple{"person", "person_data", "id"},
                                      std::tuple{"entry", "entry_data", "id"}}) {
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
    case RawAuditEventKind::SchemaCreated:
        return "SchemaCreated";
    case RawAuditEventKind::SchemaVerified:
        return "SchemaVerified";
    case RawAuditEventKind::FieldAdded:
        return "FieldAdded";
    case RawAuditEventKind::DataSeeded:
        return "DataSeeded";
    }
    throw std::runtime_error("Unknown audit event kind");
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

    Sink(std::allocator_arg_t, Allocator, State& state) : state_(state) {}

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
        auto bootstrap = Json(r);
        if (event.bootstrap_audit) {
            const auto& value = *event.bootstrap_audit;
            bootstrap = detail::model_json(r);
            detail::model_put(bootstrap, "actor", value.actor);
            detail::model_put(bootstrap, "category", value.category);
            detail::model_put(bootstrap, "reason", value.reason);
            detail::model_put(bootstrap, "resultingVersion", optional(r, value.resulting_version));
            detail::model_put(bootstrap, "occurredAtMillis", value.occurred_at_millis);
        }
        detail::model_put(item, "bootstrap", bootstrap);
        state_.audits.emplace_back(std::move(item));
        return Result<std::monostate, RuntimeError>::ok(r, {});
    }

private:
    State& state_;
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

std::uint64_t now_millis() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::system_clock::now().time_since_epoch())
                                          .count());
}

Json report(Memory r, const Result<SampleDataReport, SampleDataError>& result) {
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", bool(result));
    auto generated = Json(r);
    auto skipped = Json(r);
    if (result) {
        generated = detail::model_json(r);
        Json::Array entries(r);
        for (const auto& [name, count] : result.value().generated) {
            detail::model_put(generated, name, count);
        }
        for (const auto& value : result.value().skipped) {
            auto entry = detail::model_json(r);
            detail::model_put(entry, "entity", value.entity);
            detail::model_put(entry, "reason", value.reason);
            entries.emplace_back(std::move(entry));
        }
        skipped = Json(r, entries);
    }
    detail::model_put(out, "generated", generated);
    detail::model_put(out, "skipped", skipped);
    detail::model_put(out, "error", result ? Json(r) : Json(r, result.error().to_string(r)));
    return out;
}

Json candidates(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto Q = user_context.queries<query_factory>();
    const auto& drafts = require_value(Q.documents()
                                           .withStatusIsDraft()
                                           .orderByIdAsc()
                                           .comment("Read the Draft status candidate")
                                           .purpose("Verify typed constant candidate filtering")
                                           .executeForList(user_context)
                                           .wait());
    const auto& phases = require_value(Q.documents()
                                           .withPhaseIsNotDone()
                                           .orderByIdAsc()
                                           .comment("Read a scalar candidate exclusion")
                                           .purpose("Verify scalar candidate filtering")
                                           .executeForList(user_context)
                                           .wait());
    const auto& people = require_value(Q.people()
                                           .whoseStatusIsDraft()
                                           .orderByIdAsc()
                                           .comment("Read a human status candidate")
                                           .purpose("Verify semantic predicate vocabulary")
                                           .executeForList(user_context)
                                           .wait());
    Json::Array draft_values(r), phase_values(r), people_values(r);
    for (const auto& value : drafts.data) {
        auto item = detail::model_json(r);
        detail::model_put(item, "id", value.id());
        detail::model_put(item, "predicate", value.statusIsDraft());
        auto evaluated = E::document(value).statusIsDraft().tryEval();
        if (evaluated.isErr()) {
            throw std::runtime_error("Loaded candidate expression failed");
        }
        detail::model_put(item, "e", optional(r, evaluated.value()));
        draft_values.emplace_back(std::move(item));
    }
    for (const auto& value : phases.data) {
        phase_values.emplace_back(value.id());
    }
    for (const auto& value : people.data) {
        people_values.emplace_back(value.id());
    }
    auto output = detail::model_json(r);
    detail::model_put(output, "drafts", draft_values);
    detail::model_put(output, "nonDone", phase_values);
    detail::model_put(output, "people", people_values);
    return output;
}

Json observe(GlobalContext& global, Memory destination, const Json& fixture) {
    auto started = now_millis();
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto mode = text(fixture, "mode");
    auto& config = user_context->make<ServiceRuntimeConfig>(":memory:");
    auto executor = require_value(serviceRuntime(*user_context, config));
    auto* database = user_context->get(executor).transport.connection().native_handle();
    auto& state = user_context->make<State>(mode);
    auto& policy = user_context->make<Policy>(state);
    auto& policies = user_context->make<Registry>(*user_context, policy);
    user_context->set_mutation_policy_registry(*user_context, policies);
    auto& sink = user_context->make<Sink>(state);
    user_context->set_custom_event_sink(*user_context, sink);
    const auto& first_schema = user_context->ensure_schema().wait();
    auto first = detail::model_json(r);
    detail::model_put(first, "ok", bool(first_schema));
    detail::model_put(first, "error", first_schema ? Json(r) : error(r, first_schema.error()));
    detail::model_put(first, "stored", rows(r, database));
    require_value(first_schema);
    if (mode == "reconcile") {
        execute(database, "UPDATE order_status_data SET name='drifted' WHERE id=11;");
    }
    const auto& second_schema = user_context->ensure_schema().wait();
    auto second = detail::model_json(r);
    detail::model_put(second, "ok", bool(second_schema));
    detail::model_put(second, "error", second_schema ? Json(r) : error(r, second_schema.error()));
    detail::model_put(second, "stored", rows(r, database));
    require_value(second_schema);
    if (mode == "missing_root") {
        execute(database,
                "PRAGMA foreign_keys=OFF; DELETE FROM tenant_data; PRAGMA foreign_keys=ON;");
    } else if (mode == "missing_constants") {
        execute(database,
                "PRAGMA foreign_keys=OFF; DELETE FROM order_status_data; PRAGMA foreign_keys=ON;");
    } else if (mode == "deleted_constants") {
        execute(database, "UPDATE order_status_data SET version=-ABS(version);");
    } else if (mode == "fail_document") {
        execute(
            database,
            "CREATE TRIGGER refuse_sample BEFORE INSERT ON document_data BEGIN SELECT RAISE(ABORT,'sample insert refused'); END;");
    } else if (mode == "fail_entry") {
        execute(
            database,
            "CREATE TRIGGER refuse_sample BEFORE INSERT ON entry_data BEGIN SELECT RAISE(ABORT,'sample insert refused'); END;");
    }
    state.sample_phase = true;
    auto before = rows(r, database);
    Json::Array rounds(r);
    for (std::uint64_t index = 0; index < std::get<std::uint64_t>(field(fixture, "rounds").data);
         ++index) {
        auto scale =
            text(fixture, "scale") == "Small" ? SampleDataScale::Small : SampleDataScale::Tiny;
        const auto& result =
            generateSampleData(
                *user_context,
                SampleDataPlan{scale, std::get<std::uint64_t>(field(fixture, "seed").data)})
                .wait();
        auto round = detail::model_json(r);
        detail::model_put(round, "report", report(r, result));
        detail::model_put(round, "stored", rows(r, database));
        rounds.emplace_back(std::move(round));
    }
    auto sample_stats = detail::resource_arena(r).stats();
    std::cerr << "CATALOG_MEMORY mode=" << mode
              << " stage=after_samples peak_bytes=" << sample_stats.peak_bytes
              << " issued_objects=" << sample_stats.issued_objects
              << " live_user_bytes=" << global.live_user_bytes() << '\n';
    auto candidate = candidates(*user_context);
    auto stored = rows(r, database);
    auto output = detail::model_json(r);
    detail::model_put(output, "id", field(fixture, "id"));
    detail::model_put(output, "startedAtMillis", started);
    detail::model_put(output, "finishedAtMillis", now_millis());
    detail::model_put(output, "schemaFirst", first);
    detail::model_put(output, "schemaSecond", second);
    detail::model_put(output, "beforeSamples", before);
    detail::model_put(output, "rounds", rounds);
    detail::model_put(output, "candidates", candidate);
    detail::model_put(output, "stored", stored);
    detail::model_put(output, "plans", state.plans);
    detail::model_put(output, "audits", state.audits);
    auto stats = detail::resource_arena(r).stats();
    std::cerr << "CATALOG_MEMORY mode=" << mode
              << " stage=before_copy peak_bytes=" << stats.peak_bytes
              << " issued_objects=" << stats.issued_objects
              << " live_user_bytes=" << global.live_user_bytes() << '\n';
    return Json(destination, output);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    ContextLimits limits;
    limits.user.max_bytes = 512 * 1024 * 1024;
    limits.max_live_user_bytes = 640 * 1024 * 1024;
    GlobalContext global(std::pmr::new_delete_resource(), 4096, limits);
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_CATALOG_SAMPLE_CASES");
    if (!path) {
        throw std::runtime_error("Require the complete catalog/sample corpus");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus || text(*corpus, "schema") != "teaql.cpp.generated_catalog_sample_cases.v1") {
        throw std::runtime_error("Require a valid catalog/sample corpus");
    }
    Json::Array cases(r);
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        cases.emplace_back(observe(global, r, fixture));
    }
    auto output = detail::model_json(r);
    detail::model_put(output, "input", input);
    detail::model_put(output, "cases", cases);
    std::cout << output.dump(r) << '\n';
    std::cerr << "CATALOG_MEMORY stage=all peak_user_bytes=" << global.peak_user_bytes() << '\n';
}
