#include "../../tests/support/inherited_graph_save_8_2_0_fixture.hpp"
#include <iostream>

namespace {
using namespace inherited_graph_save;

void lifecycle() {
    Fixture fixture;
    auto root = fixture.platform();
    auto academy = fixture.academy(root.id());
    auto id = academy.id();
    require(academy.version() == 1, "Natural child creation has one root version");
    require(fixture.scalar("SELECT COUNT(*) FROM school_data") == 1 &&
                fixture.scalar("SELECT COUNT(*) FROM academy_data") == 1,
            "Child Save creates both declaring tables");
    auto parent = fixture.load<School>(id);
    require(parent.runtimeType() == "Academy" && School::ENTITY_NAME == "School",
            "Parent static identity and readonly subtype remain separate");
    parent = fixture.save(parent);
    require(parent.version() == 1 && parent.runtimeType() == "Academy",
            "No-op parent Save retains the type hint and version");
    auto stale = fixture.load<Academy>(id);
    academy.updateName("Updated academy");
    academy.updateCampusCode("SOUTH");
    academy = fixture.save(academy);
    require(academy.version() == 2 && academy.name() == "Updated academy" &&
                academy.campusCode() == "SOUTH",
            "Inherited and own edits share one version and readback");
    stale.updateName("Stale child");
    const auto& failure =
        AuditedSaveExt<Academy>::save(std::move(stale).audit_as("Reject a stale inherited child"),
                                      *fixture.user_context)
            .wait();
    require(!failure && fixture.load<Academy>(id).version() == 2,
            "A stale child cannot overwrite the root");
    auto partial = fixture.load<Academy>(id, false, true);
    partial.updateName("Partial write");
    const auto& rejected = AuditedSaveExt<Academy>::save(
                               std::move(partial).audit_as("Reject incomplete inherited storage"),
                               *fixture.user_context)
                               .wait();
    require(!rejected, "A partial inherited mutation target is rejected");
    parent = fixture.load<School>(id);
    parent.updateName("Parent update");
    parent = fixture.save(parent);
    auto loaded = fixture.load<Academy>(id);
    require(parent.version() == 3 && parent.runtimeType() == "Academy" && loaded.version() == 3 &&
                loaded.name() == "Parent update" && loaded.campusCode() == "SOUTH",
            "A parent view updates only its modeled fields and the shared version");
}

void governance() {
    Fixture fixture;
    auto platform = fixture.platform();
    auto academy = fixture.academy(platform.id());
    auto parent = fixture.load<School>(academy.id());
    fixture.clear();
    parent.updateName("FIX");
    parent = fixture.save(parent);
    require(parent.name() == "Fixed inherited name" && parent.runtimeType() == "Academy",
            "Fix applies before the governed parent Save");
    require(fixture.evidence.checkers.size() == 1 && fixture.evidence.checkers.front() == "School",
            "Readonly subtype cannot select the child Checker");
    require(fixture.evidence.plans.size() == 1 &&
                fixture.evidence.plans.front().operations.size() == 1 &&
                fixture.evidence.plans.front().operations.front().entity.entity == "School",
            "Policy receives the static parent operation identity");
    for (const auto& plan : fixture.evidence.plans) {
        for (const auto& operation : plan.operations) {
            require(!operation.changed_values.contains("_type_"),
                    "Readonly type markers never enter Policy business changes");
        }
    }
    require(fixture.evidence.audits.size() == 1 &&
                fixture.evidence.audits.front().entity == "School",
            "Committed audit keeps the static parent identity");
    for (const auto& change : fixture.evidence.audits.front().changes) {
        require(change.field != "_type_", "Readonly type markers never become audit changes");
    }
    auto before = parent.version();
    fixture.evidence.deny = true;
    parent.updateName("Denied");
    fixture.evidence.audits.clear();
    const auto& denied =
        AuditedSaveExt<School>::save(std::move(parent).audit_as("Deny an inherited parent write"),
                                     *fixture.user_context)
            .wait();
    require(!denied && fixture.evidence.audits.empty() &&
                fixture.load<School>(academy.id()).version() == before,
            "Policy denial retains storage and emits no committed audit");
}

void recovery() {
    Fixture fixture;
    auto platform = fixture.platform();
    auto academy = fixture.academy(platform.id());
    auto id = academy.id();
    academy.markForDeletion();
    academy = fixture.save(academy);
    require(academy.version() == -2 && fixture.scalar("SELECT COUNT(*) FROM academy_data") == 1,
            "Soft deletion retains child storage and tombstones the root");
    require(!fixture.exists<School>(id) && !fixture.exists<Academy>(id),
            "Ordinary parent and child queries hide the same tombstone");
    auto partial = fixture.load<Academy>(id, true, true);
    partial.markToRecover();
    fixture.clear();
    const auto& incomplete =
        AuditedSaveExt<Academy>::save(
            std::move(partial).audit_as("Reject partial inherited recovery"), *fixture.user_context)
            .wait();
    require(!incomplete && fixture.evidence.audits.empty() && fixture.evidence.plans.empty(),
            "Incomplete recovery rejects before Policy and committed audit");
    auto tombstone = fixture.load<Academy>(id, true);
    auto stale = fixture.load<Academy>(id, true);
    tombstone.markToRecover();
    tombstone = fixture.save(tombstone);
    require(tombstone.version() == 3 && tombstone.campusCode() == "NORTH",
            "Recovery without scalar edits preserves inherited storage");
    stale.markToRecover();
    const auto& rejected = AuditedSaveExt<Academy>::save(
                               std::move(stale).audit_as("Reject an obsolete inherited tombstone"),
                               *fixture.user_context)
                               .wait();
    require(!rejected && fixture.load<Academy>(id).version() == 3, "Stale recovery is rejected");
    tombstone.markForDeletion();
    tombstone = fixture.save(tombstone);
    tombstone = fixture.load<Academy>(id, true);
    tombstone.updateName("Recovered name");
    tombstone.updateCampusCode("WEST");
    tombstone.markToRecover();
    tombstone = fixture.save(tombstone);
    require(tombstone.version() == 5 && tombstone.name() == "Recovered name" &&
                tombstone.campusCode() == "WEST",
            "Recovery corrections span declaring tables with one version");
    tombstone.markToRecover();
    fixture.clear();
    const auto& live =
        AuditedSaveExt<Academy>::save(
            std::move(tombstone).audit_as("Reject recovery of a live inherited object"),
            *fixture.user_context)
            .wait();
    require(!live && fixture.evidence.audits.empty() && fixture.load<Academy>(id).version() == 5,
            "Live recovery cannot advance storage or publish an audit");
}

void rollback_retry() {
    Fixture fixture;
    auto platform = fixture.platform();
    auto academy = fixture.academy(platform.id());
    auto root = fixture.load<Platform>(platform.id(), false, false, true);
    auto relation = root.schoolList();
    require(relation.value() && relation.value()->len() == 1, "Load a true typed root-child graph");
    auto child = detail::clone_in(fixture.resource, *relation.value()->get(0));
    auto child_before = child.version();
    auto root_before = root.version();
    root.updateName("Graph root");
    child.updateName("ROLLBACK_REJECT");
    checked(root.includePendingMutationsFrom(child));
    fixture.sql(
        "CREATE TRIGGER owned_reject_late_school BEFORE UPDATE ON school_data WHEN NEW.name='ROLLBACK_REJECT' BEGIN SELECT CASE WHEN (SELECT name FROM platform_data LIMIT 1)='Graph root' THEN RAISE(ABORT,'owned late school fault') ELSE RAISE(ABORT,'fault before earlier root write') END; END;");
    auto retry = detail::clone_in(fixture.resource, root);
    fixture.clear();
    const auto& failed =
        AuditedSaveExt<Platform>::save(
            std::move(root).audit_as("Roll back the graph after an earlier participant wrote"),
            *fixture.user_context)
            .wait();
    require(!failed && failed.error().to_string(fixture.resource).find("owned late school fault") !=
                           String::npos,
            "Reach the verified late child fault after root persistence");
    require(fixture.evidence.audits.empty() &&
                fixture.load<Platform>(platform.id()).version() == root_before &&
                fixture.load<School>(academy.id()).version() == child_before,
            "The entire graph rolls back without committed audits");
    fixture.sql("DROP TRIGGER owned_reject_late_school");
    child.updateName("Retried child");
    checked(retry.includePendingMutationsFrom(child));
    fixture.clear();
    retry = fixture.save(retry, "Retry the same graph after a late write failure");
    require(retry.version() == root_before + 1 &&
                fixture.load<School>(academy.id()).version() == child_before + 1 &&
                fixture.load<Academy>(academy.id()).campusCode() == "NORTH" &&
                fixture.evidence.audits.size() == 2,
            "The retained graph retries once with one audit per logical participant");
}
}

namespace {
void deep_hierarchy() {
    Fixture fixture;
    auto platform = fixture.platform();
    auto Q = fixture.user_context->queries<query_factory>();
    auto query = Q.trainingAcademies()
                     .comment("Create a three-table subtype")
                     .purpose("Require shared ancestor identity across the full hierarchy");
    auto& input = query.newEntity(*fixture.user_context);
    input.updateName("Deep academy");
    input.updateCampusCode("EAST");
    input.updateSpecialty("Systems");
    input.updatePlatform(platform.id());
    auto leaf = fixture.save(input);
    auto parent = fixture.load<School>(leaf.id());
    auto middle = fixture.load<Academy>(leaf.id());
    require(leaf.version() == 1 && parent.runtimeType() == "Academy" &&
                middle.runtimeType() == "TrainingAcademy" &&
                leaf.runtimeType() == "TrainingAcademy",
            "Each static view reports only its next subtype");
    require(fixture.scalar("SELECT COUNT(*) FROM school_data") == 1 &&
                fixture.scalar("SELECT COUNT(*) FROM academy_data") == 1 &&
                fixture.scalar("SELECT COUNT(*) FROM training_academy_data") == 1,
            "Natural deep creation writes all declaring tables");
    parent.runtime.set_loaded_runtime_type(
        RuntimeSubtypeIdentity::literal<"School", "TrainingAcademy">());
    parent.updateName("Parent-only deep edit");
    fixture.clear();
    parent = fixture.save(parent);
    require(parent.version() == 2 && fixture.evidence.checkers.size() == 1 &&
                fixture.evidence.checkers.front() == "School" &&
                fixture.evidence.plans.front().operations.front().entity.entity == "School",
            "Internal presentation metadata cannot change static governance identity");
    middle = fixture.load<Academy>(leaf.id());
    middle.updateCampusCode("WEST");
    middle = fixture.save(middle);
    leaf = fixture.load<TrainingAcademy>(leaf.id());
    leaf.updateSpecialty("GPU");
    leaf = fixture.save(leaf);
    require(leaf.version() == 4 && leaf.name() == "Parent-only deep edit" &&
                leaf.campusCode() == "WEST" &&
                fixture.scalar("SELECT COUNT(*) FROM pragma_table_info('training_academy_data')") ==
                    2,
            "Parent, middle and leaf writes retain one version and unflattened storage");
    fixture.sql(
        "CREATE TRIGGER owned_deep_fault BEFORE UPDATE ON training_academy_data WHEN NEW.specialty='FAIL' BEGIN SELECT CASE WHEN (SELECT version FROM school_data WHERE id=NEW.id)=5 THEN RAISE(ABORT,'owned deep late fault') ELSE RAISE(ABORT,'wrong deep fault order') END; END;");
    leaf.updateSpecialty("FAIL");
    auto retry = detail::clone_in(fixture.resource, leaf);
    fixture.clear();
    const auto& failed =
        AuditedSaveExt<TrainingAcademy>::save(
            std::move(leaf).audit_as("Roll back a leaf-only inherited edit"), *fixture.user_context)
            .wait();
    require(!failed &&
                failed.error().to_string(fixture.resource).find("owned deep late fault") !=
                    String::npos &&
                fixture.evidence.audits.empty() &&
                fixture.load<TrainingAcademy>(input.id()).version() == 4,
            "Skipping the ID-only middle table retains rollback after the root write");
    fixture.sql("DROP TRIGGER owned_deep_fault");
    retry.updateSpecialty("Retried GPU");
    retry = fixture.save(retry, "Retry the same leaf-only inherited edit");
    require(retry.version() == 5 && fixture.evidence.audits.size() == 1,
            "The corrected two-statement inherited write retries with one logical audit");
}

void checker_rejection() {
    Fixture fixture;
    auto platform = fixture.platform();
    auto academy = fixture.academy(platform.id());
    auto parent = fixture.load<School>(academy.id());
    parent.updateName("REJECT");
    fixture.clear();
    const auto& result =
        AuditedSaveExt<School>::save(
            std::move(parent).audit_as("Reject an invalid parent-view edit"), *fixture.user_context)
            .wait();
    require(!result && fixture.evidence.plans.empty() && fixture.evidence.audits.empty() &&
                fixture.evidence.checkers.size() == 1 &&
                fixture.evidence.checkers.front() == "School" &&
                fixture.load<Academy>(academy.id()).version() == 1,
            "The parent Checker rejects before Policy, persistence and committed audit");
}

void fix_denial_retry() {
    Fixture fixture;
    auto platform = fixture.platform();
    auto academy = fixture.academy(platform.id());
    auto parent = fixture.load<School>(academy.id());
    parent.updateName("FIX");
    fixture.evidence.deny = true;
    fixture.clear();
    auto attempted = detail::clone_in(fixture.resource, parent);
    const auto& denied =
        AuditedSaveExt<School>::save(
            std::move(attempted).audit_as("Deny a finalized repaired inherited edit"),
            *fixture.user_context)
            .wait();
    require(!denied && fixture.evidence.audits.empty() && parent.name() == "Fixed inherited name" &&
                fixture.evidence.plans.size() == 1 &&
                fixture.evidence.plans.front()
                        .operations.front()
                        .changed_values.at(String("name", fixture.resource))
                        .try_text() == "Fixed inherited name",
            "Policy reviews finalized Fix values and retains the business repair for retry");
    fixture.evidence.deny = false;
    fixture.clear();
    parent = fixture.save(parent, "Retry the original inherited edit after denial");
    require(parent.version() == 2 && parent.name() == "Fixed inherited name" &&
                parent.runtimeType() == "Academy" && fixture.evidence.audits.size() == 1,
            "The same parent view retries through Fix, Policy and committed audit");
}

void stale_parent() {
    Fixture fixture;
    auto platform = fixture.platform();
    auto academy = fixture.academy(platform.id());
    auto stale = fixture.load<School>(academy.id());
    academy.updateCampusCode("SOUTH");
    academy = fixture.save(academy);
    stale.updateName("Obsolete parent");
    fixture.clear();
    const auto& result =
        AuditedSaveExt<School>::save(
            std::move(stale).audit_as("Reject a parent view predating a child edit"),
            *fixture.user_context)
            .wait();
    require(!result && fixture.evidence.audits.empty() &&
                fixture.load<Academy>(academy.id()).version() == 2 &&
                fixture.load<Academy>(academy.id()).campusCode() == "SOUTH",
            "A child edit invalidates stale parent versions in the same identity family");
}

void unloaded_recovery() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    Record fields(resource);
    fields.emplace("id", Value(resource, std::uint64_t(41)));
    fields.emplace("version", Value(resource, std::int64_t(-4)));
    auto row = CompactRow(std::allocator_arg, Allocator(resource), std::move(fields));
    auto child = std::move(School::from_compact_row(resource, std::move(row))).value();
    child.markToRecover();
    SmartList<School> list(std::allocator_arg, Allocator(resource));
    list.data.emplace_back(std::move(child));
    list.is_loaded = false;
    auto value = std::move(list).into_value();
    require(value.has_value(), "An unloaded list retains recovery without dummy edits");
    const auto& values = std::get<Value::List>(value->data);
    const auto& object = std::get<Value::Object>(values.front().data);
    require(object.at(String("_is_recovered", resource)).try_bool() == true &&
                object.at(String("version", resource)).try_i64() == -4,
            "List recovery keeps graph intent and the original tombstone version");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        std::string_view contract = argc == 2 ? argv[1] : "";
        if (contract == "lifecycle") {
            lifecycle();
        } else if (contract == "governance") {
            governance();
        } else if (contract == "recovery") {
            recovery();
        } else if (contract == "rollback_retry") {
            rollback_retry();
        } else if (contract == "deep_hierarchy") {
            deep_hierarchy();
        } else if (contract == "checker_rejection") {
            checker_rejection();
        } else if (contract == "fix_denial_retry") {
            fix_denial_retry();
        } else if (contract == "stale_parent") {
            stale_parent();
        } else if (contract == "unloaded_recovery") {
            unloaded_recovery();
        } else {
            throw std::invalid_argument("Unknown inherited graph Save contract");
        }
        std::cout << "Qualified inherited graph Save: " << contract << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
