#include "../support/inherited_graph_save_8_2_0_fixture.hpp"
#include "fixture_value.hpp"
#include <teaql/core/detail/model_json.hpp>
#include <iostream>

namespace {
using namespace inherited_graph_save;
using teaql::detail::model_json;
using teaql::detail::model_put;

struct SharedAudits {
    using allocator_type = Allocator;
    Vector<SafeAuditEvent> events;
    sqlite3* handle = nullptr;

    SharedAudits(std::allocator_arg_t, Allocator allocator) : events(allocator.resource()) {}
};

struct SharedSink final : SafeAuditEventSink {
    SharedAudits& evidence;

    explicit SharedSink(SharedAudits& value) : evidence(value) {}

    Result<std::monostate, RuntimeError>
    on_safe_event(Memory memory, const UserContext&, const SafeAuditEvent& event) const override {
        require(sqlite3_get_autocommit(evidence.handle) != 0, "Safe audit follows SQLite commit");
        evidence.events.emplace_back(event);
        return Result<std::monostate, RuntimeError>::ok(memory, {});
    }
};

struct ObservedFixture : Fixture {
    SharedAudits& shared = user_context->make<SharedAudits>();

    ObservedFixture() {
        shared.handle = connection.native_handle();
        user_context->set_custom_event_sink(*user_context,
                                            user_context->make_resource<SharedSink>(shared));
        auto approval = user_context->make_ref<FunctionMutationPolicyApprovalProvider>(
            [](Memory memory,
               const MutationPolicyIdentity& policy) -> std::optional<MutationPolicyApproval> {
                if (policy.id != "inheritance_policy" || policy.version != "1" ||
                    policy.fingerprint != "local") {
                    return {};
                }
                return std::optional<MutationPolicyApproval>(std::in_place,
                                                             std::allocator_arg,
                                                             Allocator(memory),
                                                             policy,
                                                             "shared_fixture",
                                                             SystemTime{});
            });
        user_context->set_mutation_policy_approval_provider(approval);
    }

    void clear() {
        Fixture::clear();
        shared.events.clear();
    }
};

Json array(Memory memory) {
    Json output(memory);
    output.data.emplace<Json::Array>(memory);
    return output;
}

void append(Json& output, Json value) {
    std::get<Json::Array>(output.data).emplace_back(std::move(value));
}

bool projected_field(std::string_view name) {
    return name == "id" || name == "version" || name == "name" || name == "campus_code" ||
           name == "specialty" || name == "platform";
}

Json fields(Memory memory, const Record& values) {
    auto output = model_json(memory);
    for (const auto& [name, value] : values) {
        if (projected_field(name)) {
            model_put(output, name, value.to_json_value(memory));
        }
    }
    return output;
}

Json rows(ObservedFixture& fixture, std::uint64_t platform, std::uint64_t academy) {
    auto memory = fixture.resource;
    auto output = model_json(memory);
    const std::array<std::pair<std::string_view, std::string_view>, 4> queries{
        {{"Platform", "SELECT id,version,name FROM platform_data WHERE id=?"},
         {"School", "SELECT id,version,name,platform AS platform_id FROM school_data WHERE id=?"},
         {"Academy",
          "SELECT id,\"Legacy Campus Code\" AS campus_code FROM academy_data WHERE id=?"},
         {"TrainingAcademy", "SELECT id,specialty FROM training_academy_data WHERE id=?"}}};
    for (const auto& [name, sql] : queries) {
        sqlite3_stmt* statement = nullptr;
        require(sqlite3_prepare_v2(fixture.connection.native_handle(),
                                   sql.data(),
                                   static_cast<int>(sql.size()),
                                   &statement,
                                   nullptr) == SQLITE_OK,
                "Prepare independent graph storage observation");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> close(statement,
                                                                         sqlite3_finalize);
        require(sqlite3_bind_int64(statement,
                                   1,
                                   static_cast<sqlite3_int64>(
                                       name == "Platform" ? platform : academy)) == SQLITE_OK,
                "Bind the observed logical identity");
        const auto result = sqlite3_step(statement);
        if (result == SQLITE_DONE) {
            model_put(output, name, Json(memory));
            continue;
        }
        require(result == SQLITE_ROW, "Observe the physical graph rows");
        auto row = model_json(memory);
        for (int index = 0; index < sqlite3_column_count(statement); ++index) {
            const auto* column = sqlite3_column_name(statement, index);
            if (sqlite3_column_type(statement, index) == SQLITE_INTEGER) {
                model_put(
                    row, column, static_cast<std::int64_t>(sqlite3_column_int64(statement, index)));
            } else {
                const auto* bytes =
                    reinterpret_cast<const char*>(sqlite3_column_text(statement, index));
                model_put(row,
                          column,
                          std::string_view(
                              bytes ? bytes : "",
                              static_cast<std::size_t>(sqlite3_column_bytes(statement, index))));
            }
        }
        require(sqlite3_step(statement) == SQLITE_DONE, "One physical row per logical identity");
        model_put(output, name, std::move(row));
    }
    return output;
}

Json evidence(ObservedFixture& fixture) {
    auto memory = fixture.resource;
    auto output = model_json(memory);
    auto plans = array(memory);
    for (const auto& plan : fixture.evidence.plans) {
        auto item = model_json(memory);
        model_put(item, "root", plan.root_entity_type);
        model_put(
            item, "reason", plan.audit_reason ? Json(memory, *plan.audit_reason) : Json(memory));
        auto operations = array(memory);
        for (const auto& operation : plan.operations) {
            auto change = model_json(memory);
            model_put(change, "entity", operation.entity.entity);
            model_put(change, "id", operation.entity.id.to_json_value(memory));
            model_put(change,
                      "original_version",
                      operation.original_version ? Json(memory, *operation.original_version)
                                                 : Json(memory));
            model_put(change, "values", fields(memory, operation.changed_values.fields));
            append(operations, std::move(change));
        }
        model_put(item, "operations", std::move(operations));
        append(plans, std::move(item));
    }
    model_put(output, "plans", std::move(plans));
    auto audits = array(memory);
    constexpr std::string_view kinds[]{"Created", "Updated", "Deleted", "Recovered"};
    for (const auto& event : fixture.shared.events) {
        require(static_cast<unsigned>(event.kind) < std::size(kinds),
                "Only application audit events are observed");
        auto item = model_json(memory);
        model_put(item, "kind", kinds[static_cast<unsigned>(event.kind)]);
        model_put(item, "entity", event.entity);
        model_put(item, "id", event.entity_id ? Json(memory, *event.entity_id) : Json(memory));
        auto observed_fields = array(memory);
        for (const auto& field : event.fields) {
            if (!projected_field(field.name)) {
                continue;
            }
            auto value = model_json(memory);
            model_put(value, "name", field.name);
            model_put(value, "value", field.value ? Json(memory, *field.value) : Json(memory));
            model_put(value, "masked", field.masked);
            model_put(value, "truncated", field.truncated);
            model_put(value,
                      "raw_length",
                      field.raw_length ? Json(memory, static_cast<std::uint64_t>(*field.raw_length))
                                       : Json(memory));
            model_put(value,
                      "output_length",
                      field.output_length
                          ? Json(memory, static_cast<std::uint64_t>(*field.output_length))
                          : Json(memory));
            model_put(value,
                      "mask_reason",
                      field.mask_reason ? Json(memory, *field.mask_reason) : Json(memory));
            model_put(value,
                      "truncate_reason",
                      field.truncate_reason ? Json(memory, *field.truncate_reason) : Json(memory));
            append(observed_fields, std::move(value));
        }
        model_put(item, "fields", std::move(observed_fields));
        auto reasons = array(memory);
        for (const auto& trace : event.trace_chain) {
            if (trace.kind == TraceKind::AuditReason) {
                auto reason = model_json(memory);
                model_put(reason, "entity", trace.entity_type);
                model_put(reason, "comment", trace.comment);
                append(reasons, std::move(reason));
            }
        }
        model_put(item, "reasons", std::move(reasons));
        append(audits, std::move(item));
    }
    model_put(output, "audits", std::move(audits));
    auto checkers = array(memory);
    for (const auto& name : fixture.evidence.checkers) {
        append(checkers, Json(memory, name));
    }
    model_put(output, "checkers", std::move(checkers));
    return output;
}

Json failure(Memory memory, const RuntimeError& error) {
    auto output = model_json(memory);
    const auto kind = error.kind();
    model_put(output,
              "kind",
              kind == RuntimeError::Kind::Check    ? "Check"
              : kind == RuntimeError::Kind::Policy ? "Policy"
              : kind == RuntimeError::Kind::Graph  ? "Graph"
                                                   : "Other");
    model_put(output, "message", error.to_string(memory));
    auto checks = array(memory);
    if (kind == RuntimeError::Kind::Check) {
        for (const auto& check : error.check_results()) {
            auto item = model_json(memory);
            model_put(item, "rule", wire_id(check.rule));
            model_put(item, "path", check.location.model_path(memory));
            append(checks, std::move(item));
        }
    }
    model_put(output, "checks", std::move(checks));
    return output;
}

template <class T>
std::optional<T> attempt(ObservedFixture& fixture,
                         Json& output,
                         std::string_view step,
                         const T& value,
                         std::uint64_t platform,
                         std::uint64_t academy) {
    fixture.clear();
    auto copy = teaql::detail::clone_in(fixture.resource, value);
    auto& operation =
        AuditedSaveExt<T>::save(std::move(copy).audit_as(step), *fixture.user_context);
    const auto& saved = operation.wait();
    auto item = model_json(fixture.resource);
    model_put(item, "step", step);
    model_put(item, "ok", static_cast<bool>(saved));
    if (saved) {
        auto view = model_json(fixture.resource);
        model_put(view, "static", T::ENTITY_NAME);
        model_put(view, "runtime", saved.value().runtimeType());
        model_put(view, "id", saved.value().id());
        model_put(view, "version", saved.value().version());
        model_put(view, "name", saved.value().name());
        model_put(item, "view", std::move(view));
        model_put(item, "error", Json(fixture.resource));
    } else {
        model_put(item, "view", Json(fixture.resource));
        model_put(item, "error", failure(fixture.resource, saved.error()));
    }
    model_put(item, "rows", rows(fixture, platform, academy));
    model_put(item, "governance", evidence(fixture));
    append(output, std::move(item));
    if (!saved) {
        return {};
    }
    return std::optional<T>(
        std::in_place, std::allocator_arg, Allocator(fixture.resource), saved.value());
}

template <class T>
void succeed(ObservedFixture& fixture,
             Json& output,
             std::string_view step,
             T& model,
             std::uint64_t platform,
             std::uint64_t academy) {
    auto saved = attempt(fixture, output, step, model, platform, academy);
    require(saved.has_value(), "The shared successful Save must succeed");
    model = std::move(*saved);
}

Json observe(ObservedFixture& fixture, const Json& input) {
    auto memory = fixture.resource;
    auto& transport = fixture.user_context->make<SqliteMutationExecutor>(fixture.connection);
    auto& ids = fixture.user_context->make<SqliteIdSpaceGenerator>(transport);
    fixture.user_context->set_internal_id_generator(*fixture.user_context, ids);
    auto Q = fixture.user_context->queries<query_factory>();
    auto platform_query = Q.platforms()
                              .comment("Prepare the shared graph root")
                              .purpose("Use one provider-owned ID space");
    auto& platform_input = platform_query.newEntity(*fixture.user_context);
    platform_input.updateName("Inheritance Campus");
    auto platform = fixture.save(platform_input);
    const auto root_id = platform.id();
    auto output = array(memory);
    const auto scenario = text(field(input, "scenario"));
    const auto name = text(field(input, "name"));
    if (scenario == "deep") {
        auto query = Q.trainingAcademies()
                         .comment("Create a deep shared view")
                         .purpose("Compare governed inheritance across three tables");
        auto& value = query.newEntity(*fixture.user_context);
        value.updateName(name);
        value.updatePlatform(root_id);
        value.updateCampusCode("NORTH");
        value.updateSpecialty("Systems");
        const auto id = value.id();
        auto leaf = teaql::detail::clone_in(memory, value);
        succeed(fixture, output, "Create inherited object", leaf, root_id, id);
        auto parent = fixture.load<School>(id);
        parent.updateName("Parent edit");
        succeed(fixture, output, "Update parent view", parent, root_id, id);
        leaf = fixture.load<TrainingAcademy>(id);
        leaf.updateName("Deep edit");
        leaf.updateCampusCode("WEST");
        leaf.updateSpecialty("GPU");
        succeed(fixture, output, "Update every declaring table", leaf, root_id, id);
        return output;
    }
    auto query = Q.academies()
                     .comment("Create a shared inherited view")
                     .purpose("Compare governed graph Save through production owners");
    auto& value = query.newEntity(*fixture.user_context);
    value.updateName(name);
    value.updatePlatform(root_id);
    value.updateCampusCode("NORTH");
    const auto id = value.id();
    auto child = teaql::detail::clone_in(memory, value);
    succeed(fixture, output, "Create inherited object", child, root_id, id);
    if (scenario == "lifecycle") {
        auto stale = fixture.load<Academy>(id);
        auto parent = fixture.load<School>(id);
        succeed(fixture, output, "Save unchanged parent view", parent, root_id, id);
        child.updateName("Child edit");
        child.updateCampusCode("WEST");
        succeed(fixture, output, "Update child view", child, root_id, id);
        stale.updateName("Stale edit");
        attempt(fixture, output, "Reject stale child", stale, root_id, id);
        auto partial = fixture.load<Academy>(id, false, true);
        partial.updateName("Partial edit");
        attempt(fixture, output, "Reject partial child", partial, root_id, id);
        parent = fixture.load<School>(id);
        parent.updateName("Parent edit");
        succeed(fixture, output, "Update parent view", parent, root_id, id);
        child = fixture.load<Academy>(id);
        child.markForDeletion();
        succeed(fixture, output, "Delete inherited object", child, root_id, id);
        auto tombstone = fixture.load<Academy>(id, true);
        auto stale_tombstone = fixture.load<Academy>(id, true);
        tombstone.markToRecover();
        succeed(fixture, output, "Recover without scalar edits", tombstone, root_id, id);
        stale_tombstone.markToRecover();
        attempt(fixture, output, "Reject stale recovery", stale_tombstone, root_id, id);
        tombstone.markForDeletion();
        succeed(fixture, output, "Delete recovered object", tombstone, root_id, id);
        tombstone = fixture.load<Academy>(id, true);
        tombstone.markToRecover();
        tombstone.updateName("Recovered edit");
        tombstone.updateCampusCode("EAST");
        succeed(fixture, output, "Recover with scalar edits", tombstone, root_id, id);
        tombstone.markToRecover();
        attempt(fixture, output, "Reject live recovery", tombstone, root_id, id);
    } else if (scenario == "governance") {
        auto parent = fixture.load<School>(id);
        parent.updateName("FIX");
        succeed(fixture, output, "Repair parent business value", parent, root_id, id);
        parent.updateName("Denied edit");
        fixture.evidence.deny = true;
        attempt(fixture, output, "Reject denied parent plan", parent, root_id, id);
        fixture.evidence.deny = false;
        succeed(fixture, output, "Retry denied parent plan", parent, root_id, id);
        parent.updateName("REJECT");
        attempt(fixture, output, "Reject Checker finding", parent, root_id, id);
    } else if (scenario == "partial_parent") {
        auto parent = fixture.load<School>(id, false, true);
        parent.updateName("Partial parent edit");
        attempt(fixture, output, "Reject partial parent", parent, root_id, id);
    } else if (scenario == "stale_parent") {
        auto parent = fixture.load<School>(id);
        child.updateCampusCode("WEST");
        succeed(fixture, output, "Update child own field", child, root_id, id);
        parent.updateName("Stale parent edit");
        attempt(fixture, output, "Reject stale parent", parent, root_id, id);
    } else if (scenario == "recovery_rejection") {
        child.markForDeletion();
        succeed(fixture, output, "Delete inherited object", child, root_id, id);
        auto partial = fixture.load<Academy>(id, true, true);
        partial.markToRecover();
        attempt(fixture, output, "Reject partial recovery", partial, root_id, id);
        auto deleted = fixture.load<Academy>(id, true);
        deleted.markToRecover();
        succeed(fixture, output, "Recover without scalar edits", deleted, root_id, id);
        deleted.markToRecover();
        attempt(fixture, output, "Reject live recovery", deleted, root_id, id);
    } else if (scenario == "fix_denial_retry") {
        auto parent = fixture.load<School>(id);
        parent.updateName("FIX");
        fixture.evidence.deny = true;
        attempt(fixture, output, "Deny repaired parent plan", parent, root_id, id);
        fixture.evidence.deny = false;
        succeed(fixture, output, "Retry repaired parent plan", parent, root_id, id);
    } else if (scenario == "rollback_retry") {
        auto root = fixture.load<Platform>(root_id, false, false, true);
        auto relation = root.schoolList();
        require(relation.value() && relation.value()->len() == 1, "Load exactly one graph child");
        auto participant = teaql::detail::clone_in(memory, *relation.value()->get(0));
        root.updateName("Graph root");
        participant.updateName("ROLLBACK_REJECT");
        checked(root.includePendingMutationsFrom(participant));
        fixture.sql(
            "CREATE TRIGGER owned_shared_late_fault BEFORE UPDATE ON school_data WHEN NEW.name='ROLLBACK_REJECT' BEGIN SELECT CASE WHEN (SELECT name FROM platform_data LIMIT 1)='Graph root' THEN RAISE(ABORT,'owned shared late fault') ELSE RAISE(ABORT,'wrong shared fault order') END; END;");
        attempt(fixture, output, "Roll back a late graph failure", root, root_id, id);
        participant.updateName("Retried child");
        checked(root.includePendingMutationsFrom(participant));
        succeed(fixture, output, "Retry the retained graph", root, root_id, id);
    } else {
        throw std::invalid_argument("Unknown shared inherited graph scenario");
    }
    return output;
}
}

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        try {
            ObservedFixture fixture;
            auto input = Json::parse(fixture.resource, line);
            require(static_cast<bool>(input), "Valid JSON input is required");
            std::cout << observe(fixture, input.value()).dump(fixture.resource) << '\n';
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
            return 1;
        }
    }
}
